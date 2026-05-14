# AI Model Access — 全栈开发计划

## TL;DR

> **Quick Summary**: 在现有 SDK 层（DeepSeek/Ollama Provider）之上，构建完整的 ChatServer（HTTP 服务 + 内嵌前端页面）、LLMManager、SessionManager、DataManager（SQLite 持久化）四层架构，实现可浏览器访问的 AI 聊天应用。
>
> **Deliverables**:
> - 修复后的 SDK 核心类型（enum / Session.id / Message 构造）
> - 修复后的 OllamaProvider（含流式输出 SendMessageStream）
> - CMake 构建系统 + Google Test 测试框架
> - DataManager（SQLite: users / sessions / messages 三表 CRUD）
> - SessionManager（会话管理）
> - LLMManager（Provider 工厂 + 消息路由）
> - ChatServer HTTP 服务（REST API + SSE 流式端点 + 前端静态文件服务）
> - 内嵌前端聊天页面（HTML/CSS/JS）
> - 完整单元测试 + 集成测试
>
> **Estimated Effort**: Medium (14 implementation tasks + 4 verification)
> **Parallel Execution**: YES — 3 waves + final verification
> **Critical Path**: T1 → T6 → T8 → T10 → T12 → T14 → FINAL

---

## Context

### Original Request
用户拥有一个 C++ AI 模型接入 SDK 项目，已有 DeepSeek 和 Ollama 两个 Provider 实现。计划在此基础上构建完整的 ChatServer 应用层（HTTP 服务、会话管理、数据库持久化、前端页面），最终实现可在网页端运行的 AI 聊天应用。

### Interview Summary
**Key Discussions**:
- **Web 前端**: 内嵌前端页面 — C++ 服务器直接 serve HTML/CSS/JS，浏览器访问即可聊天
- **用户认证**: 暂无认证 — users 表预留但不实现登录/鉴权逻辑
- **Logger 依赖**: 已有外部库 — 系统已安装，CMake 中直接 `find_package` 或 `link_libraries`
- **数据库**: 完整三表设计 — users/sessions/messages（users 表仅建表，无认证代码）
- **构建系统**: CMake + 系统依赖 — 假设 httplib/jsoncpp/sqlite3/gtest 已通过系统包管理器安装
- **Provider 范围**: 仅 DeepSeek + Ollama（修复）— ChatGPT/Gemini 不在本期范围
- **测试策略**: Google Test 单元测试框架
- **Bug 修复**: 一并修复 OllamaProvider 的 enum 错误 + 实现流式输出

**Research Findings**:
- `LLMProviders` enum 目前只有 DEEPSEEK/CHATGPT/GEMINI，缺少 OLLAMA — OllamaProvider 错误地使用了 `DEEPSEEK`
- `Session` 结构体没有 `id` 字段 — 无法进行 CRUD 操作
- `Message` 构造函数未初始化 `id` 和 `timestamp` 字段
- Ollama API 请求体使用 `"message"`（单数），实际需要 `"messages"`（复数）
- 当前流式回调设计是单例模式（`SetStreamCallBack`）— 无法支持并发流式请求
- `CMakeLists.txt` 是空文件 — 需要从零编写

### Metis Review
**Identified Gaps** (addressed):
1. **线程模型**: 采用单线程 MVP（cpp-httplib 默认单线程），避免当前 Provider 共享状态导致的竞态条件。后续可升级为连接池模式。
2. **流式架构**: 改为 per-request callback — 每次调用 `SendMessageStream` 时传入回调，而非在 Provider 实例上预设。
3. **Provider 工厂**: LLMManager 根据 Session 中的 `LLMProviders` 枚举动态实例化对应 Provider（每请求新建实例，避免状态泄漏）。
4. **Session ID**: 使用 UUID 字符串，由 SessionManager 生成。
5. **HTTP API 契约**: 定义了完整的 REST 路由和请求/响应格式（见 ChatServer 任务）。
6. **错误传播**: 定义统一 JSON 错误响应格式 `{"error": "message", "code": N}`。
7. **前端服务**: 静态文件从 `server/static/` 目录 serve，使用 cpp-httplib 的 `set_mount_point`。
8. **Message 角色**: 支持 "system"/"user"/"assistant"（OpenAI 兼容）。
9. **服务器配置**: 环境变量 `AI_SERVER_PORT`(默认8080)、`AI_DB_PATH`(默认./data/ai_access.db)。
10. **DeepSeekProvider**: 保持原有实现不变（已验证可用）。

---

## Work Objectives

### Core Objective
构建一个完整的 C++ AI 聊天服务器，用户可通过浏览器访问前端页面，创建会话并与 DeepSeek/Ollama 模型进行对话（支持流式输出），所有数据通过 SQLite 持久化。

### Concrete Deliverables
- `sdk/comm/comm.hpp` — 修复后的核心类型定义
- `sdk/providers/OllamaProvider.hpp` — 修复后含流式输出的 Ollama Provider
- `CMakeLists.txt` (root) + `sdk/CMakeLists.txt` + `server/CMakeLists.txt` — 完整构建系统
- `sdk/manager/DataManager.hpp/.cpp` — SQLite 数据访问层
- `sdk/manager/SessionManager.hpp/.cpp` — 会话管理
- `sdk/manager/LLMManager.hpp/.cpp` — AI 模型通信管理
- `server/ChatServer.hpp/.cpp` — HTTP 服务主程序
- `server/static/index.html` + `style.css` + `app.js` — 前端聊天页面
- `sdk/test/test_*.cpp` — Google Test 单元测试（DataManager / SessionManager / LLMManager / ChatServer）

### Definition of Done
- [ ] `cmake --build build` 零错误编译通过
- [ ] `cd build && ctest` 所有测试通过
- [ ] `./build/server/ai_chat_server` 启动后浏览器可访问 `http://localhost:8080`
- [ ] 前端可创建会话、发送消息、看到 AI 回复
- [ ] 刷新页面后会话和消息仍然存在（SQLite 持久化）
- [ ] DeepSeek 流式输出在页面实时显示

### Must Have
- CMake 构建系统可编译
- OllamaProvider 流式输出可用
- ChatServer 至少支持 `GET /`（前端）、`POST/DELETE /api/sessions`、`GET /api/sessions/:id`、`POST /api/sessions/:id/messages`、`POST /api/sessions/:id/messages/stream`
- SQLite 三表自动建表
- 前端可完成完整聊天流程
- Google Test 覆盖核心模块

### Must NOT Have (Guardrails)
- **NO 用户认证逻辑** — users 表仅建表，不实现注册/登录/鉴权
- **NO ChatGPT/Gemini Provider**
- **NO 包管理器**（conan/vcpkg）— 仅使用系统级依赖
- **NO 多线程** — 服务器单线程运行
- **NO 生产级部署配置**（systemd/nginx 等）
- **NO 破坏 DeepSeekProvider 现有行为**
- **NO 修改 comm.hpp 的 public API**（只添加新字段，不删除/重命名已有接口）

---

## Verification Strategy

> **ZERO HUMAN INTERVENTION** — ALL verification is agent-executed. No exceptions.
> Acceptance criteria requiring "user manually tests/confirms" are FORBIDDEN.

### Test Decision
- **Infrastructure exists**: NO（当前无测试框架）
- **Automated tests**: YES (TDD — 先写测试，再写实现)
- **Framework**: Google Test (gtest)，通过 CMake `find_package(GTest REQUIRED)` 引入
- **TDD 流程**: 每个模块先写测试用例 → 编译失败(RED) → 实现最小代码 → 测试通过(GREEN) → 必要时重构

### QA Policy
Every task MUST include agent-executed QA scenarios (see TODO template below).
Evidence saved to `.sisyphus/evidence/task-{N}-{scenario-slug}.{ext}`.

- **Frontend/UI**: Use Playwright — 打开浏览器、导航、填表、点击、断言 DOM 状态、截图
- **CLI/Build**: Use Bash — 运行 cmake/build 命令、检查退出码、验证二进制文件存在
- **API/Backend**: Use Bash (curl) — 发送 HTTP 请求、断言状态码和响应 JSON 字段
- **Database**: Use Bash (sqlite3 CLI) — 查询验证表结构和数据

---

## Execution Strategy

### Parallel Execution Waves

