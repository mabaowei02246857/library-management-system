#pragma once
#include <string>
#include <vector>
#include "model/Models.h"
#include "storage/Store.h"
#include <nlohmann/json.hpp>

namespace service {

using json = nlohmann::json;

// 业务服务：对应详细设计方案 M1～M5 模块。
// 数据经 storage::Store 持久化到 JSON 文件；业务变更后由 Store::persist() 落盘。
class LibraryService {
public:
    explicit LibraryService(const std::string& dataDir);

    // 4.2 登录认证与角色分派
    json login(const std::string& phone, const std::string& password);

    // M1 读者服务
    json registerAccount(const std::string& name, const std::string& phone, const std::string& password);
    json updateProfile(const std::string& phone, const std::string& name);
    json changePassword(const std::string& phone, const std::string& oldPassword, const std::string& newPassword);
    json recharge(const std::string& phone, double amount);
    json searchBooks(const json& condition);
    json borrow(const std::string& phone, const std::string& copyId);
    json renew(const std::string& borrowId);
    json myRecords(const std::string& phone);

    // M2 馆藏管理
    json listBooks(const json& condition);
    json listCopies(const std::string& bookId);
    json updateBook(const std::string& bookId, const json& info);
    json stockIn(const std::string& bookId, int count, const std::string& location);
    json stockOut(const std::string& copyId, const std::string& reason);

    // M3 借阅管理
    json returnBook(const std::string& borrowId, const std::string& adminId);
    json compensate(const std::string& borrowId);
    json queryRecordByPhone(const std::string& phone);
    json queryRecordByCopy(const std::string& copyId);
    json updateRecord(const std::string& borrowId, const json& corrected, const std::string& adminId);
    json deleteRecord(const std::string& borrowId, const std::string& adminId);

    // M4 用户管理
    json listUsers(const json& condition);
    json addUser(const std::string& name, const std::string& phone, const std::string& password);
    json deleteUser(const std::string& phone);

    // M5 基础信息维护
    json listCategories();
    json saveCategory(const std::string& action, const json& category);
    json listParams();
    json saveParam(const std::string& key, const std::string& value);

    static json fail(const std::string& message);
    static json ok(const json& data, const std::string& message = "");

    // 仅供测试驱动构造特殊前置使用，不参与业务流程。
    storage::Store& debugStore() { return store_; }

private:
    storage::Store store_;

    // 序列化辅助
    json userToJson(const model::UserRecord& u);
    json bookToJson(const model::BookRecord& b);
    json copyToJson(const model::CopyRecord& c);
    json recordToJson(const model::BorrowRecord& r);
    std::string categoryNameOf(const std::string& categoryId);
    std::string bookNameOf(const std::string& bookId);
    std::string nextBorrowId();
    // 校验经办编号是否为在册管理员（6.6 记录删除/更正的管理员权限闸）
    bool isAdmin(const std::string& adminId);
};

} // namespace service
