#include "Bridge.h"

namespace bridge {

using json = nlohmann::json;

static std::string str(const json& p, const char* key) {
    return p.contains(key) && p[key].is_string() ? p[key].get<std::string>() : std::string();
}
static double num(const json& p, const char* key) {
    return p.contains(key) && p[key].is_number() ? p[key].get<double>() : 0.0;
}
static int intNum(const json& p, const char* key) {
    return p.contains(key) && p[key].is_number() ? p[key].get<int>() : 0;
}

MessageBridge::MessageBridge(const std::string& dataDir) : service_(dataDir) {}

json MessageBridge::dispatch(const std::string& type, const json& p) {
    if (type == "login")            return service_.login(str(p, "phone"), str(p, "password"));
    if (type == "register")         return service_.registerAccount(str(p, "name"), str(p, "phone"), str(p, "password"));
    if (type == "updateProfile")     return service_.updateProfile(str(p, "phone"), str(p, "name"));
    if (type == "changePassword")    return service_.changePassword(str(p, "phone"), str(p, "oldPassword"), str(p, "newPassword"));
    if (type == "recharge")          return service_.recharge(str(p, "phone"), num(p, "amount"));
    if (type == "searchBooks")       return service_.searchBooks(p);
    if (type == "borrow")            return service_.borrow(str(p, "phone"), str(p, "copyId"));
    if (type == "renew")             return service_.renew(str(p, "borrowId"));
    if (type == "myRecords")         return service_.myRecords(str(p, "phone"));

    if (type == "listBooks")        return service_.listBooks(p);
    if (type == "listCopies")        return service_.listCopies(str(p, "bookId"));
    if (type == "updateBook")        return service_.updateBook(str(p, "bookId"), p);
    if (type == "stockIn")           return service_.stockIn(str(p, "bookId"), intNum(p, "count"), str(p, "location"));
    if (type == "stockOut")          return service_.stockOut(str(p, "copyId"), str(p, "reason"));

    if (type == "returnBook")       return service_.returnBook(str(p, "borrowId"), str(p, "adminId"));
    if (type == "compensate")        return service_.compensate(str(p, "borrowId"));
    if (type == "queryRecordByPhone") return service_.queryRecordByPhone(str(p, "phone"));
    if (type == "queryRecordByCopy")  return service_.queryRecordByCopy(str(p, "copyId"));
    if (type == "updateRecord")      return service_.updateRecord(str(p, "borrowId"), p, str(p, "adminId"));
    if (type == "deleteRecord")      return service_.deleteRecord(str(p, "borrowId"), str(p, "adminId"));

    if (type == "listUsers")         return service_.listUsers(p);
    if (type == "addUser")           return service_.addUser(str(p, "name"), str(p, "phone"), str(p, "password"));
    if (type == "deleteUser")        return service_.deleteUser(str(p, "phone"));

    if (type == "listCategories")    return service_.listCategories();
    if (type == "saveCategory")      return service_.saveCategory(str(p, "action"),
                                            p.contains("category") ? p["category"] : p);
    if (type == "listParams")        return service_.listParams();
    if (type == "saveParam")         return service_.saveParam(str(p, "key"), str(p, "value"));

    return service::LibraryService::fail("未知接口：" + type);
}

std::string MessageBridge::handle(const std::string& rawMessage) {
    json req;
    try {
        req = json::parse(rawMessage);
    } catch (...) {
        return json{ {"ok", false}, {"message", "消息格式错误"} }.dump();
    }

    std::string type = req.contains("type") ? req["type"].get<std::string>() : "";
    std::string reqId = req.contains("reqId") ? req["reqId"].get<std::string>() : "";
    json payload = req.contains("payload") ? req["payload"] : json::object();

    json result = dispatch(type, payload);

    json resp;
    resp["type"] = type;
    resp["reqId"] = reqId;
    resp["ok"] = result.value("ok", false);
    resp["data"] = result.contains("data") ? result["data"] : nullptr;
    resp["message"] = result.contains("message") ? result["message"] : "";
    return resp.dump();
}

} // namespace bridge
