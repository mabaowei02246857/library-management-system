#pragma once
#include <string>
#include "service/Services.h"

namespace bridge {

// 消息桥接：解析 WebView2 收到的前端消息，分发到 LibraryService，生成回包 JSON。
class MessageBridge {
public:
    explicit MessageBridge(const std::string& dataDir);

    // 输入前端消息字符串，输出回包字符串（供 PostWebMessageAsString）
    std::string handle(const std::string& rawMessage);

private:
    service::LibraryService service_;

    nlohmann::json dispatch(const std::string& type, const nlohmann::json& payload);
};

} // namespace bridge