```
Wave 1 (Start Immediately — 基础设施 + 修复, 5 tasks):
├── T1: 修复 comm.hpp 核心类型 [quick]
├── T2: CMake 构建系统 [quick]
├── T3: Google Test 框架搭建 [quick]
├── T4: 修复 OllamaProvider [quick]
└── T5: DataManager 头文件 + 建表 [quick]

Wave 2 (After Wave 1 — 核心业务模块, 6 tasks):
├── T6: DataManager 完整实现 [unspecified-high]
├── T7: DataManager 单元测试 [quick]
├── T8: SessionManager 实现 [unspecified-high]
├── T9: SessionManager 单元测试 [quick]
├── T10: LLMManager 实现 [unspecified-high]
└── T11: LLMManager 单元测试 [quick]

Wave 3 (After Wave 2 — 服务端 + 前端, 4 tasks):
├── T12: ChatServer HTTP 实现 [unspecified-high]
├── T13: 内嵌前端聊天页面 [visual-engineering]
├── T14: ChatServer 集成测试 [unspecified-high]
└── T15: Streaming 端到端测试 [unspecified-high]

Wave FINAL (After ALL tasks — 4 parallel reviews):
├── F1: Plan compliance audit [oracle]
├── F2: Code quality review [unspecified-high]
├── F3: Real manual QA [unspecified-high]
├── F4: Scope fidelity check [deep]

Critical Path: T1 → T6 → T8 → T10 → T12 → T14 → FINAL
Parallel Speedup: ~55% faster than sequential
Max Concurrent: 6 (Waves 1 & 2)
```

### Dependency Matrix

| Task | Depends On | Blocks |
|------|-----------|--------|
| T1 | — | T4, T5, T6, T8, T10 |
| T2 | — | T3, T6, T12 |
| T3 | T2 | T7, T9, T11, T14, T15 |
| T4 | T1 | T10 |
| T5 | T1 | T6, T8 |
| T6 | T1, T5 | T7, T8 |
| T7 | T3, T6 | — |
| T8 | T1, T5, T6 | T9, T12 |
| T9 | T3, T8 | — |
| T10 | T1, T4 | T11, T12 |
| T11 | T3, T10 | — |
| T12 | T2, T8, T10 | T13, T14, T15 |
| T13 | T12 | — |
| T14 | T3, T12 | — |
| T15 | T3, T12 | — |

### Agent Dispatch Summary
- **Wave 1**: 5 tasks — T1→quick, T2→quick, T3→quick, T4→quick, T5→quick
- **Wave 2**: 6 tasks — T6→unspecified-high, T7→quick, T8→unspecified-high, T9→quick, T10→unspecified-high, T11→quick
- **Wave 3**: 4 tasks — T12→unspecified-high, T13→visual-engineering, T14→unspecified-high, T15→unspecified-high
- **FINAL**: 4 tasks — F1→oracle, F2→unspecified-high, F3→unspecified-high, F4→deep

---

## TODOs

### Wave 1: Foundation（基础设施 + 代码修复）

- [x] 1. 修复 comm.hpp 核心类型定义

  **What to do**:
  - 在 `LLMProviders` enum 中添加 `OLLAMA` 成员
  - 在 `Session` 结构体中添加 `std::string id` 字段
  - 修复 `Message` 构造函数：自动生成 `id`（UUID），自动设置 `timestamp`（`std::time(nullptr)`）
  - 确认 `Message::id` 和 `Message::timestamp` 在构造时正确初始化
  - 在 `Message` 结构体中添加默认构造函数

  **Must NOT do**:
  - 不要删除或重命名已有 enum 成员（DEEPSEEK/CHATGPT/GEMINI 保留）
  - 不要修改 `LLMProvider` 抽象类的 public 接口签名
  - 不要移除 `Config` 结构体
  - 不要更改 namespace

  **Recommended Agent Profile**:
  - **Category**: `quick`
    - Reason: 单文件修改，改动范围明确，无复杂逻辑
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - None needed — pure C++ struct/enum modification

  **Parallelization**:
  - **Can Run In Parallel**: YES
  - **Parallel Group**: Wave 1 (with T2, T3)
  - **Blocks**: T4, T5, T6, T8, T10
  - **Blocked By**: None (can start immediately)

  **References**:
  - `sdk/comm/comm.hpp:25-30` — Current `LLMProviders` enum, add `OLLAMA` before or after existing members
  - `sdk/comm/comm.hpp:37-47` — `Message` constructor, add `id` generation and `timestamp` initialization
  - `sdk/comm/comm.hpp:48-54` — `Session` struct, add `std::string id` field
  - `sdk/providers/OllamaProvider.hpp:13` — Evidence of the bug: `_model.provider = DEEPSEEK` — this must become `OLLAMA` after T1

  **Acceptance Criteria**:

  **If TDD (tests enabled):**
  - [ ] 编译通过：包含 comm.hpp 的代码零编译错误
  - [ ] DeepSeekProvider.hpp 编译无变化（API 兼容验证）

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: 编译验证 — enum 修改不破坏已有代码
    Tool: Bash
    Preconditions: T2 (CMake) 已完成
    Steps:
      1. cmake --build build 2>&1
      2. 检查退出码为 0
      3. 确认无编译错误
    Expected Result: 编译成功，零错误
    Failure Indicators: 任何编译错误（尤其是 DeepSeekProvider 相关的 undefined symbol）
    Evidence: .sisyphus/evidence/task-1-compile.txt

  Scenario: Session.id 字段存在且可赋值
    Tool: Bash (编译测试)
    Preconditions: T2 已完成
    Steps:
      1. 创建临时 .cpp 文件：`Session s; s.id = "test-123";`
      2. g++ -std=c++17 -I sdk/comm -fsyntax-only 临时文件
    Expected Result: 编译通过
    Failure Indicators: 编译错误 "'id' is not a member of 'Session'"
    Evidence: .sisyphus/evidence/task-1-session-id.txt
  ```

  **Evidence to Capture**:
  - [ ] `task-1-compile.txt` — cmake build 输出
  - [ ] `task-1-session-id.txt` — 临时编译测试输出

  **Commit**: YES (单独提交)
  - Message: `fix(sdk): add OLLAMA enum, Session::id, fix Message constructor`
  - Files: `sdk/comm/comm.hpp`

---

- [x] 2. 编写 CMake 构建系统

  **What to do**:
  - 编写根目录 `CMakeLists.txt`：
    - `cmake_minimum_required(VERSION 3.16)`
    - `project(ai-model-access VERSION 0.1.0 LANGUAGES CXX)`
    - `set(CMAKE_CXX_STANDARD 17)`
    - `add_subdirectory(sdk)`
    - `add_subdirectory(server)`
  - 编写 `sdk/CMakeLists.txt`：
    - 创建 `ai_sdk` 静态库目标
    - 添加 comm.hpp、providers/*.hpp、manager/*.hpp/.cpp 为源文件
    - `find_package` 引入依赖：httplib, jsoncpp, SQLite3, OpenSSL, pthread, Logger
    - 设置 include 路径
  - 编写 `server/CMakeLists.txt`：
    - 创建 `ai_chat_server` 可执行目标
    - 链接 `ai_sdk` 库
  - 编写 `sdk/test/CMakeLists.txt`：
    - `enable_testing()`
    - `find_package(GTest REQUIRED)`
    - 为每个测试文件创建测试可执行目标
  - 更新 `.gitignore`：添加 `build/`、`data/`、`*.db`
  - 创建 `data/` 目录（用于存放 SQLite 数据库文件）

  **Must NOT do**:
  - 不要使用 conan / vcpkg / FetchContent
  - 不要在 CMakeLists 中写死绝对路径
  - 不要省略错误处理（find_package 失败应有明确提示）

  **Recommended Agent Profile**:
  - **Category**: `quick`
    - Reason: CMake 配置文件编写，无运行时逻辑，纯声明式
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - None needed — standard CMake configuration

  **Parallelization**:
  - **Can Run In Parallel**: YES
  - **Parallel Group**: Wave 1 (with T1, T3, T4, T5)
  - **Blocks**: T3, T6, T12
  - **Blocked By**: None (can start immediately)

  **References**:
  - `CMakeLists.txt` (root, currently empty) — 在此文件上编写
  - `sdk/test/makefile` — 参考现有链接库列表：`-lLogger -ljsoncpp -lpthread -lssl -lcrypto -lsqlite3`
  - `sdk/comm/comm.hpp:1` — `#define CPPHTTPLIB_OPENSSL_SUPPORT` 意味着需要 OpenSSL 链接
  - `sdk/comm/comm.hpp:3-9` — 所有 include 依赖清单

  **Acceptance Criteria**:
  - [ ] `cmake -B build` 配置成功
  - [ ] `cmake --build build` 编译成功（至少 ai_sdk 库目标可编译）
  - [ ] `find_package(GTest REQUIRED)` 能找到 gtest

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: CMake 配置成功
    Tool: Bash
    Preconditions: 工作目录为项目根目录
    Steps:
      1. mkdir -p build && cd build
      2. cmake .. 2>&1
      3. 检查退出码为 0
      4. 确认输出包含 "Configuring done" 和 "Generating done"
    Expected Result: cmake 配置完成，无 fatal error
    Failure Indicators: "Could NOT find" 任何必需库
    Evidence: .sisyphus/evidence/task-2-cmake-configure.txt

  Scenario: 编译 SDK 库成功
    Tool: Bash
    Preconditions: cmake 配置已完成
    Steps:
      1. cmake --build build --target ai_sdk 2>&1
      2. 检查退出码为 0
    Expected Result: libai_sdk.a 生成
    Failure Indicators: 编译错误或链接错误
    Evidence: .sisyphus/evidence/task-2-build-sdk.txt
  ```

  **Evidence to Capture**:
  - [ ] `task-2-cmake-configure.txt` — cmake 配置输出
  - [ ] `task-2-build-sdk.txt` — sdk 编译输出

  **Commit**: YES (单独提交)
  - Message: `build: add CMake build system for sdk and server`
  - Files: `CMakeLists.txt`, `sdk/CMakeLists.txt`, `server/CMakeLists.txt`, `sdk/test/CMakeLists.txt`, `.gitignore`

---

- [x] 3. 搭建 Google Test 测试框架

  **What to do**:
  - 在 `sdk/test/CMakeLists.txt` 中配置 gtest（T2 中已创建文件，此处完善测试配置）
  - 编写 `sdk/test/test_main.cpp`：gtest 入口（`RUN_ALL_TESTS()`）
  - 编写 `sdk/test/test_example.cpp`：示例测试用例，验证 gtest 框架可用
    - 测试 1+1=2（sanity check）
    - 测试 Message 构造（验证 T1 的修复）
  - 确保 `ctest` 可以运行所有测试

  **Must NOT do**:
  - 不要用 Catch2 或 doctest（已确定用 Google Test）
  - 不要在测试中访问网络或外部 API

  **Recommended Agent Profile**:
  - **Category**: `quick`
    - Reason: 标准 gtest 样板代码 + 简单 sanity test
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - None needed

  **Parallelization**:
  - **Can Run In Parallel**: YES
  - **Parallel Group**: Wave 1 (with T1, T2, T4, T5)
  - **Blocks**: T7, T9, T11, T14, T15
  - **Blocked By**: T2

  **References**:
  - Google Test 官方：`find_package(GTest REQUIRED)` + `target_link_libraries(... GTest::gtest_main)`
  - `sdk/comm/comm.hpp:37-47` — Message struct 定义，用于示例测试

  **Acceptance Criteria**:
  - [ ] `cmake --build build --target test_example` 编译通过
  - [ ] `cd build && ctest -R test_example` 测试通过（2/2 tests passed）

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: GTest 示例测试通过
    Tool: Bash
    Preconditions: T1, T2 已完成
    Steps:
      1. cmake --build build 2>&1
      2. cd build && ctest -R test_example --output-on-failure 2>&1
      3. 检查退出码为 0
    Expected Result: "2 tests from 2 test suites ran. 2 passed."
    Failure Indicators: 编译错误或测试失败
    Evidence: .sisyphus/evidence/task-3-gtest-pass.txt
  ```

  **Evidence to Capture**:
  - [ ] `task-3-gtest-pass.txt` — ctest 输出

  **Commit**: YES (与 T2 合并或紧随其后)
  - Message: `test: add Google Test framework and example tests`
  - Files: `sdk/test/CMakeLists.txt`, `sdk/test/test_main.cpp`, `sdk/test/test_example.cpp`

