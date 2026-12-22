// 实验六黑盒用例驱动：按 BB-01～BB-70 前置条件/输入逐条调用服务层，记录实际结果。
// 每条用例使用独立 data 目录从种子数据重建，互不污染；复用 host/src 真实服务与存储代码。
#include "service/Services.h"
#include <iostream>
#include <fstream>
#include <string>
#include <vector>

using json = nlohmann::json;
using storage::Store;
using model::UserStatus;
using model::CopyStatus;

// 复用服务层，经公开测试访问器构造特殊前置（非正常账户 / 满借 / 已归还 / 超期 / 损坏遗失副本）
class TestService : public service::LibraryService {
public:
    explicit TestService(const std::string& dir) : LibraryService(dir) {}
    Store& store() { return debugStore(); }
};

struct Result {
    std::string id;
    std::string module;
    std::string expect;
    std::string actualMsg;
    bool ok = false;
    bool pass = false;
    std::string note;
};
std::vector<Result> g_results;

static const std::string ADMIN = "10000000000";
static const std::string ZHANGSAN = "13800000001";
static const std::string LISI = "13800000002";

void check(const std::string& id, const std::string& module, const std::string& expect,
           const json& r, bool expectOk, const std::string& containMsg = "") {
    bool actualOk = r.value("ok", false);
    bool pass = (actualOk == expectOk);
    std::string msg = r.value("message", "");
    if (pass && !containMsg.empty()) pass = msg.find(containMsg) != std::string::npos;
    g_results.push_back({id, module, expect, msg, actualOk, pass, ""});
}

// 构造一个非正常（DISABLED）读者
void addDisabled(TestService& s, const std::string& phone, double balance) {
    s.store().users().push_back({phone, "停用用户", Store::hashPassword("123456"), balance, 0, UserStatus::DISABLED});
}
// 构造一个已借满（5 册）的正常读者
void addMaxBorrow(TestService& s, const std::string& phone) {
    s.store().users().push_back({phone, "满借用户", Store::hashPassword("123456"), 10.0, 5, UserStatus::NORMAL});
}
// 构造一条借阅记录
void addRecord(TestService& s, const std::string& bid, const std::string& phone,
               const std::string& copyId, int dueOffsetDays, int renewCount, const std::string& returnTime) {
    model::BorrowRecord r;
    r.borrowId = bid;
    r.phonenumber = phone;
    r.copyId = copyId;
    r.borrowTime = Store::nowString();
    r.dueTime = Store::addDays(Store::nowString(), dueOffsetDays);
    r.returnTime = returnTime;
    r.fine = 0.0;
    r.renewCount = renewCount;
    r.borrowAdminId = "";
    r.returnAdminId = "";
    r.remark = "";
    s.store().records().push_back(r);
}
// 把指定副本改为指定状态
void setCopyStatus(TestService& s, const std::string& copyId, CopyStatus st) {
    for (auto& c : s.store().copies()) if (c.copyId == copyId) c.copyStatus = st;
}

