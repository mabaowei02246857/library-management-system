#include "storage/Store.h"

#include <windows.h>
#include <fstream>
#include <sstream>
#include <ctime>
#include <cmath>
#include <filesystem>

namespace fs = std::filesystem;

namespace storage {

static std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), len);
    return w;
}

// ---------- 枚举序列化 ----------
static std::string CopyStatusName(model::CopyStatus s) {
    switch (s) {
        case model::CopyStatus::AVAILABLE: return "AVAILABLE";
        case model::CopyStatus::BORROWED:   return "BORROWED";
        case model::CopyStatus::DAMAGED:    return "DAMAGED";
        case model::CopyStatus::LOST:        return "LOST";
    }
    return "AVAILABLE";
}
static model::CopyStatus CopyStatusFromName(const std::string& n) {
    if (n == "BORROWED") return model::CopyStatus::BORROWED;
    if (n == "DAMAGED")  return model::CopyStatus::DAMAGED;
    if (n == "LOST")     return model::CopyStatus::LOST;
    return model::CopyStatus::AVAILABLE;
}
static std::string UserStatusName(model::UserStatus s) {
    switch (s) {
        case model::UserStatus::NORMAL:    return "NORMAL";
        case model::UserStatus::DISABLED:  return "DISABLED";
        case model::UserStatus::CANCELED:  return "CANCELED";
    }
    return "NORMAL";
}
static model::UserStatus UserStatusFromName(const std::string& n) {
    if (n == "DISABLED") return model::UserStatus::DISABLED;
    if (n == "CANCELED") return model::UserStatus::CANCELED;
    return model::UserStatus::NORMAL;
}

// ---------- 时间工具 ----------
static std::tm TimeToTm(const std::string& s) {
    std::tm tm = {};
    std::istringstream ss(s);
    ss >> std::get_time(&tm, "%Y-%m-%d %H:%M:%S");
    return tm;
}
static std::time_t ToTimeT(const std::string& s) {
    if (s.empty()) return 0;
    std::tm tm = TimeToTm(s);
    return std::mktime(&tm);
}

std::string Store::nowString() {
    std::time_t t = std::time(nullptr);
    std::tm tm = {};
    localtime_s(&tm, &t);
    char buf[32] = {0};
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
    return std::string(buf);
}

std::string Store::addDays(const std::string& time, int days) {
    std::time_t t = ToTimeT(time);
    if (t == 0) t = std::time(nullptr);
    t += static_cast<std::time_t>(days) * 86400;
    std::tm tm = {};
    localtime_s(&tm, &t);
    char buf[32] = {0};
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
    return std::string(buf);
}

int Store::overdueDays(const std::string& dueTime) {
    std::time_t due = ToTimeT(dueTime);
    if (due == 0) return 0;
    std::time_t now = std::time(nullptr);
    if (now <= due) return 0;
    long diff = static_cast<long>(now - due);
    return static_cast<int>(std::ceil(diff / 86400.0));
}

std::string Store::hashPassword(const std::string& password) {
    unsigned long h = 5381;
    for (char c : password) h = ((h << 5) + h) + static_cast<unsigned char>(c);
    char buf[16] = {0};
    std::snprintf(buf, sizeof(buf), "%lx", h);
    return std::string(buf);
}

// ---------- 构造 / 载入 / 落盘 ----------
Store::Store(const std::string& dataDir) {
    std::wstring wdir = Utf8ToWide(dataDir);
    std::error_code ec;
    fs::create_directories(fs::path(wdir), ec);
    filePath_ = fs::path(wdir) / L"library.json";
    load();
}

void Store::persist() {
    json j;
    toJson(j);
    std::ofstream ofs(filePath_, std::ios::binary | std::ios::trunc);
    if (ofs.is_open()) {
        ofs << j.dump(2);
        ofs.close();
    }
}

void Store::load() {
    std::ifstream ifs(filePath_, std::ios::binary);
    if (ifs.is_open()) {
        json j;
        try {
            ifs >> j;
            ifs.close();
            fromJson(j);
            return;
        } catch (...) {
            // 文件损坏则回退种子数据
        }
    }
    seed();
    persist();
}