---

- [x] 4. 修复 OllamaProvider 并实现流式输出

  **What to do**:
  - 修复 `_model.provider = DEEPSEEK` → 使用新增的 `OLLAMA` 枚举值（依赖 T1）
  - 修复 API 请求体：`out["message"]` → `out["messages"]`（复数）
  - **实现 `SendMessageStream`**：
    - 参考 DeepSeekProvider 的 `content_receiver` 模式
    - Ollama 的 `/api/chat` 端点支持 `"stream": true` 参数
    - Ollama 的 SSE 格式与 DeepSeek 相同（`data: ` 前缀 + JSON + `[DONE]`）
    - 响应中每条消息的 content 在 `message.content` 字段
    - 每次收到 chunk 时调用 `_cb(content_chunk, false)`
    - 收到 `[DONE]` 时调用 `_cb("", true)`
  - 添加 `SendMessage` 中的错误处理完善（当前缺少 `return ""` 在某些错误路径）

  **Must NOT do**:
  - 不要修改 DeepSeekProvider
  - 不要更改 `LLMProvider` 接口签名
  - 不要在 OllamaProvider 中添加 API key 逻辑（Ollama 是本地服务，无需 key）

  **Recommended Agent Profile**:
  - **Category**: `quick`
    - Reason: 单文件修改，有 DeepSeekProvider 的流式实现可作为参考模板，逻辑清晰
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - None needed — straightforward SSE streaming implementation

  **Parallelization**:
  - **Can Run In Parallel**: YES
  - **Parallel Group**: Wave 1 (with T1, T2, T3, T5)
  - **Blocks**: T10 (LLMManager 需要完整的 provider 接口)
  - **Blocked By**: T1

  **References**:
  - `sdk/providers/OllamaProvider.hpp:13` — Bug location: `_model.provider = DEEPSEEK`
  - `sdk/providers/OllamaProvider.hpp:33` — Bug location: `out["message"] = array` → should be `out["messages"]`
  - `sdk/providers/OllamaProvider.hpp:64-67` — Stub location: `SendMessageStream` currently returns `""`
  - `sdk/providers/DeepSeekProvider.hpp:62-163` — Reference implementation: SSE streaming with `content_receiver` + `response_handler` pattern

  **Acceptance Criteria**:
  - [ ] `cmake --build build` 编译通过
  - [ ] OllamaProvider 的 `_model.provider` 为 `OLLAMA`（不是 `DEEPSEEK`）
  - [ ] `SendMessageStream` 不再返回空字符串（至少包含流式骨架逻辑）

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: OllamaProvider 编译后 provider enum 正确
    Tool: Bash
    Preconditions: T1, T2 已完成
    Steps:
      1. grep "_model.provider = DEEPSEEK" sdk/providers/OllamaProvider.hpp
      2. 确认返回空（该行不应再存在）
      3. grep "OLLAMA" sdk/providers/OllamaProvider.hpp
      4. 确认能找到正确的 enum 赋值
    Expected Result: OllamaProvider 不再使用 DEEPSEEK enum，使用 OLLAMA
    Failure Indicators: grep 找到 "= DEEPSEEK" 或找不到 "OLLAMA"
    Evidence: .sisyphus/evidence/task-4-enum-fix.txt

  Scenario: OllamaProvider API 请求格式修正
    Tool: Bash
    Preconditions: T1, T2 已完成
    Steps:
      1. grep '"message"\]' sdk/providers/OllamaProvider.hpp
      2. 确认使用复数 "messages" 而非单数 "message"
    Expected Result: 请求体使用 `out["messages"]` 而非 `out["message"]`
    Failure Indicators: 仍然是单数形式
    Evidence: .sisyphus/evidence/task-4-api-fix.txt

  Scenario: SendMessageStream 非空壳
    Tool: Bash
    Preconditions: T1, T2 已完成
    Steps:
      1. grep -A 5 "SendMessageStream" sdk/providers/OllamaProvider.hpp
      2. 确认函数体不再只有 `return "";`
    Expected Result: SendMessageStream 包含流式处理逻辑
    Failure Indicators: 函数体仍然是 `return "";`
    Evidence: .sisyphus/evidence/task-4-stream-impl.txt
  ```

  **Evidence to Capture**:
  - [ ] `task-4-enum-fix.txt` — grep 验证 enum 修复
  - [ ] `task-4-api-fix.txt` — grep 验证 API 格式修复
  - [ ] `task-4-stream-impl.txt` — 流式实现代码检查

  **Commit**: YES (单独提交)
  - Message: `fix(sdk): fix OllamaProvider enum, API format, implement streaming`
  - Files: `sdk/providers/OllamaProvider.hpp`

---

- [x] 5. DataManager 头文件 + 数据库建表

  **What to do**:
  - 创建 `sdk/manager/` 目录
  - 编写 `sdk/manager/DataManager.hpp`：
    - 类声明
    - `bool Initialize(const std::string& db_path)` — 打开/创建数据库 + 建表
    - `sqlite3* GetDB()` — 返回数据库句柄
    - 析构函数关闭数据库
  - 三张表的 SQL 建表语句：
    ```sql
    CREATE TABLE IF NOT EXISTS users (
      id TEXT PRIMARY KEY,
      username TEXT NOT NULL UNIQUE,
      password_hash TEXT NOT NULL,
      created_at INTEGER NOT NULL
    );
    CREATE TABLE IF NOT EXISTS sessions (
      id TEXT PRIMARY KEY,
      user_id TEXT NOT NULL DEFAULT 'default_user',
      model_name TEXT NOT NULL,
      provider TEXT NOT NULL,
      created_at INTEGER NOT NULL,
      updated_at INTEGER NOT NULL,
      FOREIGN KEY (user_id) REFERENCES users(id)
    );
    CREATE TABLE IF NOT EXISTS messages (
      id TEXT PRIMARY KEY,
      session_id TEXT NOT NULL,
      role TEXT NOT NULL,
      content TEXT NOT NULL,
      timestamp INTEGER NOT NULL,
      FOREIGN KEY (session_id) REFERENCES sessions(id) ON DELETE CASCADE
    );
    ```
  - 确保首次运行时自动建表（`IF NOT EXISTS`）
  - 创建默认用户 `INSERT OR IGNORE INTO users(id, username, password_hash, created_at) VALUES('default_user', 'default', '', 0)`

  **Must NOT do**:
  - 不要在此任务实现 CRUD 方法（那是 T6）
  - 不要添加认证逻辑
  - 不要使用 WAL 模式以外的 pragma（暂不需要优化）

  **Recommended Agent Profile**:
  - **Category**: `quick`
    - Reason: 单文件头文件声明 + 简单 SQL 建表，无复杂业务逻辑
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - None needed

  **Parallelization**:
  - **Can Run In Parallel**: YES
  - **Parallel Group**: Wave 1 (with T1, T2, T3, T4)
  - **Blocks**: T6, T8
  - **Blocked By**: T1

  **References**:
  - `sdk/test/test.cpp:10-14` — SQLite3 打开数据库 + exec 建表的参考模式
  - `sdk/test/makefile` — 链接 `-lsqlite3` 的参考
  - `sdk/comm/comm.hpp:31-36,48-54` — LLMModel 和 Session 结构体定义，决定 messages 表的 role/content 字段

  **Acceptance Criteria**:
  - [ ] `cmake --build build` 编译通过（DataManager.hpp 可被包含且无编译错误）
  - [ ] 构造函数可接受 db_path 参数
  - [ ] `Initialize()` 返回 true 表示建表成功

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: 头文件编译 + 基本结构验证
    Tool: Bash
    Preconditions: T2 已完成
    Steps:
      1. 创建临时 include 测试文件：`#include "manager/DataManager.hpp"`
      2. g++ -std=c++17 -I sdk -lsqlite3 -fsyntax-only 临时文件 2>&1
      3. 检查退出码为 0
    Expected Result: 编译通过，无错误
    Failure Indicators: 编译错误（找不到 sqlite3.h 或语法错误）
    Evidence: .sisyphus/evidence/task-5-compile.txt

  Scenario: 建表 SQL 语法验证
    Tool: Bash
    Preconditions: T2 已完成
    Steps:
      1. 用 grep 从 DataManager.hpp 提取 CREATE TABLE 语句
      2. sqlite3 :memory: "CREATE TABLE IF NOT EXISTS users (...);" 验证每条建表语句
      3. 检查退出码为 0
    Expected Result: 所有 CREATE TABLE 语句在 SQLite 中语法正确
    Failure Indicators: SQL 语法错误
    Evidence: .sisyphus/evidence/task-5-schema.txt
  ```

  **Evidence to Capture**:
  - [ ] `task-5-compile.txt` — 编译验证输出
  - [ ] `task-5-schema.txt` — SQL 语法验证输出

  **Commit**: YES (单独提交)
  - Message: `feat(sdk): add DataManager header with SQLite schema`
  - Files: `sdk/manager/DataManager.hpp`

---

### Wave 2: Core Modules（核心业务模块）

- [x] 6. DataManager 完整实现

  **What to do**:
  - 编写 `sdk/manager/DataManager.cpp`：
    - `Initialize()` 完整实现：`sqlite3_open` + 三表建表 + 默认用户插入
    - `CreateSession(const Session& session)` — INSERT INTO sessions
    - `GetSession(const std::string& session_id)` — SELECT + 关联查询 messages
    - `ListSessions()` — SELECT 所有 session（按 updated_at 倒序）
    - `DeleteSession(const std::string& session_id)` — DELETE（级联删除 messages）
    - `AddMessage(const std::string& session_id, const Message& msg)` — INSERT INTO messages
    - `GetMessages(const std::string& session_id)` — SELECT 所有 message
    - `UpdateSessionTimestamp(const std::string& session_id)` — 更新 updated_at
  - 每个 SQL 操作使用 prepared statement（`sqlite3_prepare_v2` + bind + step + finalize）
  - 错误时通过 Logger 输出错误信息并返回 false / 空结果
  - 确保 SQLite 使用 WAL 模式（`PRAGMA journal_mode=WAL`）以提高并发读性能

  **Must NOT do**:
  - 不要在此任务实现用户认证
  - 不要在 DataManager 中处理 Session struct 的业务逻辑（那是 SessionManager 的事）
  - 不要使用裸 `sqlite3_exec` 拼接 SQL（防止注入风险）

  **Recommended Agent Profile**:
  - **Category**: `unspecified-high`
    - Reason: 较多 SQLite 操作需仔细实现，涉及 prepared statement、错误处理、资源管理
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - None needed

  **Parallelization**:
  - **Can Run In Parallel**: YES
  - **Parallel Group**: Wave 2 (with T7 when T6 done, T8 can use T6 immediately)
  - **Blocks**: T7, T8
  - **Blocked By**: T1, T5

  **References**:
  - `sdk/manager/DataManager.hpp` — T5 中创建的头文件，实现其声明的方法
  - `sdk/test/test.cpp:10-50` — SQLite prepared statement 参考模式（create/insert/select）
  - `sdk/comm/comm.hpp:37-54` — Message 和 Session 结构体定义，决定 columns 映射

  **Acceptance Criteria**:

  **If TDD (tests enabled):**
  - [ ] 测试文件: `sdk/test/test_data_manager.cpp` — T7 会创建
  - [ ] `cmake --build build && cd build && ctest -R test_data_manager` → 所有测试通过

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: 创建和查询 Session
    Tool: Bash (编译测试程序)
    Preconditions: T2, T3, T7 已完成（或手动编写临时验证程序）
    Steps:
      1. 临时编写测试程序：DataManager dm; dm.Initialize(":memory:");
      2. 创建 Session id="test-1"
      3. 调用 ListSessions() 确认返回 1 条记录
      4. 调用 GetSession("test-1") 确认返回正确的 session
    Expected Result: CRUD 操作正常，数据持久化
    Failure Indicators: sqlite3 错误、返回空结果、数据不一致
    Evidence: .sisyphus/evidence/task-6-crud.txt

  Scenario: 消息关联查询
    Tool: Bash
    Preconditions: Session 已创建
    Steps:
      1. AddMessage("test-1", Message("user", "Hello"))
      2. AddMessage("test-1", Message("assistant", "Hi there"))
      3. GetMessages("test-1") 确认返回 2 条消息
      4. GetSession("test-1") 确认包含 2 条 messages
    Expected Result: 消息正确关联到 session
    Failure Indicators: 消息数量不符、message 内容错误
    Evidence: .sisyphus/evidence/task-6-messages.txt
  ```

  **Evidence to Capture**:
  - [ ] `task-6-crud.txt` — Session CRUD 测试输出
  - [ ] `task-6-messages.txt` — 消息关联测试输出

  **Commit**: YES (单独提交)
  - Message: `feat(sdk): implement DataManager with SQLite CRUD operations`
  - Files: `sdk/manager/DataManager.cpp`

