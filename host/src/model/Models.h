#pragma once
#include <string>

namespace model {

// 副本状态：可借 / 已借 / 损坏 / 遗失
enum class CopyStatus { AVAILABLE, BORROWED, DAMAGED, LOST };

// 读者状态：正常 / 停用 / 注销
enum class UserStatus { NORMAL, DISABLED, CANCELED };

// 读者记录（user 表）
struct UserRecord {
    std::string phonenumber;   // 主键，手机号
    std::string name;          // 姓名
    std::string passwordHash;  // 密码哈希
    double      balance = 0.0; // 账户余额
    int         borrowedNum = 0; // 当前已借数量
    UserStatus  status = UserStatus::NORMAL;
};

// 管理员记录（admin 表）
struct AdminRecord {
    std::string phonenumber;
    std::string adminname;
    std::string passwordHash;
};

// 图书类别记录（category 表）
struct CategoryRecord {
    std::string categoryId;
    std::string categoryName;
    std::string remark;
};

// 书目记录（book 表）
struct BookRecord {
    std::string bookId;
    std::string bookName;
    std::string author;
    std::string categoryId;
    std::string publisher;
    std::string publishTime;
    double      price = 0.0;
    int         totalNum = 0;
    int         availableNum = 0;
};

// 副本记录（book_copy 表）
struct CopyRecord {
    std::string copyId;
    std::string bookId;
    std::string location;
    CopyStatus  copyStatus = CopyStatus::AVAILABLE;
    std::string remark;
};

// 借阅记录（borrow_record 表）
struct BorrowRecord {
    std::string borrowId;
    std::string phonenumber;
    std::string copyId;
    std::string borrowTime;
    std::string dueTime;
    std::string returnTime;    // 空表示未归还
    double      fine = 0.0;
    int         renewCount = 0;
    std::string borrowAdminId;
    std::string returnAdminId;
    std::string remark;        // 备注：余额不足需补缴等登记信息
};

// 系统参数记录（system_param 表）
struct SystemParam {
    std::string paramKey;
    std::string paramValue;
    std::string description;
};

} // namespace model
