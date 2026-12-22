# 图书管理系统 — WebView2 + Vue + C++

面向实验五「系统编码与单元测试」的桌面应用骨架：
- **前端**：Vue 3 + Vite，负责界面与交互，构建为静态产物。
- **宿主**：C++ Win32 桌面程序，通过 WebView2 加载前端页面。
- **通信**：前端 `postMessage` ↔ 宿主 `WebMessageReceived`，JSON 消息按 `type` 分发到业务服务。
- **业务**：模块划分与数据结构对齐《详细设计方案》（M1 读者服务 / M2 馆藏 / M3 借阅 / M4 用户 / M5 基础信息）。借书、归还与超期罚金、续借判定、赔偿计算四个核心过程已按 PDL 落地，数据经 JSON 文件持久化。

## 种子账号
- 管理员：`10000000000 / admin123`
- 读者：`13800000001 / 123456`（张三）、`13800000002 / 123456`（李四）

首次运行在 exe 同级 `data/library.json` 生成种子数据（读者、管理员、类别、书目、副本、在借记录、系统参数）；后续读写均持久化到该文件，删除文件即可恢复初始种子。

## 目录结构

```
图书管理系统/
├─ frontend/                 Vue3 + Vite
│  ├─ src/
│  │  ├─ api/bridge.js       前后端消息封装（reqId 配对 Promise，含浏览器 mock 降级）
│  │  ├─ router/             路由：登录 / 读者 / 管理员
│  │  ├─ views/              Login.vue / Reader.vue / Admin.vue
│  │  └─ styles/
│  ├─ public/bg/            登录页与主界面背景图（JPEG，构建时原样拷入 webview/bg）
│  └─ vite.config.js         产物输出到 ../host/webview
├─ host/                     C++ Win32 + WebView2
│  ├─ src/
│  │  ├─ main.cpp            窗口、WebView2 初始化、虚拟主机映射、消息收发
│  │  ├─ Bridge.h/.cpp       消息解析与按 type 分发
│  │  ├─ model/Models.h      7 个结构体与状态枚举
│  │  ├─ service/Services.h/.cpp  业务服务（登录、借阅、馆藏、用户、基础信息）
│  │  └─ storage/Store.h/.cpp     种子数据载入与 JSON 文件持久化
│  ├─ webview/               前端构建产物（运行时加载）
│  ├─ data/                  运行时生成的 library.json（首次启动自动创建）
│  ├─ LibrarySystem.sln
│  └─ LibrarySystem.vcxproj  NuGet: Microsoft.Web.WebView2、nlohmann.json
└─ docs/接口约定.md           前后端消息接口清单
```

## 构建与运行

### 1. 前端
```bash
cd frontend
npm install
npm run build      # 产物输出到 host/webview
```
开发调试可 `npm run dev`，浏览器内使用本地 mock 数据。

### 2. C++ 宿主
用 Visual Studio 2026 打开 `host/LibrarySystem.sln`，选择 `x64 / Debug` 生成；
或命令行：
```powershell
& "D:\VS 2026\MSBuild\Current\Bin\MSBuild.exe" `
  host\LibrarySystem.vcxproj /t:Restore,Build /p:Configuration=Debug /p:Platform=x64
```
生成后 `host\x64\Debug\LibrarySystem.exe`，生成后事件会自动把 `webview` 资源与 WebView2Loader.dll 部署到输出目录。

### 3. 运行
直接启动 `LibrarySystem.exe`；WebView2 Runtime 需已安装（本机 158.x）。

## 通信协议
请求：`{ "type": "login", "reqId": "r1", "payload": { } }`
响应：`{ "type": "login", "reqId": "r1", "ok": true, "data": { }, "message": "" }`

接口清单见 `docs/接口约定.md`。