---

- [x] 7. DataManager 单元测试

  **What to do**:
  - 编写 `sdk/test/test_data_manager.cpp`：
    - 使用 `:memory:` 数据库（每次测试独立，无需清理）
    - 测试 `Initialize()` 建表成功
    - 测试 `CreateSession()` + `GetSession()` 往返
    - 测试 `ListSessions()` 排序
    - 测试 `DeleteSession()` 级联删除 messages
    - 测试 `AddMessage()` + `GetMessages()` 往返
    - 测试边界：空 session、重复 session id、不存在的 session id
  - 更新 `sdk/test/CMakeLists.txt` 添加 `test_data_manager` 目标

  **Must NOT do**:
  - 不要在测试中依赖文件系统数据库（用 `:memory:` 完全隔离）

  **Recommended Agent Profile**:
  - **Category**: `quick`
    - Reason: 标准 gtest 单元测试，每个测试用例模式固定
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - None needed

  **Parallelization**:
  - **Can Run In Parallel**: YES
  - **Parallel Group**: Wave 2 (with T8, T10, can start once T6 is done)
  - **Blocks**: None (无下游依赖此测试)
  - **Blocked By**: T3, T6

  **References**:
  - `sdk/test/test_example.cpp` — T3 中创建的 gtest 示例，参考测试结构
  - `sdk/manager/DataManager.hpp` — 被测试 API

  **Acceptance Criteria**:
  - [ ] `cmake --build build --target test_data_manager` 编译通过
  - [ ] `cd build && ctest -R test_data_manager --output-on-failure` → 所有测试通过（≥8 tests）

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: 全部 DataManager 测试通过
    Tool: Bash
    Preconditions: T3, T6 已完成
    Steps:
      1. cmake --build build --target test_data_manager 2>&1
      2. cd build && ctest -R test_data_manager --output-on-failure 2>&1
      3. 检查退出码为 0
      4. 确认 "X tests from Y test suites ran. X passed."
    Expected Result: 所有测试通过，0 失败
    Failure Indicators: 任何 FAILED 测试
    Evidence: .sisyphus/evidence/task-7-all-pass.txt
  ```

  **Evidence to Capture**:
  - [ ] `task-7-all-pass.txt` — ctest 完整输出

  **Commit**: YES (与 T6 合并或紧随其后)
  - Message: `test(sdk): add DataManager unit tests`
  - Files: `sdk/test/test_data_manager.cpp`, `sdk/test/CMakeLists.txt`

---

- [x] 8. SessionManager 实现

  **What to do**:
  - 编写 `sdk/manager/SessionManager.hpp` 和 `SessionManager.cpp`：
    - 构造函数接受 `DataManager*`（依赖注入，便于测试）
    - `std::string CreateSession(const std::string& model_name, LLMProviders provider, const std::string& endpoint)` — 生成 UUID id，创建 Session，写入 DB
    - `Session GetSession(const std::string& session_id)` — 从 DataManager 获取
    - `std::vector<Session> ListSessions()` — 获取所有 session
    - `bool DeleteSession(const std::string& session_id)` — 删除 session
    - `Message AddMessage(const std::string& session_id, const std::string& role, const std::string& content)` — 创建 Message，写入 DB，更新 session timestamp
    - `std::vector<Message> GetMessages(const std::string& session_id)` — 获取所有 message
  - UUID 生成：使用 `std::random_device` + `std::mt19937` + hex 字符串（简单 UUID v4 风格）
  - `Session.id` 在 `CreateSession` 中设置

  **Must NOT do**:
  - 不要在 SessionManager 中直接操作 SQLite（必须通过 DataManager）
  - 不要在此实现 LLM 调用逻辑（那是 LLMManager 的事）

  **Recommended Agent Profile**:
  - **Category**: `unspecified-high`
    - Reason: 中等复杂度业务逻辑，涉及 UUID 生成、DataManager 协调、错误处理
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - None needed

  **Parallelization**:
  - **Can Run In Parallel**: YES
  - **Parallel Group**: Wave 2 (with T9 after T8, T10 in parallel)
  - **Blocks**: T9, T12
  - **Blocked By**: T1, T5, T6

  **References**:
  - `sdk/manager/DataManager.hpp` — 依赖的 DataManager 接口
  - `sdk/comm/comm.hpp:48-54` — Session struct 定义
  - `sdk/comm/comm.hpp:37-47` — Message struct 定义
  - `sdk/comm/comm.hpp:25-30` — LLMProviders enum

  **Acceptance Criteria**:

  **If TDD (tests enabled):**
  - [ ] 测试文件: `sdk/test/test_session_manager.cpp` — T9 会创建
  - [ ] `cd build && ctest -R test_session_manager` → 所有测试通过

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: 创建 Session 并验证 ID 生成
    Tool: Bash (通过 T9 测试验证)
    Preconditions: T3, T8, T9 已完成
    Steps:
      1. 创建 DataManager(:memory:)
      2. 创建 SessionManager
      3. CreateSession("deepseek-chat", DEEPSEEK, "https://api.deepseek.com")
      4. 验证返回的 Session.id 非空且长度 > 10
      5. 创建第二个 session，验证 ID 不重复
    Expected Result: 两个 session 有不同的非空 UUID
    Failure Indicators: 空 ID、重复 ID、崩溃
    Evidence: .sisyphus/evidence/task-8-create-session.txt

  Scenario: 添加消息并验证时间戳更新
    Tool: Bash (通过 T9 测试验证)
    Preconditions: Session 已创建
    Steps:
      1. AddMessage(session_id, "user", "Hello")
      2. GetSession(session_id) 确认 updated_at 已更新
      3. AddMessage(session_id, "assistant", "Hi")
      4. GetMessages(session_id) 确认返回 2 条消息
    Expected Result: 消息持久化，session updated_at 更新
    Failure Indicators: 消息丢失、时间戳未更新
    Evidence: .sisyphus/evidence/task-8-add-message.txt
  ```

  **Evidence to Capture**:
  - [ ] `task-8-create-session.txt` — ctest 输出
  - [ ] `task-8-add-message.txt` — ctest 输出

  **Commit**: YES (单独提交)
  - Message: `feat(sdk): implement SessionManager with UUID generation`
  - Files: `sdk/manager/SessionManager.hpp`, `sdk/manager/SessionManager.cpp`

