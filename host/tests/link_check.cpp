// 链路自测：登录 → 借书 → 还书 → 赔偿，并验证重复归还拦截。
// 临时驱动，复用 host/src 服务层与存储层真实代码；数据写入 tests/test_data。
#include "service/Services.h"
#include <iostream>
#include <string>

using json = nlohmann::json;

static void line(const std::string& tag, const json& r) {
    std::cout << "[" << tag << "] ok=" << (r.value("ok", false) ? 1 : 0)
              << " | " << r.value("message", "") << "\n";
    if (r.contains("data") && !r["data"].is_null())
        std::cout << "    data=" << r["data"].dump() << "\n";
}

int main() {
    service::LibraryService svc("test_data");

    line("1-admin-login", svc.login("10000000000", "admin123"));
    line("2-reader-login", svc.login("13800000001", "123456"));
    line("3-wrong-pass(should fail)", svc.login("13800000001", "wrong"));

    json books = svc.searchBooks(json::object());
    std::string copyId;
    for (auto& b : books["data"]) {
        if (b.value("bookId", "") == "B002" && b.contains("availableCopies") && !b["availableCopies"].empty())
            copyId = b["availableCopies"][0].get<std::string>();
    }
    std::cout << "    B002 available copy=" << copyId << "\n";

    json br = svc.borrow("13800000001", copyId);
    line("4-borrow", br);
    std::string borrowId = br.value("data", json::object()).value("borrowId", "");

    line("5-return-seed", svc.returnBook("BR2026001", "10000000000"));
    line("6-return-new", svc.returnBook(borrowId, "10000000000"));
    line("7-stockout-damage", svc.stockOut(copyId, "damaged"));
    line("8-compensate", svc.compensate(borrowId));
    line("9-return-dup(should fail)", svc.returnBook(borrowId, "10000000000"));

    json users = svc.listUsers(json::object());
    for (auto& u : users["data"]) {
        if (u.value("phone", "") == "13800000001")
            std::cout << "    zhangsan balance=" << u["balance"]
                      << " borrowed=" << u["borrowedNum"] << " status=" << u["status"] << "\n";
    }
    return 0;
}