// ---------- 种子数据 ----------
void Store::seed() {
    // 管理员
    admins_.push_back({"10000000000", "系统管理员", hashPassword("admin123")});

    // 读者
    users_.push_back({"13800000001", "张三", hashPassword("123456"), 50.0, 1, model::UserStatus::NORMAL});
    users_.push_back({"13800000002", "李四", hashPassword("123456"), 20.0, 0, model::UserStatus::NORMAL});

    // 类别
    categories_.push_back({"C01", "文学小说", ""});
    categories_.push_back({"C02", "计算机技术", ""});
    categories_.push_back({"C03", "外语学习", ""});

    // 书目：bookId, name, author, category, publisher, publishTime, price, total, available
    books_.push_back({"B001", "数据结构（C语言版）", "严蔚敏", "C02", "清华大学出版社", "2018-06", 39.0, 3, 2});
    books_.push_back({"B002", "软件工程导论", "张海藩", "C02", "清华大学出版社", "2019-01", 45.0, 2, 2});
    books_.push_back({"B003", "活着", "余华", "C01", "作家出版社", "2012-08", 28.0, 2, 2});
    books_.push_back({"B004", "新概念英语2", "亚历山大", "C03", "外语教学与研究出版社", "1997-10", 35.0, 2, 2});

    // 副本：CP1001 起；B001 的首册已借出，其余可借
    int copySeq = 1001;
    auto addCopy = [&](const std::string& bookId, model::CopyStatus st, const std::string& loc) {
        model::CopyRecord c;
        c.copyId = "CP" + std::to_string(copySeq++);
        c.bookId = bookId;
        c.location = loc;
        c.copyStatus = st;
        copies_.push_back(c);
    };
    addCopy("B001", model::CopyStatus::BORROWED, "A-1-01");
    addCopy("B001", model::CopyStatus::AVAILABLE, "A-1-02");
    addCopy("B001", model::CopyStatus::AVAILABLE, "A-1-03");
    addCopy("B002", model::CopyStatus::AVAILABLE, "A-2-01");
    addCopy("B002", model::CopyStatus::AVAILABLE, "A-2-02");
    addCopy("B003", model::CopyStatus::AVAILABLE, "B-1-01");
    addCopy("B003", model::CopyStatus::AVAILABLE, "B-1-02");
    addCopy("B004", model::CopyStatus::AVAILABLE, "B-2-01");
    addCopy("B004", model::CopyStatus::AVAILABLE, "B-2-02");

    // 一条在借记录：张三借走 CP1001，20 天前借出，10 天后应还
    model::BorrowRecord rec;
    rec.borrowId = "BR2026001";
    rec.phonenumber = "13800000001";
    rec.copyId = "CP1001";
    rec.borrowTime = addDays(nowString(), -20);
    rec.dueTime = addDays(nowString(), 10);
    rec.returnTime = "";
    rec.fine = 0.0;
    rec.renewCount = 0;
    rec.borrowAdminId = "";
    rec.returnAdminId = "";
    records_.push_back(rec);

    // 系统参数（可由管理员在参数页调整）
    params_.push_back({"maxBorrowCount", "5", "可借上限（在借册数）"});
    params_.push_back({"borrowDays", "30", "可借天数"});
    params_.push_back({"renewDays", "15", "续借顺延天数"});
    params_.push_back({"renewLimit", "1", "续借次数上限"});
    params_.push_back({"finePerDay", "0.5", "日罚金标准（元/天）"});
    params_.push_back({"damageRatio", "0.5", "损坏赔偿比例（按书目价格）"});
    params_.push_back({"lostRatio", "1.0", "遗失赔偿比例（按书目价格）"});
}

// ---------- 序列化 ----------
void Store::toJson(json& j) const {
    j["users"] = json::array();
    for (const auto& u : users_) {
        j["users"].push_back(json{
            {"phonenumber", u.phonenumber}, {"name", u.name},
            {"passwordHash", u.passwordHash}, {"balance", u.balance},
            {"borrowedNum", u.borrowedNum}, {"status", UserStatusName(u.status)}});
    }
    j["admins"] = json::array();
    for (const auto& a : admins_) {
        j["admins"].push_back(json{
            {"phonenumber", a.phonenumber}, {"adminname", a.adminname},
            {"passwordHash", a.passwordHash}});
    }
    j["categories"] = json::array();
    for (const auto& c : categories_) {
        j["categories"].push_back(json{
            {"categoryId", c.categoryId}, {"categoryName", c.categoryName},
            {"remark", c.remark}});
    }
    j["books"] = json::array();
    for (const auto& b : books_) {
        j["books"].push_back(json{
            {"bookId", b.bookId}, {"bookName", b.bookName}, {"author", b.author},
            {"categoryId", b.categoryId}, {"publisher", b.publisher},
            {"publishTime", b.publishTime}, {"price", b.price},
            {"totalNum", b.totalNum}, {"availableNum", b.availableNum}});
    }
    j["copies"] = json::array();
    for (const auto& c : copies_) {
        j["copies"].push_back(json{
            {"copyId", c.copyId}, {"bookId", c.bookId}, {"location", c.location},
            {"copyStatus", CopyStatusName(c.copyStatus)}, {"remark", c.remark}});
    }
    j["records"] = json::array();
    for (const auto& r : records_) {
        j["records"].push_back(json{
            {"borrowId", r.borrowId}, {"phonenumber", r.phonenumber}, {"copyId", r.copyId},
            {"borrowTime", r.borrowTime}, {"dueTime", r.dueTime}, {"returnTime", r.returnTime},
            {"fine", r.fine}, {"renewCount", r.renewCount},
            {"borrowAdminId", r.borrowAdminId}, {"returnAdminId", r.returnAdminId},
            {"remark", r.remark}});
    }
    j["params"] = json::array();
    for (const auto& p : params_) {
        j["params"].push_back(json{
            {"paramKey", p.paramKey}, {"paramValue", p.paramValue},
            {"description", p.description}});
    }
}