---

- [x] 9. SessionManager 单元测试

  **What to do**:
  - 编写 `sdk/test/test_session_manager.cpp`：
    - 使用 `:memory:` DataManager 实例
    - 测试 `CreateSession()` 返回有效 ID
    - 测试 `CreateSession()` 两次生成不同 ID
    - 测试 `GetSession()` 正确返回完整 Session（含 messages）
    - 测试 `ListSessions()` 按 updated_at 排序
    - 测试 `DeleteSession()` 后 GetSession 返回空
    - 测试 `AddMessage()` 后 `GetMessages()` 返回正确数量和内容
    - 测试 `GetSession()` 不存在的 ID 时的行为
  - 更新 `sdk/test/CMakeLists.txt` 添加 `test_session_manager` 目标

  **Must NOT do**:
  - 不要在测试中使用真实数据库文件

  **Recommended Agent Profile**:
  - **Category**: `quick`
    - Reason: 标准 gtest 单元测试模式
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - None needed

  **Parallelization**:
  - **Can Run In Parallel**: YES
  - **Parallel Group**: Wave 2 (can start once T8 is done)
  - **Blocks**: None
  - **Blocked By**: T3, T8

  **References**:
  - `sdk/test/test_data_manager.cpp` — T7 的测试模式参考
  - `sdk/manager/SessionManager.hpp` — 被测试 API

  **Acceptance Criteria**:
  - [ ] `ctest -R test_session_manager --output-on-failure` → 所有测试通过（≥7 tests）

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: 全部 SessionManager 测试通过
    Tool: Bash
    Preconditions: T3, T8 已完成
    Steps:
      1. cmake --build build --target test_session_manager 2>&1
      2. cd build && ctest -R test_session_manager --output-on-failure 2>&1
      3. 检查退出码为 0
    Expected Result: 所有测试通过
    Failure Indicators: 任何 FAILED 测试
    Evidence: .sisyphus/evidence/task-9-all-pass.txt
  ```

  **Evidence to Capture**:
  - [ ] `task-9-all-pass.txt` — ctest 完整输出

  **Commit**: YES (与 T8 合并或单独)
  - Message: `test(sdk): add SessionManager unit tests`
  - Files: `sdk/test/test_session_manager.cpp`, `sdk/test/CMakeLists.txt`

---

- [x] 10. LLMManager 实现

  **What to do**:
  - 编写 `sdk/manager/LLMManager.hpp` 和 `LLMManager.cpp`：
    - 工厂方法：根据 `LLMProviders` 枚举创建对应 Provider 实例
    - `std::unique_ptr<LLMProvider> CreateProvider(LLMProviders provider)` — 工厂函数
    - `std::string SendMessage(const Session& session, const std::string& user_message)` — 同步发送：
      - 从 Session 获取 model/config
      - 创建 Provider 实例并 Init
      - 构建 messages 列表（system prompt + history + user_message）
      - 调用 `SendMessage` 返回结果
    - `void SendMessageStream(const Session& session, const std::string& user_message, StreamCallBack callback)` — 流式发送：
      - 同上，但调用 `SendMessageStream` + 传入回调
      - 回调逐 chunk 透传给上层
  - 每个请求创建新的 Provider 实例（避免状态泄漏和并发问题）
  - system prompt 可配置：`void SetSystemPrompt(const std::string& prompt)`

  **Must NOT do**:
  - 不要在 LLMManager 中缓存 Provider 实例（每请求新建）
  - 不要在此处理 HTTP 逻辑
  - 不要直接访问 SQLite

  **Recommended Agent Profile**:
  - **Category**: `unspecified-high`
    - Reason: 涉及工厂模式、Provider 生命周期管理、流式回调透传，中等复杂度
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - None needed

  **Parallelization**:
  - **Can Run In Parallel**: YES
  - **Parallel Group**: Wave 2 (can run in parallel with T8)
  - **Blocks**: T11, T12
  - **Blocked By**: T1, T4

  **References**:
  - `sdk/comm/comm.hpp:55-80` — LLMProvider 抽象类接口
  - `sdk/providers/DeepSeekProvider.hpp` — Provider 实现参考
  - `sdk/providers/OllamaProvider.hpp` — 修复后的 Provider 实现参考
  - `sdk/comm/comm.hpp:25-30` — LLMProviders enum

  **Acceptance Criteria**:

  **If TDD (tests enabled):**
  - [ ] 测试文件: `sdk/test/test_llm_manager.cpp` — T11 会创建
  - [ ] `cd build && ctest -R test_llm_manager` → 所有测试通过

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: Provider 工厂创建正确的实例
    Tool: Bash (通过 T11 测试验证)
    Preconditions: T3, T11 已完成
    Steps:
      1. LLMManager manager;
      2. auto provider = manager.CreateProvider(DEEPSEEK);
      3. 验证 provider 非空
      4. 验证 dynamic_cast<DeepSeekProvider*> 成功
    Expected Result: 工厂返回正确类型的 Provider 实例
    Failure Indicators: 返回空指针、类型不匹配
    Evidence: .sisyphus/evidence/task-10-factory.txt

  Scenario: SendMessage 构建正确消息列表
    Tool: Bash (通过 mock/fake provider 测试)
    Preconditions: T11 已完成
    Steps:
      1. 创建 Session 含 2 条历史消息
      2. 使用 fake provider 验证 SendMessage 传入的 messages 列表
      3. 确认包含 system prompt + 2 历史 + 1 新用户消息
    Expected Result: 消息列表正确构建
    Failure Indicators: 消息数量不对、顺序错误
    Evidence: .sisyphus/evidence/task-10-message-list.txt
  ```

  **Evidence to Capture**:
  - [ ] `task-10-factory.txt` — 测试输出
  - [ ] `task-10-message-list.txt` — 测试输出

  **Commit**: YES (单独提交)
  - Message: `feat(sdk): implement LLMManager with provider factory`
  - Files: `sdk/manager/LLMManager.hpp`, `sdk/manager/LLMManager.cpp`

