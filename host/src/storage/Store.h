#pragma once
#include <string>
#include <vector>
#include <filesystem>
#include "model/Models.h"
#include <nlohmann/json.hpp>

namespace storage {

using json = nlohmann::json;

// 持久化存储：持有七类记录容器，启动时从 JSON 文件载入（缺失则写种子数据），
// 业务变更后调用 persist() 落盘。对应详细设计方案的 user / admin / category /
// book / book_copy / borrow_record / system_param 七张数据表。
class Store {
public:
    explicit Store(const std::string& dataDir);

    // 落盘到 dataDir/library.json
    void persist();

    std::vector<model::UserRecord>&     users()     { return users_; }
    std::vector<model::AdminRecord>&    admins()    { return admins_; }
    std::vector<model::CategoryRecord>& categories(){ return categories_; }
    std::vector<model::BookRecord>&     books()     { return books_; }
    std::vector<model::CopyRecord>&     copies()    { return copies_; }
    std::vector<model::BorrowRecord>&   records()   { return records_; }
    std::vector<model::SystemParam>&   params()    { return params_; }

    // 查找辅助（返回 nullptr 表示不存在）
    model::UserRecord*     findUser(const std::string& phone);
    model::AdminRecord*   findAdmin(const std::string& phone);
    model::BookRecord*     findBook(const std::string& bookId);
    model::CopyRecord*     findCopy(const std::string& copyId);
    model::BorrowRecord*  findRecord(const std::string& borrowId);
    model::CategoryRecord* findCategory(const std::string& categoryId);
    model::SystemParam*   findParam(const std::string& key);

    // 参数读取（缺省回退默认值）
    double paramDouble(const std::string& key, double def) const;
    int    paramInt(const std::string& key, int def) const;

    // ---- 静态工具 ----
    static std::string hashPassword(const std::string& password);
    static std::string nowString();
    static std::string addDays(const std::string& time, int days);
    // 超期天数：当前时间晚于应还时间时返回向上取整的天数差，否则 0
    static int overdueDays(const std::string& dueTime);

private:
    void load();
    void seed();
    void toJson(json& j) const;
    void fromJson(const json& j);

    std::wstring filePath_;

    std::vector<model::UserRecord>     users_;
    std::vector<model::AdminRecord>    admins_;
    std::vector<model::CategoryRecord>  categories_;
    std::vector<model::BookRecord>      books_;
    std::vector<model::CopyRecord>      copies_;
    std::vector<model::BorrowRecord>    records_;
    std::vector<model::SystemParam>     params_;
};

} // namespace storage