void Store::fromJson(const json& j) {
    if (j.contains("users")) for (const auto& x : j["users"]) {
        users_.push_back({x.value("phonenumber", ""), x.value("name", ""),
            x.value("passwordHash", ""), x.value("balance", 0.0),
            x.value("borrowedNum", 0), UserStatusFromName(x.value("status", "NORMAL"))});
    }
    if (j.contains("admins")) for (const auto& x : j["admins"]) {
        admins_.push_back({x.value("phonenumber", ""), x.value("adminname", ""),
            x.value("passwordHash", "")});
    }
    if (j.contains("categories")) for (const auto& x : j["categories"]) {
        categories_.push_back({x.value("categoryId", ""), x.value("categoryName", ""),
            x.value("remark", "")});
    }
    if (j.contains("books")) for (const auto& x : j["books"]) {
        books_.push_back({x.value("bookId", ""), x.value("bookName", ""), x.value("author", ""),
            x.value("categoryId", ""), x.value("publisher", ""), x.value("publishTime", ""),
            x.value("price", 0.0), x.value("totalNum", 0), x.value("availableNum", 0)});
    }
    if (j.contains("copies")) for (const auto& x : j["copies"]) {
        copies_.push_back({x.value("copyId", ""), x.value("bookId", ""), x.value("location", ""),
            CopyStatusFromName(x.value("copyStatus", "AVAILABLE")), x.value("remark", "")});
    }
    if (j.contains("records")) for (const auto& x : j["records"]) {
        records_.push_back({x.value("borrowId", ""), x.value("phonenumber", ""), x.value("copyId", ""),
            x.value("borrowTime", ""), x.value("dueTime", ""), x.value("returnTime", ""),
            x.value("fine", 0.0), x.value("renewCount", 0), x.value("borrowAdminId", ""),
            x.value("returnAdminId", ""), x.value("remark", "")});
    }
    if (j.contains("params")) for (const auto& x : j["params"]) {
        params_.push_back({x.value("paramKey", ""), x.value("paramValue", ""),
            x.value("description", "")});
    }
}

// ---------- 查找 ----------
model::UserRecord* Store::findUser(const std::string& phone) {
    for (auto& u : users_) if (u.phonenumber == phone) return &u;
    return nullptr;
}
model::AdminRecord* Store::findAdmin(const std::string& phone) {
    for (auto& a : admins_) if (a.phonenumber == phone) return &a;
    return nullptr;
}
model::BookRecord* Store::findBook(const std::string& bookId) {
    for (auto& b : books_) if (b.bookId == bookId) return &b;
    return nullptr;
}
model::CopyRecord* Store::findCopy(const std::string& copyId) {
    for (auto& c : copies_) if (c.copyId == copyId) return &c;
    return nullptr;
}
model::BorrowRecord* Store::findRecord(const std::string& borrowId) {
    for (auto& r : records_) if (r.borrowId == borrowId) return &r;
    return nullptr;
}
model::CategoryRecord* Store::findCategory(const std::string& categoryId) {
    for (auto& c : categories_) if (c.categoryId == categoryId) return &c;
    return nullptr;
}
model::SystemParam* Store::findParam(const std::string& key) {
    for (auto& p : params_) if (p.paramKey == key) return &p;
    return nullptr;
}

double Store::paramDouble(const std::string& key, double def) const {
    for (const auto& p : params_) if (p.paramKey == key) {
        try { return std::stod(p.paramValue); } catch (...) { return def; }
    }
    return def;
}
int Store::paramInt(const std::string& key, int def) const {
    for (const auto& p : params_) if (p.paramKey == key) {
        try { return std::stoi(p.paramValue); } catch (...) { return def; }
    }
    return def;
}

} // namespace storage