---

- [x] 11. LLMManager 单元测试

  **What to do**:
  - 编写 `sdk/test/test_llm_manager.cpp`：
    - 创建一个 mock/fake `LLMProvider` 子类用于测试（不发起真实 HTTP 请求）
    - 测试 `CreateProvider(DEEPSEEK)` 返回非空 unique_ptr
    - 测试 `CreateProvider(OLLAMA)` 返回非空 unique_ptr
    - 测试 `SendMessage()` 将消息正确传递给 fake provider
    - 测试 `SetSystemPrompt()` 后 system prompt 出现在消息列表中
    - 测试空 session（无历史消息）的情况
  - 更新 `sdk/test/CMakeLists.txt` 添加 `test_llm_manager` 目标

  **Must NOT do**:
  - 不要在测试中发起真实 HTTP 请求（使用 fake/mock provider）
  - 不要硬编码 API key

  **Recommended Agent Profile**:
  - **Category**: `quick`
    - Reason: 使用 fake provider 进行单元测试，模式固定
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - None needed

  **Parallelization**:
  - **Can Run In Parallel**: YES
  - **Parallel Group**: Wave 2 (can start once T10 is done)
  - **Blocks**: None
  - **Blocked By**: T3, T10

  **References**:
  - `sdk/test/test_session_manager.cpp` — T9 的测试模式参考
  - `sdk/manager/LLMManager.hpp` — 被测试 API
  - `sdk/comm/comm.hpp:55-80` — LLMProvider 接口，用于创建 fake 实现

  **Acceptance Criteria**:
  - [ ] `ctest -R test_llm_manager --output-on-failure` → 所有测试通过（≥5 tests）

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: 全部 LLMManager 测试通过
    Tool: Bash
    Preconditions: T3, T10 已完成
    Steps:
      1. cmake --build build --target test_llm_manager 2>&1
      2. cd build && ctest -R test_llm_manager --output-on-failure 2>&1
      3. 检查退出码为 0
    Expected Result: 所有测试通过
    Failure Indicators: 任何 FAILED 测试
    Evidence: .sisyphus/evidence/task-11-all-pass.txt
  ```

  **Evidence to Capture**:
  - [ ] `task-11-all-pass.txt` — ctest 完整输出

  **Commit**: YES (与 T10 合并或单独)
  - Message: `test(sdk): add LLMManager unit tests with fake provider`
  - Files: `sdk/test/test_llm_manager.cpp`, `sdk/test/CMakeLists.txt`

---

### Wave 3: Server + Frontend（服务端 + 前端）

- [x] 12. ChatServer HTTP 服务实现

  **What to do**:
  - 编写 `server/ChatServer.hpp` 和 `server/ChatServer.cpp`：
    - 依赖注入：接受 `SessionManager*` 和 `LLMManager*`
    - `bool Start(int port)` — 启动 cpp-httplib 服务器
    - 配置静态文件服务：`svr.set_mount_point("/", "./server/static")`
  - HTTP 路由：
    - `GET /api/sessions` → `ListSessions()` → JSON 数组返回
    - `POST /api/sessions` → body: `{"model_name":"...", "provider":"DEEPSEEK|OLLAMA", "endpoint":"..."}` → `CreateSession()` → JSON 返回新 session
    - `GET /api/sessions/:id` → `GetSession(id)` → JSON 返回 session + messages
    - `DELETE /api/sessions/:id` → `DeleteSession(id)` → JSON `{"ok":true}`
    - `POST /api/sessions/:id/messages` → body: `{"content":"..."}` → `AddMessage()` + `LLMManager::SendMessage()` → JSON 返回 AI 回复
    - `POST /api/sessions/:id/messages/stream` → body: `{"content":"..."}` → SSE 流式响应（`text/event-stream`）
  - JSON 序列化：使用 jsoncpp 将 Session/Message 结构体序列化为 JSON
  - SSE 流式端点：
    - 设置 `Content-Type: text/event-stream`
    - 每个 chunk: `data: {"content":"..."}\n\n`
    - 结束时: `data: [DONE]\n\n`
  - 错误处理：返回 JSON `{"error":"...", "code":N}` 和对应 HTTP 状态码
  - 编写 `server/main.cpp`：入口函数，创建 DataManager/SessionManager/LLMManager，启动服务器

  **Must NOT do**:
  - 不要在 ChatServer 中直接操作 SQLite
  - 不要在 ChatServer 中直接实例化 Provider
  - 不要硬编码端口号（从环境变量 `AI_SERVER_PORT` 读取，默认 8080）

  **Recommended Agent Profile**:
  - **Category**: `unspecified-high`
    - Reason: 涉及 HTTP 路由设计、JSON 序列化、SSE 流式端点、多模块协调
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - None needed

  **Parallelization**:
  - **Can Run In Parallel**: YES (与 T11 开始时可并行)
  - **Parallel Group**: Wave 3 (with T13 after T12 base, T14/T15 after T12)
  - **Blocks**: T13, T14, T15
  - **Blocked By**: T2, T8, T10

  **References**:
  - `sdk/comm/comm.hpp:3` — `#include <httplib.h>` — cpp-httplib header 位置
  - `sdk/comm/comm.hpp:7` — `#include <jsoncpp/json/json.h>` — jsoncpp 用于序列化
  - `sdk/comm/comm.hpp:48-54` — Session struct 字段（需要序列化为 JSON）
  - `sdk/comm/comm.hpp:37-47` — Message struct 字段
  - `sdk/manager/SessionManager.hpp` — SessionManager 接口
  - `sdk/manager/LLMManager.hpp` — LLMManager 接口

  **Acceptance Criteria**:
  - [ ] `cmake --build build` 编译通过，生成 `build/server/ai_chat_server` 可执行文件
  - [ ] 启动后 `curl http://localhost:8080/` 返回前端 HTML 页面
  - [ ] `curl -X POST http://localhost:8080/api/sessions -H 'Content-Type: application/json' -d '{...}'` 返回 200 + JSON

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: 启动服务器并访问前端页面
    Tool: Bash (启动服务器 + curl)
    Preconditions: T2 已完成，server binary 存在
    Steps:
      1. ./build/server/ai_chat_server &
      2. sleep 2
      3. curl -s -o /dev/null -w "%{http_code}" http://localhost:8080/
      4. 检查返回 200
      5. kill %1
    Expected Result: HTTP 200，前端页面可访问
    Failure Indicators: 连接拒绝、404、500
    Evidence: .sisyphus/evidence/task-12-frontend-serve.txt

  Scenario: 创建和查询 Session API
    Tool: Bash (curl)
    Preconditions: 服务器运行中
    Steps:
      1. curl -s -X POST http://localhost:8080/api/sessions \
         -H "Content-Type: application/json" \
         -d '{"model_name":"deepseek-chat","provider":"DEEPSEEK","endpoint":"https://api.deepseek.com"}'
      2. 检查返回 200 且 body 含 "id" 字段
      3. curl -s http://localhost:8080/api/sessions
      4. 检查返回 JSON 数组，包含刚才创建的 session
    Expected Result: Session 创建成功，列表可见
    Failure Indicators: 非 200 状态码、JSON 格式错误
    Evidence: .sisyphus/evidence/task-12-session-api.txt

  Scenario: 删除 Session API
    Tool: Bash (curl)
    Preconditions: Session 已创建
    Steps:
      1. curl -s -X DELETE http://localhost:8080/api/sessions/{id}
      2. 检查返回 200 且 body 含 "ok":true
      3. curl -s http://localhost:8080/api/sessions/{id}
      4. 检查返回 404 或空结果
    Expected Result: Session 删除成功
    Failure Indicators: 删除后仍可查询、非 200 状态码
    Evidence: .sisyphus/evidence/task-12-delete-api.txt
  ```

  **Evidence to Capture**:
  - [ ] `task-12-frontend-serve.txt` — curl 前端页面
  - [ ] `task-12-session-api.txt` — Session CRUD API 测试
  - [ ] `task-12-delete-api.txt` — Session 删除 API 测试

  **Commit**: YES (单独提交)
  - Message: `feat(server): implement ChatServer with REST API and SSE streaming`
  - Files: `server/ChatServer.hpp`, `server/ChatServer.cpp`, `server/main.cpp`, `server/CMakeLists.txt`

---

- [x] 13. 内嵌前端聊天页面

  **What to do**:
  - 创建 `server/static/` 目录
  - 编写 `server/static/index.html`：
    - 基础 HTML 结构：header（标题）、sidebar（会话列表）、main（聊天区域）、input（消息输入框）
    - 链接 `style.css` 和 `app.js`
  - 编写 `server/static/style.css`：
    - 暗色主题（AI 聊天风格）
    - 响应式布局（flexbox）
    - 会话列表侧边栏（左侧 250px）
    - 聊天区域占满剩余空间
    - 消息气泡样式（user 右对齐蓝色，assistant 左对齐灰色）
    - 流式输出时消息气泡实时更新
  - 编写 `server/static/app.js`：
    - 页面加载时 `GET /api/sessions` 加载会话列表
    - 点击会话列表项：`GET /api/sessions/:id` 加载消息历史
    - 新建会话按钮：`POST /api/sessions` 创建新会话
    - 发送消息：`POST /api/sessions/:id/messages`（非流式）or `POST /api/sessions/:id/messages/stream`（流式 SSE）
    - 流式输出使用 `EventSource` API 实时显示
    - 删除会话：`DELETE /api/sessions/:id`
  - 确保纯静态文件（无框架依赖，无构建工具）

  **Must NOT do**:
  - 不要引入 React/Vue 等前端框架
  - 不要引入 npm/webpack/vite 等构建工具
  - 不要在 HTML 中硬编码 API 路径（统一写在 app.js 顶部常量）

  **Recommended Agent Profile**:
  - **Category**: `visual-engineering`
    - Reason: 前端 UI 设计，需要暗色 AI 聊天风格、响应式布局、实时流式显示
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - `/frontend-ui-ux` — 可能对聊天 UI 设计有帮助（可选加载）

  **Parallelization**:
  - **Can Run In Parallel**: YES (可以在 T12 完成基础服务器后开始)
  - **Parallel Group**: Wave 3 (with T14, T15 after T12)
  - **Blocks**: None
  - **Blocked By**: T12

  **References**:
  - T12 中定义的 API 路由和 JSON 格式
  - `sdk/comm/comm.hpp:48-54` — Session 结构体（前端需展示的字段）
  - `sdk/comm/comm.hpp:37-47` — Message 结构体（role/content 字段）

  **Acceptance Criteria**:
  - [ ] 浏览器访问 `http://localhost:8080/` 显示聊天界面
  - [ ] 可新建会话
  - [ ] 可发送消息并看到回复（非流式）
  - [ ] 流式消息实时显示
  - [ ] 刷新页面后会话列表保留

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: 前端页面加载并渲染
    Tool: Playwright
    Preconditions: T12 完成，服务器运行在 localhost:8080
    Steps:
      1. page.goto('http://localhost:8080/')
      2. 等待页面加载完成
      3. 断言：页面标题存在（非空）
      4. 断言：存在会话列表区域（sidebar）
      5. 断言：存在聊天区域（main）
      6. 断言：存在消息输入框（textarea 或 input）
      7. 截图保存
    Expected Result: 聊天界面完整渲染
    Failure Indicators: 空白页面、缺少关键 UI 元素、控制台错误
    Evidence: .sisyphus/evidence/task-13-page-load.png

  Scenario: 创建会话并发送消息
    Tool: Playwright
    Preconditions: 页面已加载
    Steps:
      1. 点击 "新建会话" 按钮
      2. 等待会话出现在列表中
      3. 在输入框中输入 "你好"
      4. 点击发送按钮（或按 Enter）
      5. 等待用户消息气泡出现
      6. 等待 AI 回复气泡出现（timeout: 30s）
      7. 截图保存
    Expected Result: 用户消息和 AI 回复都在聊天区域显示
    Failure Indicators: 消息未发送、无回复、超时
    Evidence: .sisyphus/evidence/task-13-send-message.png

  Scenario: 流式消息实时显示
    Tool: Playwright
    Preconditions: 会话已创建
    Steps:
      1. 在输入框中输入 "讲一个短故事"
      2. 点击发送按钮
      3. 观察 AI 回复气泡内容在 5 秒内逐步增长（非一次性出现）
      4. 等待流式结束（[DONE] 信号）
      5. 断言：最终回复内容非空且长度 > 20 字符
    Expected Result: 回复内容逐步流式显示
    Failure Indicators: 一次性显示完整回复（非流式）、内容为空、超时
    Evidence: .sisyphus/evidence/task-13-stream.png
  ```

  **Evidence to Capture**:
  - [ ] `task-13-page-load.png` — 页面加载截图
  - [ ] `task-13-send-message.png` — 发送消息截图
  - [ ] `task-13-stream.png` — 流式显示截图

  **Commit**: YES (单独提交)
  - Message: `feat(server): add embedded chat frontend (HTML/CSS/JS)`
  - Files: `server/static/index.html`, `server/static/style.css`, `server/static/app.js`

---

- [x] 14. ChatServer 集成测试

  **What to do**:
  - 编写 `sdk/test/test_chat_server.cpp`：
    - 启动 ChatServer 在随机端口
    - 使用 httplib::Client 测试所有 API 端点：
      - `GET /api/sessions` → 空列表
      - `POST /api/sessions` → 创建成功
      - `GET /api/sessions/:id` → 返回正确 session
      - `DELETE /api/sessions/:id` → 删除成功
      - `POST /api/sessions/:id/messages` → 返回 200（不验证 AI 回复内容）
    - 测试边界：无效 JSON、不存在的 session id、缺少必填字段
  - 更新 `sdk/test/CMakeLists.txt` 添加 `test_chat_server` 目标

  **Must NOT do**:
  - 不要在集成测试中依赖真实 AI API（测试 HTTP 路由逻辑，不测试 Provider）

  **Recommended Agent Profile**:
  - **Category**: `unspecified-high`
    - Reason: 需要启动/停止服务器，测试多端点，涉及 HTTP 客户端和 JSON 解析
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - None needed

  **Parallelization**:
  - **Can Run In Parallel**: YES
  - **Parallel Group**: Wave 3 (with T13, T15)
  - **Blocks**: None
  - **Blocked By**: T3, T12

  **References**:
  - `server/ChatServer.hpp` — 被测试的服务器接口
  - `sdk/test/test_session_manager.cpp` — T9 的 gtest 模式参考
  - `sdk/providers/DeepSeekProvider.hpp:40-51` — httplib::Client 使用模式参考

  **Acceptance Criteria**:
  - [ ] `ctest -R test_chat_server --output-on-failure` → 所有测试通过（≥6 tests）

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: 全部集成测试通过
    Tool: Bash
    Preconditions: T3, T12 已完成
    Steps:
      1. cmake --build build --target test_chat_server 2>&1
      2. cd build && ctest -R test_chat_server --output-on-failure 2>&1
      3. 检查退出码为 0
    Expected Result: 所有集成测试通过
    Failure Indicators: 任何 FAILED 测试
    Evidence: .sisyphus/evidence/task-14-all-pass.txt
  ```

  **Evidence to Capture**:
  - [ ] `task-14-all-pass.txt` — ctest 完整输出

  **Commit**: YES (单独提交)
  - Message: `test(server): add ChatServer integration tests`
  - Files: `sdk/test/test_chat_server.cpp`, `sdk/test/CMakeLists.txt`