int main() {
    // ---------- 登录 ----------
    {
        TestService s("test_data/BB01");
        json r = s.login(ZHANGSAN, "123456");
        check("BB-01", "登录", "读者登录成功，角色 reader", r, true);
        if (r.contains("data") && r["data"].value("role", "") != "reader") g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB02");
        json r = s.login(ADMIN, "admin123");
        check("BB-02", "登录", "管理员登录成功，角色 admin", r, true);
        if (r.contains("data") && r["data"].value("role", "") != "admin") g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB03");
        check("BB-03", "登录", "手机号未注册，提示账号或密码错误", s.login("19900000000", "any123"), false, "账号或密码错误");
    }
    {
        TestService s("test_data/BB04");
        check("BB-04", "登录", "密码错误，提示账号或密码错误", s.login(ZHANGSAN, "000000"), false, "账号或密码错误");
    }
    {
        TestService s("test_data/BB05");
        addDisabled(s, "13800000009", 30.0);
        check("BB-05", "登录", "非正常状态拒绝登录", s.login("13800000009", "123456"), false, "账号或密码错误");
    }
    {
        TestService s("test_data/BB06");
        check("BB-06", "登录", "登录信息为空，登录失败", s.login("", "123456"), false, "账号或密码错误");
    }

    // ---------- 注册 ----------
    {
        TestService s("test_data/BB07");
        check("BB-07", "注册", "开户成功，初始余额 0、已借 0、状态 NORMAL",
              s.registerAccount("新读者", "13900000001", "123456"), true, "开户成功");
    }
    {
        TestService s("test_data/BB08");
        check("BB-08", "注册", "手机号重复，提示账号已存在",
              s.registerAccount("张三", ZHANGSAN, "123456"), false, "账号已存在");
    }
    {
        TestService s("test_data/BB09");
        check("BB-09", "注册", "注册信息不完整",
              s.registerAccount("", "", "123456"), false, "信息不完整");
    }

    // ---------- 资料 ----------
    {
        TestService s("test_data/BB10");
        json r = s.updateProfile(ZHANGSAN, "张三三");
        check("BB-10", "资料", "修改姓名成功，手机号/余额/已借数不变", r, true, "资料修改成功");
        auto users = s.listUsers(json::object())["data"];
        for (auto& u : users) if (u.value("phone", "") == ZHANGSAN) {
            if (u.value("name", "") != "张三三" || u.value("balance", 0.0) != 50.0 || u.value("borrowedNum", 0) != 1)
                g_results.back().pass = false;
        }
    }
    {
        TestService s("test_data/BB11");
        check("BB-11", "资料", "账户不存在，修改失败", s.updateProfile("19900000000", "x"), false, "账户不存在");
    }

    // ---------- 改密 ----------
    {
        TestService s("test_data/BB12");
        check("BB-12", "改密", "原密码正确，新密码 6 位，修改成功",
              s.changePassword(ZHANGSAN, "123456", "abc123"), true, "密码修改成功");
    }
    {
        TestService s("test_data/BB13");
        check("BB-13", "改密", "原密码错误，修改失败",
              s.changePassword(ZHANGSAN, "wrong1", "abc123"), false, "原密码不正确");
    }
    {
        TestService s("test_data/BB14");
        check("BB-14", "改密", "新密码 5 位，提示至少 6 位",
              s.changePassword(ZHANGSAN, "123456", "abc12"), false, "至少 6 位");
    }
    {
        TestService s("test_data/BB15");
        addDisabled(s, "13800000009", 30.0);
        check("BB-15", "改密", "非正常账户改密，提示状态异常",
              s.changePassword("13800000009", "123456", "abc123"), false, "账户状态异常");
    }

    // ---------- 充值 ----------
    {
        TestService s("test_data/BB16");
        json r = s.recharge(LISI, 50.0);
        check("BB-16", "充值", "正常充值，余额 20→70", r, true, "充值成功");
        if (r.contains("data") && r["data"].value("balance", 0.0) != 70.0) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB17");
        json r1 = s.recharge(LISI, 0.0);
        check("BB-17", "充值", "金额非法（0 / -1），余额不变", r1, false, "金额不合法");
        json r2 = s.recharge(LISI, -1.0);
        if (r2.value("ok", true)) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB18");
        check("BB-18", "充值", "账户不存在，提示账户异常", s.recharge("19900000000", 50.0), false, "账户异常");
    }
    {
        TestService s("test_data/BB19");
        addDisabled(s, "13800000009", 30.0);
        check("BB-19", "充值", "非正常账户充值，提示账户异常", s.recharge("13800000009", 50.0), false, "账户异常");
    }

    // ---------- 检索 ----------
    {
        TestService s("test_data/BB20");
        json r = s.searchBooks(json{{"keyword", "数据结构"}});
        bool hit = false;
        for (auto& b : r["data"]) if (b.value("bookId", "") == "B001") hit = true;
        check("BB-20", "检索", "关键词命中，返回含该书目的记录", r, true);
        if (!hit) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB21");
        json r = s.searchBooks(json{{"categoryId", "C02"}});
        bool onlyC02 = true;
        for (auto& b : r["data"]) if (b.value("categoryId", "") != "C02") onlyC02 = false;
        check("BB-21", "检索", "类别过滤，仅返回该类别书目", r, true);
        if (!onlyC02 || r["data"].size() != 2) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB22");
        json r = s.searchBooks(json::object());
        check("BB-22", "检索", "空条件查询，返回全部书目", r, true);
        if (r["data"].size() != 4) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB23");
        json r = s.searchBooks(json{{"keyword", "不存在书目xyz"}});
        check("BB-23", "检索", "无命中结果，返回空列表", r, true);
        if (!r["data"].empty()) g_results.back().pass = false;
    }

    // ---------- 借书 ----------
    {
        TestService s("test_data/BB24");
        json r = s.borrow(LISI, "CP1002");
        check("BB-24", "借书", "正常借书：副本置已借，已借数 +1，库存 -1", r, true, "借书成功");
        auto* c = s.store().findCopy("CP1002");
        auto* u = s.store().findUser(LISI);
        if (!c || c->copyStatus != CopyStatus::BORROWED || !u || u->borrowedNum != 1) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB25");
        addDisabled(s, "13800000009", 30.0);
        check("BB-25", "借书", "账户非正常借书，提示账户异常", s.borrow("13800000009", "CP1002"), false, "账户异常");
    }
    {
        TestService s("test_data/BB26");
        addMaxBorrow(s, "13800000010");
        check("BB-26", "借书", "已借数达上限，提示超出可借上限", s.borrow("13800000010", "CP1002"), false, "超出可借上限");
    }
    {
        TestService s("test_data/BB27");
        check("BB-27", "借书", "副本不存在，提示副本不存在", s.borrow(LISI, "CP9999"), false, "副本不存在");
    }
    {
        TestService s("test_data/BB28");
        check("BB-28", "借书", "副本在借，提示副本不可借", s.borrow(LISI, "CP1001"), false, "副本不可借");
    }

    // ---------- 续借 ----------
    {
        TestService s("test_data/BB29");
        json r = s.renew("BR2026001");
        check("BB-29", "续借", "正常续借：顺延 15 天，次数 +1，罚金清零", r, true, "续借成功");
        auto* rec = s.store().findRecord("BR2026001");
        if (!rec || rec->renewCount != 1 || rec->fine != 0.0) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB30");
        addRecord(s, "BR_TEST_R", ZHANGSAN, "CP1002", 30, 0, Store::nowString());
        check("BB-30", "续借", "对已归还记录续借，提示记录已归还", s.renew("BR_TEST_R"), false, "记录已归还");
    }
    {
        TestService s("test_data/BB31");
        addRecord(s, "BR_TEST_O", ZHANGSAN, "CP1002", -5, 0, "");
        check("BB-31", "续借", "已超期记录续借，提示先缴纳超期罚金", s.renew("BR_TEST_O"), false, "先缴纳超期罚金");
    }

    // ---------- 归还 ----------
    {
        TestService s("test_data/BB32");
        addRecord(s, "BR_RET1", LISI, "CP1004", 30, 0, "");
        auto* c = s.store().findCopy("CP1004"); c->copyStatus = CopyStatus::BORROWED;
        json r = s.returnBook("BR_RET1", ADMIN);
        check("BB-32", "归还", "按时归还：罚金 0，副本回可借，已借数 -1", r, true, "归还成功");
        if (r.contains("data") && r["data"].value("fine", -1.0) != 0.0) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB33");
        addRecord(s, "BR_RET2", LISI, "CP1004", -1, 0, "");
        auto* c = s.store().findCopy("CP1004"); c->copyStatus = CopyStatus::BORROWED;
        json r = s.returnBook("BR_RET2", ADMIN);
        check("BB-33", "归还", "超期 1 天归还，罚金 = 1 × 日罚金标准", r, true, "归还成功");
        if (r.contains("data") && std::abs(r["data"].value("fine", -1.0) - 0.5) > 1e-6) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB34");
        check("BB-34", "归还", "记录不存在，提示记录不存在", s.returnBook("BR99999", ADMIN), false, "记录不存在");
    }
    {
        TestService s("test_data/BB35");
        addRecord(s, "BR_RET3", LISI, "CP1004", 30, 0, "");
        s.returnBook("BR_RET3", ADMIN);
        json r = s.returnBook("BR_RET3", ADMIN);
        check("BB-35", "归还", "重复归还，提示该记录已归还，不重复扣减", r, false, "该记录已归还");
    }

    // ---------- 赔偿 ----------
    {
        TestService s("test_data/BB36");
        setCopyStatus(s, "CP1004", CopyStatus::DAMAGED);
        addRecord(s, "BR_CMP1", ZHANGSAN, "CP1004", 30, 0, "");
        json r = s.compensate("BR_CMP1");
        check("BB-36", "赔偿", "损坏赔偿：45 × 0.5 = 22.5，记入罚金", r, true, "赔偿");
        if (r.contains("data") && std::abs(r["data"].value("compensation", -1.0) - 22.5) > 1e-6) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB37");
        setCopyStatus(s, "CP1005", CopyStatus::LOST);
        addRecord(s, "BR_CMP2", ZHANGSAN, "CP1005", 30, 0, "");
        json r = s.compensate("BR_CMP2");
        check("BB-37", "赔偿", "遗失赔偿：45 × 1.0 = 45", r, true, "赔偿");
        if (r.contains("data") && std::abs(r["data"].value("compensation", -1.0) - 45.0) > 1e-6) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB38");
        // 读者余额 22.5，损坏赔偿 22.5，足额扣减后余额 0
        s.store().findUser(ZHANGSAN)->balance = 22.5;
        setCopyStatus(s, "CP1004", CopyStatus::DAMAGED);
        addRecord(s, "BR_CMP3", ZHANGSAN, "CP1004", 30, 0, "");
        json r = s.compensate("BR_CMP3");
        check("BB-38", "赔偿", "余额足额扣减，全额扣减后余额为 0", r, true, "赔偿");
        if (r.contains("data") && std::abs(r["data"].value("balance", -1.0)) > 1e-6) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB39");
        // 读者余额 10，损坏赔偿 22.5，余额不足，扣减可用余额并登记补缴
        s.store().findUser(ZHANGSAN)->balance = 10.0;
        setCopyStatus(s, "CP1004", CopyStatus::DAMAGED);
        addRecord(s, "BR_CMP4", ZHANGSAN, "CP1004", 30, 0, "");
        json r = s.compensate("BR_CMP4");
        check("BB-39", "赔偿", "余额不足：扣减可用余额至 0，登记需补缴差额", r, true, "余额不足");
        auto* u39 = s.store().findUser(ZHANGSAN);
        double bal39 = u39 ? u39->balance : -1.0;
        if (r.contains("data") && r["data"].value("paid", true) != false) g_results.back().pass = false;
        if (std::abs(bal39 - 0.0) > 1e-6) g_results.back().pass = false;
        g_results.back().note = "修复后：余额 10 元扣减至 0，差额 12.5 元登记补缴，paid=false";
    }
    {
        TestService s("test_data/BB40");
        addRecord(s, "BR_CMP5", LISI, "CP1002", 30, 0, "");
        check("BB-40", "赔偿", "副本 AVAILABLE/BORROWED 发起赔偿，提示无需赔偿",
              s.compensate("BR_CMP5"), false, "无需赔偿");
    }

    // ---------- 书目 ----------
    {
        TestService s("test_data/BB41");
        json r = s.listBooks(json::object());
        check("BB-41", "书目", "管理员进入书目列表，返回书目及可借副本信息", r, true);
        if (r["data"].size() != 4) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB42");
        json info = {{"bookName", "数据结构（C语言版）修订"}, {"author", "严蔚敏"},
                     {"publisher", "清华大学出版社"}, {"publishTime", "2020-01"}, {"price", 39.5}};
        json r = s.updateBook("B001", info);
        check("BB-42", "书目", "修改书名/作者/出版社/出版时间/价格，字段更新成功", r, true, "书目修改成功");
        auto* b = s.store().findBook("B001");
        if (!b || b->price != 39.5 || b->bookName.find("修订") == std::string::npos) g_results.back().pass = false;
    }

    // ---------- 入库 ----------
    {
        TestService s("test_data/BB43");
        int before = (int)s.store().copies().size();
        json r = s.stockIn("B003", 1, "C-1-01");
        check("BB-43", "入库", "正常入库 1 册：新增 AVAILABLE 副本，总册/可借 +1", r, true, "入库成功");
        if ((int)s.store().copies().size() != before + 1) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB44");
        check("BB-44", "入库", "书目不存在，提示书目不存在", s.stockIn("B999", 1, "x"), false, "书目不存在");
    }
    {
        TestService s("test_data/BB45");
        json r1 = s.stockIn("B003", 0, "x");
        check("BB-45", "入库", "数量非法（0 / 负数），提示数量不合法", r1, false, "数量不合法");
        json r2 = s.stockIn("B003", -1, "x");
        if (r2.value("ok", true)) g_results.back().pass = false;
    }

    // ---------- 出库 ----------
    {
        TestService s("test_data/BB46");
        json r1 = s.stockOut("CP1006", "damaged");
        json r2 = s.stockOut("CP1007", "lost");
        check("BB-46", "出库", "非在借副本按 damaged/lost 出库，副本置损坏/遗失，可借库存 -1", r1, true, "出库成功");
        auto* c1 = s.store().findCopy("CP1006"); auto* c2 = s.store().findCopy("CP1007");
        if (!c1 || c1->copyStatus != CopyStatus::DAMAGED || !c2 || c2->copyStatus != CopyStatus::LOST) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB47");
        check("BB-47", "出库", "副本不存在，提示副本不存在", s.stockOut("CP9999", "damaged"), false, "副本不存在");
    }
    {
        TestService s("test_data/BB48");
        check("BB-48", "出库", "在借副本出库，提示副本在借不能出库", s.stockOut("CP1001", "damaged"), false, "副本在借");
    }

    // ---------- 记录 ----------
    {
        TestService s("test_data/BB49");
        json corrected = {{"fine", 1.0}, {"remark", "管理员更正"}};
        json r = s.updateRecord("BR2026001", corrected, ADMIN);
        check("BB-49", "记录", "管理员更正罚金/应还时间/备注，更正成功并持久化", r, true, "记录修改成功");
        auto* rec = s.store().findRecord("BR2026001");
        if (!rec || rec->fine != 1.0 || rec->remark != "管理员更正") g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB50");
        json r = s.updateRecord("BR2026001", {{"fine", 2.0}}, ZHANGSAN);
        check("BB-50", "记录", "非管理员更正，提示无管理员权限", r, false, "无管理员权限");
    }
    {
        TestService s("test_data/BB51");
        addRecord(s, "BR_DEL1", LISI, "CP1002", 30, 0, "");
        json r = s.deleteRecord("BR_DEL1", ADMIN);
        check("BB-51", "记录", "管理员删除记录，记录删除成功", r, true, "记录删除成功");
        if (s.store().findRecord("BR_DEL1") != nullptr) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB52");
        json r = s.deleteRecord("BR2026001", ZHANGSAN);
        check("BB-52", "记录", "非管理员删除，提示无管理员权限", r, false, "无管理员权限");
    }

    // ---------- 用户 ----------
    {
        TestService s("test_data/BB53");
        json r = s.listUsers({{"keyword", "1380"}});
        check("BB-53", "用户", "按关键词/状态筛选读者，返回匹配列表", r, true);
        if (r["data"].size() != 2) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB54");
        json r = s.addUser("新读者", "13900000002", "123456");
        check("BB-54", "用户", "新增读者成功：NORMAL，初始余额 0、已借 0", r, true, "读者新增成功");
        auto* u = s.store().findUser("13900000002");
        if (!u || u->status != UserStatus::NORMAL || u->balance != 0.0 || u->borrowedNum != 0) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB55");
        check("BB-55", "用户", "新增手机号为空，提示手机号不能为空", s.addUser("x", "", "123456"), false, "手机号不能为空");
    }
    {
        TestService s("test_data/BB56");
        check("BB-56", "用户", "新增手机号重复，提示账号已存在", s.addUser("x", ZHANGSAN, "123456"), false, "账号已存在");
    }
    {
        TestService s("test_data/BB57");
        s.addUser("无在借读者", "13900000003", "123456");
        json r = s.deleteUser("13900000003");
        check("BB-57", "用户", "删除无在借读者，状态置为 CANCELED", r, true, "读者删除成功");
        auto* u = s.store().findUser("13900000003");
        if (!u || u->status != UserStatus::CANCELED) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB58");
        check("BB-58", "用户", "删除不存在账户，提示账户不存在", s.deleteUser("19900000000"), false, "账户不存在");
    }
    {
        TestService s("test_data/BB59");
        check("BB-59", "用户", "删除尚有在借读者，提示尚有在借图书", s.deleteUser(ZHANGSAN), false, "尚有在借图书");
    }

    // ---------- 类别 ----------
    {
        TestService s("test_data/BB60");
        json r = s.saveCategory("add", {{"categoryName", "测试类别"}, {"remark", ""}});
        check("BB-60", "类别", "新增类别成功，类别写入成功", r, true, "类别维护成功");
    }
    {
        TestService s("test_data/BB61");
        check("BB-61", "类别", "类别名称为空，提示不能为空", s.saveCategory("add", {{"categoryName", ""}}), false, "类别名称不能为空");
    }
    {
        TestService s("test_data/BB62");
        check("BB-62", "类别", "类别重名，提示类别名称已存在", s.saveCategory("add", {{"categoryName", "文学小说"}}), false, "类别名称已存在");
    }
    {
        TestService s("test_data/BB63");
        json r = s.saveCategory("update", {{"categoryId", "C03"}, {"categoryName", "外语学习（修订）"}});
        check("BB-63", "类别", "修改存在类别名称与备注，更新成功", r, true, "类别维护成功");
    }
    {
        TestService s("test_data/BB64");
        s.store().categories().push_back({"C99", "临时类别", ""});
        json r = s.saveCategory("delete", {{"categoryId", "C99"}});
        check("BB-64", "类别", "删除无书目类别，类别删除成功", r, true, "类别维护成功");
    }
    {
        TestService s("test_data/BB65");
        check("BB-65", "类别", "删除有书目类别，提示该类别下仍有书目", s.saveCategory("delete", {{"categoryId", "C02"}}), false, "仍有书目");
    }

    // ---------- 参数 ----------
    {
        TestService s("test_data/BB66");
        json r = s.saveParam("borrowDays", "35");
        check("BB-66", "参数", "保存数值参数（可借天数/日罚金），参数保存成功并生效", r, true, "参数设置成功");
        if (s.store().paramInt("borrowDays", 30) != 35) g_results.back().pass = false;
    }
    {
        TestService s("test_data/BB67");
        check("BB-67", "参数", "数值参数填入非数字文本，提示数值不合法", s.saveParam("borrowDays", "abc"), false, "数值不合法");
    }
    {
        TestService s("test_data/BB68");
        check("BB-68", "参数", "数值参数填入负数，提示数值不能为负", s.saveParam("borrowDays", "-1"), false, "数值不能为负");
    }
    {
        TestService s("test_data/BB69");
        check("BB-69", "参数", "赔偿比例填 1.01，提示比例不能大于 1", s.saveParam("damageRatio", "1.01"), false, "不能大于 1");
    }
    {
        TestService s("test_data/BB70");
        check("BB-70", "参数", "参数键为空，提示键不能为空", s.saveParam("", "5"), false, "键不能为空");
    }

    // ---------- 输出 CSV 与汇总 ----------
    std::ofstream csv("blackbox_result.csv", std::ios::binary | std::ios::trunc);
    csv << "编号,模块,预期结果,实际结果,判定,备注\n";
    int pass = 0, fail = 0;
    for (const auto& r : g_results) {
        csv << r.id << "," << r.module << "," << r.expect << "," << r.actualMsg << ","
            << (r.pass ? "通过" : "不通过") << "," << r.note << "\n";
        if (r.pass) ++pass; else ++fail;
    }
    csv.close();

    std::cout << "TOTAL=" << g_results.size() << " PASS=" << pass << " FAIL=" << fail << "\n";
    for (const auto& r : g_results) {
        if (!r.pass) std::cout << "FAIL " << r.id << " | " << r.module << " | actual=" << r.actualMsg << "\n";
    }
    return 0;
}
