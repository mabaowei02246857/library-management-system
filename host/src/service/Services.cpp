#include "service/Services.h"

#include <algorithm>
#include <ctime>
#include <iomanip>
#include <set>
#include <sstream>

using storage::Store;

namespace service {

LibraryService::LibraryService(const std::string& dataDir) : store_(dataDir) {}

json LibraryService::fail(const std::string& message) {
    return json{ {"ok", false}, {"data", nullptr}, {"message", message} };
}
json LibraryService::ok(const json& data, const std::string& message) {
    return json{ {"ok", true}, {"data", data}, {"message", message} };
}

// ---------- 序列化辅助 ----------
std::string LibraryService::categoryNameOf(const std::string& categoryId) {
    for (const auto& c : store_.categories()) if (c.categoryId == categoryId) return c.categoryName;
    return categoryId;
}
std::string LibraryService::bookNameOf(const std::string& bookId) {
    for (const auto& b : store_.books()) if (b.bookId == bookId) return b.bookName;
    return bookId;
}

json LibraryService::userToJson(const model::UserRecord& u) {
    std::string st = u.status == model::UserStatus::NORMAL ? "NORMAL"
        : u.status == model::UserStatus::DISABLED ? "DISABLED" : "CANCELED";
    return json{
        {"phone", u.phonenumber}, {"name", u.name}, {"balance", u.balance},
        {"borrowedNum", u.borrowedNum}, {"status", st} };
}

json LibraryService::bookToJson(const model::BookRecord& b) {
    std::string firstCopy;
    json availableCopies = json::array();
    for (const auto& c : store_.copies()) {
        if (c.bookId == b.bookId && c.copyStatus == model::CopyStatus::AVAILABLE) {
            availableCopies.push_back(c.copyId);
            if (firstCopy.empty()) firstCopy = c.copyId;
        }
    }
    return json{
        {"bookId", b.bookId}, {"bookName", b.bookName}, {"author", b.author},
        {"categoryId", b.categoryId}, {"categoryName", categoryNameOf(b.categoryId)},
        {"publisher", b.publisher}, {"publishTime", b.publishTime}, {"price", b.price},
        {"totalNum", b.totalNum}, {"availableNum", b.availableNum},
        {"copyId", firstCopy}, {"availableCopies", availableCopies} };
}

json LibraryService::copyToJson(const model::CopyRecord& c) {
    std::string st = c.copyStatus == model::CopyStatus::AVAILABLE ? "AVAILABLE"
        : c.copyStatus == model::CopyStatus::BORROWED ? "BORROWED"
        : c.copyStatus == model::CopyStatus::DAMAGED ? "DAMAGED" : "LOST";
    return json{
        {"copyId", c.copyId}, {"bookId", c.bookId}, {"bookName", bookNameOf(c.bookId)},
        {"location", c.location}, {"copyStatus", st}, {"remark", c.remark} };
}

json LibraryService::recordToJson(const model::BorrowRecord& r) {
    const auto* c = store_.findCopy(r.copyId);
    std::string copyStatus;
    std::string bookId;
    if (c) {
        bookId = c->bookId;
        copyStatus = c->copyStatus == model::CopyStatus::AVAILABLE ? "AVAILABLE"
            : c->copyStatus == model::CopyStatus::BORROWED ? "BORROWED"
            : c->copyStatus == model::CopyStatus::DAMAGED ? "DAMAGED" : "LOST";
    }
    return json{
        {"borrowId", r.borrowId}, {"phone", r.phonenumber}, {"copyId", r.copyId},
        {"bookName", bookNameOf(bookId)},
        {"borrowTime", r.borrowTime}, {"dueTime", r.dueTime}, {"returnTime", r.returnTime},
        {"fine", r.fine}, {"renewCount", r.renewCount}, {"copyStatus", copyStatus},
        {"borrowAdminId", r.borrowAdminId}, {"returnAdminId", r.returnAdminId},
        {"returned", !r.returnTime.empty()}, {"remark", r.remark} };
}

std::string LibraryService::nextBorrowId() {
    static int borrowSeq = 0;
    std::time_t t = std::time(nullptr);
    std::tm tm = {};
    localtime_s(&tm, &t);
    std::ostringstream ss;
    ss << "BR" << std::put_time(&tm, "%Y%m%d%H%M%S") << std::setw(3) << std::setfill('0') << (++borrowSeq % 1000);
    return ss.str();
}

bool LibraryService::isAdmin(const std::string& adminId) {
    if (adminId.empty()) return false;
    return store_.findAdmin(adminId) != nullptr;
}

std::string nextCopyId(storage::Store& store) {
    static int copySeq = 0;
    int maxSeq = 1000;
    for (const auto& c : store.copies()) {
        if (c.copyId.rfind("CP", 0) == 0) {
            try { maxSeq = std::max(maxSeq, std::stoi(c.copyId.substr(2))); } catch (...) {}
        }
    }
    copySeq = std::max(copySeq, maxSeq);
    return "CP" + std::to_string(++copySeq);
}

// ---------- 4.2 登录 ----------
json LibraryService::login(const std::string& phone, const std::string& password) {
    std::string hash = Store::hashPassword(password);
    if (const auto* u = store_.findUser(phone)) {
        if (u->status == model::UserStatus::NORMAL && u->passwordHash == hash) {
            json profile = userToJson(*u);
            return ok(json{ {"role", "reader"}, {"profile", profile} });
        }
    }
    if (const auto* a = store_.findAdmin(phone)) {
        if (a->passwordHash == hash) {
            json profile;
            profile["phone"] = a->phonenumber;
            profile["name"] = a->adminname;
            return ok(json{ {"role", "admin"}, {"profile", profile} });
        }
    }
    return fail("账号或密码错误");
}

// ---------- M1 读者服务 ----------
json LibraryService::registerAccount(const std::string& name, const std::string& phone, const std::string& password) {
    if (phone.empty() || password.empty()) return fail("注册失败：信息不完整");
    if (store_.findUser(phone)) return fail("注册失败：账号已存在");
    model::UserRecord u;
    u.phonenumber = phone;
    u.name = name.empty() ? phone : name;
    u.passwordHash = Store::hashPassword(password);
    u.balance = 0.0;
    u.borrowedNum = 0;
    u.status = model::UserStatus::NORMAL;
    store_.users().push_back(u);
    store_.persist();
    return ok(nullptr, "开户成功");
}

json LibraryService::updateProfile(const std::string& phone, const std::string& name) {
    auto* u = store_.findUser(phone);
    if (!u) return fail("修改失败：账户不存在");
    if (!name.empty()) u->name = name;
    store_.persist();
    return ok(nullptr, "资料修改成功");
}

json LibraryService::changePassword(const std::string& phone, const std::string& oldPassword, const std::string& newPassword) {
    auto* u = store_.findUser(phone);
    if (!u) return fail("修改失败：账户不存在");
    if (u->status != model::UserStatus::NORMAL) return fail("修改失败：账户状态异常");
    if (Store::hashPassword(oldPassword) != u->passwordHash) return fail("修改失败：原密码不正确");
    if (newPassword.empty() || newPassword.size() < 6) return fail("修改失败：新密码至少 6 位");
    u->passwordHash = Store::hashPassword(newPassword);
    store_.persist();
    return ok(nullptr, "密码修改成功");
}

json LibraryService::recharge(const std::string& phone, double amount) {
    if (amount <= 0) return fail("充值失败：金额不合法");
    auto* u = store_.findUser(phone);
    if (!u || u->status != model::UserStatus::NORMAL) return fail("充值失败：账户异常");
    u->balance += amount;
    store_.persist();
    return ok(json{ {"balance", u->balance} }, "充值成功");
}

json LibraryService::searchBooks(const json& condition) {
    json arr = json::array();
    std::string kw = condition.value("keyword", "");
    std::string categoryId = condition.value("categoryId", "");
    std::string bookName = condition.value("bookName", "");
    std::string author = condition.value("author", "");
    for (auto& b : store_.books()) {
        if (!categoryId.empty() && b.categoryId != categoryId) continue;
        if (!bookName.empty() && b.bookName.find(bookName) == std::string::npos) continue;
        if (!author.empty() && b.author.find(author) == std::string::npos) continue;
        if (!kw.empty()) {
            std::string hay = b.bookName + b.author + b.bookId + categoryNameOf(b.categoryId);
            if (hay.find(kw) == std::string::npos) continue;
        }
        arr.push_back(bookToJson(b));
    }
    return ok(arr);
}

json LibraryService::borrow(const std::string& phone, const std::string& copyId) {
    auto* reader = store_.findUser(phone);
    if (!reader || reader->status != model::UserStatus::NORMAL) return fail("借书失败：账户异常");

    int maxBorrow = store_.paramInt("maxBorrowCount", 5);
    if (reader->borrowedNum >= maxBorrow) return fail("借书失败：超出可借上限");

    auto* copy = store_.findCopy(copyId);
    if (!copy) return fail("借书失败：副本不存在");
    if (copy->copyStatus != model::CopyStatus::AVAILABLE) return fail("借书失败：副本不可借");

    auto* book = store_.findBook(copy->bookId);

    model::BorrowRecord rec;
    rec.borrowId = nextBorrowId();
    rec.phonenumber = phone;
    rec.copyId = copyId;
    rec.borrowTime = Store::nowString();
    rec.dueTime = Store::addDays(rec.borrowTime, store_.paramInt("borrowDays", 30));
    rec.returnTime = "";
    rec.fine = 0.0;
    rec.renewCount = 0;
    rec.borrowAdminId = "";
    rec.returnAdminId = "";

    copy->copyStatus = model::CopyStatus::BORROWED;
    reader->borrowedNum += 1;
    if (book && book->availableNum > 0) book->availableNum -= 1;

    store_.records().push_back(rec);
    store_.persist();
    return ok(json{ {"borrowId", rec.borrowId}, {"dueTime", rec.dueTime} }, "借书成功");
}

json LibraryService::renew(const std::string& borrowId) {
    auto* r = store_.findRecord(borrowId);
    if (!r) return fail("续借失败：记录不存在");
    if (!r->returnTime.empty()) return fail("续借失败：记录已归还");
    if (r->renewCount >= store_.paramInt("renewLimit", 1)) return fail("续借失败：超出续借次数");
    if (Store::overdueDays(r->dueTime) > 0) return fail("续借失败：请先缴纳超期罚金");

    r->dueTime = Store::addDays(r->dueTime, store_.paramInt("renewDays", 15));
    r->renewCount += 1;
    r->fine = 0.0;
    store_.persist();
    return ok(json{ {"dueTime", r->dueTime}, {"renewCount", r->renewCount} }, "续借成功");
}

json LibraryService::myRecords(const std::string& phone) {
    json arr = json::array();
    for (const auto& r : store_.records()) {
        if (r.phonenumber == phone) arr.push_back(recordToJson(r));
    }
    return ok(arr);
}

// ---------- M2 馆藏管理 ----------
json LibraryService::listBooks(const json& condition) {
    return searchBooks(condition);
}

json LibraryService::listCopies(const std::string& bookId) {
    json arr = json::array();
    for (const auto& c : store_.copies()) {
        if (!bookId.empty() && c.bookId != bookId) continue;
        arr.push_back(copyToJson(c));
    }
    return ok(arr);
}

json LibraryService::updateBook(const std::string& bookId, const json& info) {
    auto* b = store_.findBook(bookId);
    if (!b) return fail("修改失败：书目不存在");
    if (info.contains("bookName") && info["bookName"].is_string()) b->bookName = info["bookName"].get<std::string>();
    if (info.contains("author") && info["author"].is_string()) b->author = info["author"].get<std::string>();
    if (info.contains("categoryId") && info["categoryId"].is_string()) b->categoryId = info["categoryId"].get<std::string>();
    if (info.contains("publisher") && info["publisher"].is_string()) b->publisher = info["publisher"].get<std::string>();
    if (info.contains("publishTime") && info["publishTime"].is_string()) b->publishTime = info["publishTime"].get<std::string>();
    if (info.contains("price") && info["price"].is_number()) b->price = info["price"].get<double>();
    store_.persist();
    return ok(nullptr, "书目修改成功");
}

json LibraryService::stockIn(const std::string& bookId, int count, const std::string& location) {
    auto* b = store_.findBook(bookId);
    if (!b) return fail("入库失败：书目不存在");
    if (count <= 0) return fail("入库失败：数量不合法");
    for (int i = 0; i < count; ++i) {
        model::CopyRecord c;
        c.copyId = nextCopyId(store_);
        c.bookId = bookId;
        c.location = location;
        c.copyStatus = model::CopyStatus::AVAILABLE;
        store_.copies().push_back(c);
    }
    b->totalNum += count;
    b->availableNum += count;
    store_.persist();
    return ok(nullptr, "入库成功");
}

json LibraryService::stockOut(const std::string& copyId, const std::string& reason) {
    auto* c = store_.findCopy(copyId);
    if (!c) return fail("出库失败：副本不存在");
    if (c->copyStatus == model::CopyStatus::BORROWED) return fail("出库失败：副本在借，不能出库");
    bool wasAvailable = c->copyStatus == model::CopyStatus::AVAILABLE;
    c->copyStatus = (reason == "lost") ? model::CopyStatus::LOST : model::CopyStatus::DAMAGED;
    auto* b = store_.findBook(c->bookId);
    if (wasAvailable && b && b->availableNum > 0) b->availableNum -= 1;
    store_.persist();
    return ok(nullptr, "出库成功");
}

// ---------- M3 借阅管理 ----------
json LibraryService::returnBook(const std::string& borrowId, const std::string& adminId) {
    auto* r = store_.findRecord(borrowId);
    if (!r) return fail("归还失败：记录不存在");
    if (!r->returnTime.empty()) return fail("归还失败：该记录已归还");
    auto* copy = store_.findCopy(r->copyId);
    auto* reader = store_.findUser(r->phonenumber);

    r->returnTime = Store::nowString();
    r->returnAdminId = adminId;

    int od = Store::overdueDays(r->dueTime);
    r->fine = od > 0 ? od * store_.paramDouble("finePerDay", 0.5) : 0.0;

    // 仅在副本当前处于在借状态时回库；损坏/遗失副本不回滚可借库存
    if (copy && copy->copyStatus == model::CopyStatus::BORROWED) {
        copy->copyStatus = model::CopyStatus::AVAILABLE;
        if (auto* book = store_.findBook(copy->bookId)) book->availableNum += 1;
    }
    if (reader && reader->borrowedNum > 0) reader->borrowedNum -= 1;

    store_.persist();
    return ok(json{ {"fine", r->fine}, {"overdueDays", od}, {"returnTime", r->returnTime} },
        od > 0 ? "归还成功，存在超期罚金" : "归还成功");
}

json LibraryService::compensate(const std::string& borrowId) {
    auto* r = store_.findRecord(borrowId);
    if (!r) return fail("赔偿结算失败：记录不存在");
    auto* copy = store_.findCopy(r->copyId);
    if (!copy) return fail("赔偿结算失败：副本不存在");
    auto* book = store_.findBook(copy->bookId);
    auto* reader = store_.findUser(r->phonenumber);

    double compensation = 0.0;
    if (copy->copyStatus == model::CopyStatus::DAMAGED)
        compensation = book ? book->price * store_.paramDouble("damageRatio", 0.5) : 0.0;
    else if (copy->copyStatus == model::CopyStatus::LOST)
        compensation = book ? book->price * store_.paramDouble("lostRatio", 1.0) : 0.0;
    else
        return fail("赔偿结算失败：副本状态无需赔偿");

    r->fine += compensation;
    bool paid = true;
    if (reader) {
        if (reader->balance >= compensation) {
            reader->balance -= compensation;
        } else {
            paid = false;
            double shortfall = compensation - reader->balance;
            reader->balance = 0.0;
            r->remark = "余额不足，需补缴 " + std::to_string(shortfall) + " 元";
        }
    }
    store_.persist();
    return ok(json{ {"compensation", compensation}, {"balance", reader ? reader->balance : 0.0},
                    {"paid", paid} }, paid ? "赔偿已扣减账户余额" : "赔偿已登记，余额不足需补缴");
}

json LibraryService::queryRecordByPhone(const std::string& phone) {
    json arr = json::array();
    for (const auto& r : store_.records()) if (r.phonenumber == phone) arr.push_back(recordToJson(r));
    return ok(arr);
}

json LibraryService::queryRecordByCopy(const std::string& copyId) {
    json arr = json::array();
    for (const auto& r : store_.records()) if (r.copyId == copyId) arr.push_back(recordToJson(r));
    return ok(arr);
}

json LibraryService::updateRecord(const std::string& borrowId, const json& corrected, const std::string& adminId) {
    if (!isAdmin(adminId)) return fail("操作失败：无管理员权限");
    auto* r = store_.findRecord(borrowId);
    if (!r) return fail("修改失败：记录不存在");
    if (corrected.contains("fine") && corrected["fine"].is_number()) r->fine = corrected["fine"].get<double>();
    if (corrected.contains("renewCount") && corrected["renewCount"].is_number()) r->renewCount = corrected["renewCount"].get<int>();
    if (corrected.contains("dueTime") && corrected["dueTime"].is_string()) r->dueTime = corrected["dueTime"].get<std::string>();
    if (corrected.contains("remark") && corrected["remark"].is_string()) r->remark = corrected["remark"].get<std::string>();
    store_.persist();
    return ok(nullptr, "记录修改成功");
}

json LibraryService::deleteRecord(const std::string& borrowId, const std::string& adminId) {
    if (!isAdmin(adminId)) return fail("操作失败：无管理员权限");
    auto& recs = store_.records();
    auto it = std::remove_if(recs.begin(), recs.end(),
        [&](const model::BorrowRecord& r) { return r.borrowId == borrowId; });
    if (it == recs.end()) return fail("删除失败：记录不存在");
    recs.erase(it, recs.end());
    store_.persist();
    return ok(nullptr, "记录删除成功");
}

// ---------- M4 用户管理 ----------
json LibraryService::listUsers(const json& condition) {
    json arr = json::array();
    std::string kw = condition.value("keyword", "");
    std::string status = condition.value("status", "");
    for (const auto& u : store_.users()) {
        if (!status.empty()) {
            std::string st = u.status == model::UserStatus::NORMAL ? "NORMAL"
                : u.status == model::UserStatus::DISABLED ? "DISABLED" : "CANCELED";
            if (st != status) continue;
        }
        if (!kw.empty() && u.phonenumber.find(kw) == std::string::npos
            && u.name.find(kw) == std::string::npos) continue;
        arr.push_back(userToJson(u));
    }
    return ok(arr);
}

json LibraryService::addUser(const std::string& name, const std::string& phone, const std::string& password) {
    if (phone.empty()) return fail("新增失败：手机号不能为空");
    if (store_.findUser(phone)) return fail("新增失败：账号已存在");
    model::UserRecord u;
    u.phonenumber = phone;
    u.name = name.empty() ? phone : name;
    u.passwordHash = Store::hashPassword(password.empty() ? "123456" : password);
    u.balance = 0.0;
    u.borrowedNum = 0;
    u.status = model::UserStatus::NORMAL;
    store_.users().push_back(u);
    store_.persist();
    return ok(nullptr, "读者新增成功");
}

json LibraryService::deleteUser(const std::string& phone) {
    auto* u = store_.findUser(phone);
    if (!u) return fail("删除失败：账户不存在");
    for (const auto& r : store_.records()) {
        if (r.phonenumber == phone && r.returnTime.empty()) return fail("删除失败：尚有在借图书");
    }
    u->status = model::UserStatus::CANCELED;
    store_.persist();
    return ok(nullptr, "读者删除成功");
}

// ---------- M5 基础信息维护 ----------
json LibraryService::listCategories() {
    json arr = json::array();
    for (const auto& c : store_.categories()) {
        arr.push_back(json{ {"categoryId", c.categoryId}, {"categoryName", c.categoryName}, {"remark", c.remark} });
    }
    return ok(arr);
}

json LibraryService::saveCategory(const std::string& action, const json& category) {
    std::string cid = category.value("categoryId", "");
    std::string cname = category.value("categoryName", "");
    std::string remark = category.value("remark", "");

    if (action == "add") {
        if (cname.empty()) return fail("新增失败：类别名称不能为空");
        for (const auto& c : store_.categories()) if (c.categoryName == cname) return fail("新增失败：类别名称已存在");
        std::string newId = "C" + std::to_string(store_.categories().size() + 1);
        store_.categories().push_back({newId, cname, remark});
    } else if (action == "update") {
        auto* c = store_.findCategory(cid);
        if (!c) return fail("修改失败：类别不存在");
        c->categoryName = cname;
        c->remark = remark;
    } else if (action == "delete") {
        auto* c = store_.findCategory(cid);
        if (!c) return fail("删除失败：类别不存在");
        for (const auto& b : store_.books()) if (b.categoryId == cid) return fail("删除失败：该类别下仍有书目");
        auto& cats = store_.categories();
        cats.erase(std::remove_if(cats.begin(), cats.end(),
            [&](const model::CategoryRecord& x) { return x.categoryId == cid; }), cats.end());
    } else {
        return fail("未知的类别操作");
    }
    store_.persist();
    return ok(nullptr, "类别维护成功");
}

json LibraryService::listParams() {
    json arr = json::array();
    for (const auto& p : store_.params()) {
        arr.push_back(json{ {"paramKey", p.paramKey}, {"paramValue", p.paramValue}, {"description", p.description} });
    }
    return ok(arr);
}

json LibraryService::saveParam(const std::string& key, const std::string& value) {
    if (key.empty()) return fail("参数失败：键不能为空");
    static const std::set<std::string> numericKeys = {
        "maxBorrowCount", "borrowDays", "renewDays", "renewLimit",
        "finePerDay", "damageRatio", "lostRatio" };
    if (numericKeys.count(key)) {
        double v;
        try { v = std::stod(value); } catch (...) { return fail("参数失败：数值不合法"); }
        if (v < 0) return fail("参数失败：数值不能为负");
        if ((key == "damageRatio" || key == "lostRatio") && v > 1.0)
            return fail("参数失败：赔偿比例不能大于 1");
    }
    if (auto* p = store_.findParam(key)) {
        p->paramValue = value;
    } else {
        store_.params().push_back({key, value, ""});
    }
    store_.persist();
    return ok(nullptr, "参数设置成功");
}

} // namespace service