---

- [x] 15. 流式输出端到端测试

  **What to do**:
  - 编写或扩展测试验证流式 SSE 端到端工作：
    - 使用 httplib::Client 连接到 ChatServer 的流式端点
    - 使用 `content_receiver` 接收 SSE 事件
    - 验证接收到多个 `data:` 事件
    - 验证最终收到 `data: [DONE]`
    - 验证所有 chunk 拼接后内容非空
  - 如果无法在测试中启动真实 AI（需要 API key），则使用 Ollama（本地）或 mock 验证

  **Must NOT do**:
  - 不要依赖外部 API key 使测试通过

  **Recommended Agent Profile**:
  - **Category**: `unspecified-high`
    - Reason: SSE 客户端测试较复杂，需处理 content_receiver 回调
  - **Skills**: []
  - **Skills Evaluated but Omitted**:
    - None needed

  **Parallelization**:
  - **Can Run In Parallel**: YES
  - **Parallel Group**: Wave 3 (with T13, T14)
  - **Blocks**: None
  - **Blocked By**: T3, T12

  **References**:
  - `sdk/providers/DeepSeekProvider.hpp:100-163` — content_receiver SSE 解析模式
  - `server/ChatServer.hpp` — SSE 端点实现

  **Acceptance Criteria**:
  - [ ] 流式测试可至少验证 SSE 协议格式正确（`data: ...` + `[DONE]`）

  **QA Scenarios (MANDATORY):**

  ```
  Scenario: SSE 流式协议验证
    Tool: Bash (curl 测试 SSE)
    Preconditions: T12 完成，服务器运行中，存在一个 session
    Steps:
      1. curl -s -N -X POST http://localhost:8080/api/sessions/{id}/messages/stream \
         -H "Content-Type: application/json" \
         -d '{"content":"hello"}' 2>&1 | head -20
      2. 验证输出包含 "data: "
      3. 验证最终包含 "data: [DONE]"
    Expected Result: SSE 流式输出包含 data 事件和 [DONE] 标记
    Failure Indicators: 无 "data:" 前缀、无 [DONE]、连接立即关闭
    Evidence: .sisyphus/evidence/task-15-sse-output.txt
  ```

  **Evidence to Capture**:
  - [ ] `task-15-sse-output.txt` — SSE 原始输出

  **Commit**: YES (单独或与 T14 合并)
  - Message: `test(server): add SSE streaming end-to-end test`
  - Files: `sdk/test/` (相关测试文件)

