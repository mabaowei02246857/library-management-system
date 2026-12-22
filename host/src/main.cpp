#include <windows.h>
#include <wrl.h>
#include <string>
#include <filesystem>

#include "WebView2.h"
#include "Bridge.h"

using namespace Microsoft::WRL;

namespace fs = std::filesystem;

// ---- 全局宿主状态 ----
static HWND                                   g_hWnd = nullptr;
static ComPtr<ICoreWebView2Controller>        g_controller;
static ComPtr<ICoreWebView2>                    g_webview;
static bridge::MessageBridge*                  g_bridge = nullptr;

// UTF-8 字符串转宽字符
static std::wstring ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), len);
    return w;
}

// 宽字符转 UTF-8 字符串
static std::string ToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), len, nullptr, nullptr);
    return s;
}

// 当前 exe 所在目录
static std::wstring ExeDir() {
    wchar_t buf[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return fs::path(buf).parent_path().wstring();
}

// 收到前端消息：交 Bridge 处理并回包
static HRESULT OnWebMessageReceived(ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args) {
    LPWSTR message = nullptr;
    if (FAILED(args->TryGetWebMessageAsString(&message)) || !message) return S_OK;

    std::string utf8;
    int len = WideCharToMultiByte(CP_UTF8, 0, message, -1, nullptr, 0, nullptr, nullptr);
    if (len > 0) {
        utf8.resize(len - 1);
        WideCharToMultiByte(CP_UTF8, 0, message, -1, utf8.data(), len, nullptr, nullptr);
    }
    CoTaskMemFree(message);

    std::string reply = g_bridge->handle(utf8);
    sender->PostWebMessageAsString(ToWide(reply).c_str());
    return S_OK;
}

// Controller 创建完成后配置 WebView2
static void OnControllerCreated(ICoreWebView2Controller* controller) {
    g_controller = controller;
    controller->get_CoreWebView2(&g_webview);

    ComPtr<ICoreWebView2Settings> settings;
    if (SUCCEEDED(g_webview->get_Settings(&settings))) {
        settings->put_AreDefaultScriptDialogsEnabled(TRUE);
    }

    // 虚拟主机名映射前端构建产物目录（ICoreWebView2_3 扩展接口）
    ComPtr<ICoreWebView2_3> webView3;
    if (SUCCEEDED(g_webview.As(&webView3))) {
        std::wstring folder = ExeDir() + L"\\webview";
        webView3->SetVirtualHostNameToFolderMapping(
            L"app.local", folder.c_str(),
            COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_ALLOW);
    }

    // 注册前端消息接收
    EventRegistrationToken token;
    g_webview->add_WebMessageReceived(
        Callback<ICoreWebView2WebMessageReceivedEventHandler>(
            [](ICoreWebView2* s, ICoreWebView2WebMessageReceivedEventArgs* a) -> HRESULT {
                return OnWebMessageReceived(s, a);
            }).Get(), &token);

    RECT rc;
    GetClientRect(g_hWnd, &rc);
    g_controller->put_Bounds(RECT{ 0, 0, rc.right - rc.left, rc.bottom - rc.top });

    g_webview->Navigate(L"https://app.local/index.html");
}

// 环境创建完成后创建 Controller
static void OnEnvironmentCreated(ICoreWebView2Environment* env) {
    env->CreateCoreWebView2Controller(
        g_hWnd,
        Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
            [](HRESULT, ICoreWebView2Controller* controller) -> HRESULT {
                if (controller) OnControllerCreated(controller);
                return S_OK;
            }).Get());
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_SIZE:
            if (g_controller) {
                RECT rc; GetClientRect(hwnd, &rc);
                g_controller->put_Bounds(RECT{ 0, 0, rc.right - rc.left, rc.bottom - rc.top });
            }
            return 0;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
    // 声明 Per-Monitor V2 DPI 感知（值 -4）：必须在创建窗口前调用，避免高分屏/系统缩放下
    // 被系统位图拉伸，导致 WebView2 内文字发虚、边缘出现锯齿
    SetProcessDpiAwarenessContext((DPI_AWARENESS_CONTEXT)-4);

    const wchar_t* cls = L"LibrarySystemHost";
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = cls;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    // 数据文件存放在 exe 同级 data 目录，缺失时由服务层写入种子数据
    fs::path dataDir = fs::path(ExeDir()) / "data";
    g_bridge = new bridge::MessageBridge(ToUtf8(dataDir.wstring()));

    g_hWnd = CreateWindowW(cls, L"图书管理系统", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 1280, 800, nullptr, nullptr, hInstance, nullptr);
    ShowWindow(g_hWnd, nCmdShow);

    CreateCoreWebView2EnvironmentWithOptions(
        nullptr, nullptr, nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [](HRESULT, ICoreWebView2Environment* env) -> HRESULT {
                if (env) OnEnvironmentCreated(env);
                return S_OK;
            }).Get());

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}