---

## Final Verification Wave (MANDATORY — after ALL implementation tasks)

> 4 review agents run in PARALLEL. ALL must APPROVE. Present consolidated results to user and get explicit "okay" before completing.
> Do NOT auto-proceed after verification. Wait for user's explicit approval before marking work complete.

- [x] F1. **Plan Compliance Audit** — `oracle`
  Read the plan end-to-end. For each "Must Have": verify implementation exists (read file, curl endpoint, run command). For each "Must NOT Have": search codebase for forbidden patterns — reject with file:line if found. Check evidence files exist in `.sisyphus/evidence/`. Compare deliverables against plan.
  Output: `Must Have [N/N] | Must NOT Have [N/N] | Tasks [N/N] | VERDICT: APPROVE/REJECT`

- [x] F2. **Code Quality Review** — `unspecified-high`
  Run `cmake --build build` + `ctest --output-on-failure`. Review all changed files for: raw pointers without ownership, missing `const`, `sqlite3_exec` with string concatenation (SQL injection), hardcoded credentials, commented-out code, unused includes. Check AI slop: excessive comments, over-abstraction, generic names (data/result/item/temp).
  Output: `Build [PASS/FAIL] | Tests [N pass/N fail] | Files [N clean/N issues] | VERDICT`

- [x] F3. **Real Manual QA** — `unspecified-high` (+ `playwright` skill)
  Start from clean state (delete `data/` directory). Build and start server. Execute EVERY QA scenario from EVERY task — follow exact steps, capture evidence. Test cross-task integration: create session → send messages → stream → refresh → verify persistence. Test edge cases: empty input, very long message, special characters.
  Output: `Scenarios [N/N pass] | Integration [N/N] | Edge Cases [N tested] | VERDICT`

- [x] F4. **Scope Fidelity Check** — `deep`
  For each task: read "What to do", read actual diff (git log/diff). Verify 1:1 — everything in spec was built (no missing), nothing beyond spec was built (no creep). Check "Must NOT do" compliance. Detect cross-task contamination. Flag unaccounted changes.
  Output: `Tasks [N/N compliant] | Contamination [CLEAN/N issues] | Unaccounted [CLEAN/N files] | VERDICT`

---

## Commit Strategy

| Commit | Message | Files |
|--------|---------|-------|
| 1 | `fix(sdk): add OLLAMA enum, Session::id, fix Message constructor` | `sdk/comm/comm.hpp` |
| 2 | `build: add CMake build system for sdk and server` | `CMakeLists.txt`, `sdk/CMakeLists.txt`, `server/CMakeLists.txt`, `sdk/test/CMakeLists.txt`, `.gitignore` |
| 3 | `test: add Google Test framework and example tests` | `sdk/test/CMakeLists.txt`, `sdk/test/test_main.cpp`, `sdk/test/test_example.cpp` |
| 4 | `fix(sdk): fix OllamaProvider enum, API format, implement streaming` | `sdk/providers/OllamaProvider.hpp` |
| 5 | `feat(sdk): add DataManager header with SQLite schema` | `sdk/manager/DataManager.hpp` |
| 6 | `feat(sdk): implement DataManager with SQLite CRUD operations` | `sdk/manager/DataManager.cpp` |
| 7 | `test(sdk): add DataManager unit tests` | `sdk/test/test_data_manager.cpp`, `sdk/test/CMakeLists.txt` |
| 8 | `feat(sdk): implement SessionManager with UUID generation` | `sdk/manager/SessionManager.hpp`, `sdk/manager/SessionManager.cpp` |
| 9 | `test(sdk): add SessionManager unit tests` | `sdk/test/test_session_manager.cpp`, `sdk/test/CMakeLists.txt` |
| 10 | `feat(sdk): implement LLMManager with provider factory` | `sdk/manager/LLMManager.hpp`, `sdk/manager/LLMManager.cpp` |
| 11 | `test(sdk): add LLMManager unit tests with fake provider` | `sdk/test/test_llm_manager.cpp`, `sdk/test/CMakeLists.txt` |
| 12 | `feat(server): implement ChatServer with REST API and SSE streaming` | `server/ChatServer.hpp`, `server/ChatServer.cpp`, `server/main.cpp`, `server/CMakeLists.txt` |
| 13 | `feat(server): add embedded chat frontend (HTML/CSS/JS)` | `server/static/index.html`, `server/static/style.css`, `server/static/app.js` |
| 14 | `test(server): add ChatServer integration tests` | `sdk/test/test_chat_server.cpp`, `sdk/test/CMakeLists.txt` |
| 15 | `test(server): add SSE streaming end-to-end test` | `sdk/test/` (相关测试文件) |

---

## Success Criteria

### Verification Commands
```bash
# 1. 编译全项目
cmake -B build && cmake --build build
# Expected: 零错误，零警告（核心代码）

# 2. 运行全部单元测试
cd build && ctest --output-on-failure
# Expected: 所有测试通过（≥30 test cases）

# 3. 启动服务器
./build/server/ai_chat_server &
# Expected: "Server started on port 8080"

# 4. 验证前端可访问
curl -s -o /dev/null -w "%{http_code}" http://localhost:8080/
# Expected: 200

# 5. 验证 Session API
curl -s -X POST http://localhost:8080/api/sessions \
  -H "Content-Type: application/json" \
  -d '{"model_name":"test","provider":"DEEPSEEK","endpoint":"http://localhost:11434"}'
# Expected: {"id":"...","model_name":"test",...}

# 6. 验证数据库持久化
sqlite3 data/ai_access.db ".tables"
# Expected: messages  sessions  users
```

### Final Checklist
- [ ] `cmake --build build` 零错误
- [ ] `ctest` 所有测试通过
- [ ] `ai_chat_server` 可启动并监听 8080 端口
- [ ] 浏览器访问 `http://localhost:8080` 显示聊天界面
- [ ] 可通过前端创建会话、发送消息、接收回复
- [ ] 流式输出实时显示
- [ ] 刷新后数据持久化
- [ ] 所有 "Must Have" 交付
- [ ] 所有 "Must NOT Have" 验证通过
- [ ] DeepSeekProvider 现有行为未破坏
- [ ] OllamaProvider enum 修复 + 流式实现完成
