# AI-Model-Access

统一大语言模型网关，通过 C++17 HTTP 服务器暴露 REST API 与 Web 前端，支持多提供商（DeepSeek、Ollama）的同步与流式对话。

---

## 一、技术栈

| 层次 | 技术 | 说明 |
|------|------|------|
| 语言 | C++17 | 项目核心开发语言 |
| 构建 | CMake ≥ 3.16 | 跨平台构建系统 |
| HTTP | cpp-httplib | 轻量级 HTTP/HTTPS 服务器与客户端 |
| 数据库 | SQLite3 (WAL) | 嵌入式关系数据库，WAL 模式保证并发读 |
| JSON | jsoncpp | JSON 序列化/反序列化 |
| 加密 | OpenSSL | HTTPS 与 SSE 流式通信支持 |
| 日志 | libLogger | 自定义日志库（系统预装） |
| 压缩 | zlib + zstd + brotli | httplib 依赖的传输压缩库 |
| 前端 | Vanilla JS + marked.js + highlight.js | 单页应用，Markdown 流式渲染与代码高亮 |

---

## 二、项目架构

```
AI-Model-Access/
├── config.in.h                 ← CMake 配置模板（DB_PATH 宏）
├── CMakeLists.txt              ← 顶层构建入口
├── data/                       ← SQLite 数据库存储目录
├── output/                     ← 编译输出（可执行文件）
└── sdk/
    ├── ai_sdk.cpp              ← 头文件聚合编译单元
    ├── CMakeLists.txt          ← SDK 库构建配置
    ├── comm/
    │   ├── comm.hpp            ← 核心类型定义（Config, Message, Session, LLMProvider）
    │   └── config.h            ← CMake 生成的编译时路径配置
    ├── providers/
    │   ├── DeepSeekProvider.hpp ← DeepSeek API 同步/流式实现
    │   └── OllamaProvider.hpp   ← Ollama API 同步/流式实现
    ├── manager/
    │   ├── DataManager.hpp     ← SQLite CRUD 持久化层
    │   ├── SessionManager.hpp   ← 会话业务逻辑层
    │   └── LLMManager.hpp      ← 提供商注册、消息分发、模型发现
    ├── server/
    │   ├── ChatServer.hpp      ← HTTP 服务器、REST 路由、SSE 流式推送
    │   ├── main.cpp            ← 程序入口（初始化 → 注册模型 → 启动服务）
    │   ├── CMakeLists.txt      ← 服务器构建配置
    │   └── static/             ← 前端单页应用
    │       ├── index.html
    │       ├── app.js
    │       └── style.css
    └── test/                   ← GTest 单元测试
```

**请求流转：**

```
HTTP Request → ChatServer Route Handler
             → SessionManager::AddMessage (持久化用户消息)
             → LLMManager::SendMessage / SendMessageStream
               → LLMProvider::SendMessage / SendMessageStream (外部 API 调用)
             → SessionManager::AddMessage (持久化 AI 回复)
             → JSON Response / SSE Stream
```

---

## 三、核心模块

### 3.1 通信基础层 (`comm/comm.hpp`)

定义全局共享类型：

| 类型 | 职责 |
|------|------|
| `Config` | 模型调用参数（temperature、max_tokens） |
| `LLMProviders` | 提供商枚举（DEEPSEEK / CHATGPT / GEMINI / OLLAMA） |
| `LLMModel` | 模型标识（名称 + 提供商 + 端点地址） |
| `Message` | 聊天消息（id / role / content / timestamp），构造时自动生成 32 位 UUID |
| `Session` | 会话上下文（id / model / messages / timestamps） |
| `LLMProvider` | 抽象基类，定义 `SendMessage` 与 `SendMessageStream` 纯虚接口 |

### 3.2 提供商层 (`providers/`)

采用**策略模式**，每个 LLM 提供商继承 `LLMProvider` 实现两个核心方法：

- **`SendMessage`** — 同步请求，等待完整响应后返回
- **`SendMessageStream`** — 流式请求，使用 `httplib::Request::content_receiver` 逐块接收 SSE 数据，通过 `_cb` 回调逐片段上报

| 提供商 | 同步端点 | 流式端点 | 协议格式 |
|--------|----------|----------|----------|
| DeepSeek | `POST /v1/chat/completions` | 同端点 + `"stream": true` | OpenAI 兼容 SSE |
| Ollama | `POST /api/chat` | 同端点 + `"stream": true` | Ollama 原生 JSON 流 |

> **注意**：`CHATGPT` 和 `GEMINI` 枚举值已定义但未实现，`CreateProvider` 对其返回 `false`。

### 3.3 数据持久层 (`DataManager`)

基于 SQLite3，WAL 模式运行，三表结构：

```sql
users (id, username, password_hash, created_at)          -- 预置 default_user
sessions (id, user_id, model_name, provider, created_at, updated_at)  -- 外键 → users
messages (id, session_id, role, content, timestamp)       -- 外键 → sessions，级联删除
```

特性：
- 初始化时自动检测数据库完整性，损坏时自动清理 WAL/SHM 残留文件并重建
- 确保数据库所在目录存在（`mkdir -p`）
- 所有错误日志携带 `sqlite3_errmsg()` 详情

### 3.4 业务逻辑层 (`SessionManager`)

封装 `DataManager`，对外提供高阶接口：

| 方法 | 功能 |
|------|------|
| `CreateSession` | 生成 UUID → 创建会话 → 返回 ID |
| `GetSession` | 获取会话及全部消息 |
| `AddMessage` | 插入消息 + 更新会话时间戳 |
| `DeleteLastAssistantMessage` | 删除最后一条 AI 回复（用于取消重试） |

### 3.5 模型管理层 (`LLMManager`)

| 方法 | 功能 |
|------|------|
| `CreateProvider` | 根据枚举创建 Provider 实例并注册 |
| `SendMessage` / `SendMessageStream` | 按模型名查找 Provider 并分派请求 |
| `DiscoverOllamaModels` | 查询 Ollama `/api/tags`，自动注册所有可用模型 |
| `ListModels` | 返回已注册模型映射（不可拷贝） |

### 3.6 HTTP 服务层 (`ChatServer`)

基于 cpp-httplib，提供 8 个 REST 端点 + SSE 流式 + 静态文件托管：

| 方法 | 路径 | 功能 |
|------|------|------|
| GET | `/api/sessions` | 列出所有会话 |
| POST | `/api/sessions` | 创建新会话 |
| GET | `/api/sessions/{id}` | 获取会话及消息 |
| DELETE | `/api/sessions/{id}` | 删除会话 |
| GET | `/api/models` | 列出已注册模型 |
| POST | `/api/sessions/{id}/messages` | 同步发送消息 |
| POST | `/api/sessions/{id}/messages/stream` | 流式发送消息（SSE） |
| DELETE | `/api/sessions/{id}/messages/last-assistant` | 删除最后一条 AI 消息 |

SSE 流式端点：每收到一个 token 片段，以 `data: {"content":"..."}` 格式写入 SSE 帧，前端实时 `marked.parse()` 渲染 Markdown；流结束时写入 `data: [DONE]` 并持久化完整回复到数据库。

---

## 四、部署

### 4.1 系统依赖

```bash
# Ubuntu / Debian
sudo apt install libssl-dev libsqlite3-dev libjsoncpp-dev \
  libgtest-dev libzstd-dev libbrotli-dev libcpp-httplib-dev zlib1g-dev
```

> `libLogger` 为自定义库，需预装至 `/usr/local/lib/libLogger.so`，头文件位于 `/usr/local/include/Logger/logstrategy.h`。

### 4.2 编译

```bash
cmake -B build && cmake --build build
```

可执行文件输出至 `output/ai_chat_server`。

### 4.3 环境变量

| 变量 | 默认值 | 用途 |
|------|--------|------|
| `AI_SERVER_PORT` | `8080` | HTTP 监听端口 |
| `AI_DB_PATH` | `./data/ai_access.db` | SQLite 数据库路径 |
| `OLLAMA_ENDPOINT` | `http://localhost:11434` | Ollama 服务地址 |
| `DEEPSEEK_API_KEY` | *(空)* | DeepSeek API 密钥 |

### 4.4 运行

```bash
# 最小启动（仅 Ollama）
./output/ai_chat_server

# 启用 DeepSeek
DEEPSEEK_API_KEY=sk-xxx ./output/ai_chat_server

# 自定义端口与数据库路径
AI_SERVER_PORT=9090 AI_DB_PATH=/var/lib/ai_access/db ./output/ai_chat_server
```

### 4.5 测试

```bash
cd build && ctest --output-on-failure
```

| 测试目标 | 文件 | 覆盖范围 |
|----------|------|----------|
| `test_example` | test_example.cpp | 基础连通、Message 构造 |
| `test_data_manager` | test_data_manager.cpp | SQLite CRUD（内存数据库） |
| `test_session_manager` | test_session_manager.cpp | 会话生命周期 |
| `test_llm_manager` | test_llm_manager.cpp | Provider 工厂 + FakeLLMProvider |
| `test_chat_server` | test_chat_server.cpp | HTTP 集成测试（端口 19876） |

---

## 五、项目亮点

1. **实时流式 Markdown 渲染** — SSE 流式输出通过 JSON 编码传输（`{"content":"..."}`），确保换行等特殊字符不破坏帧格式；前端每收到一个片段即调用 `marked.parse()` 实时渲染，流式过程中始终呈现完整 Markdown 排版样式，代码块通过 `marked-highlight` + `highlight.js` 实现语法高亮。

2. **Provider 策略模式** — 抽象基类 `LLMProvider` 定义统一接口，DeepSeek 与 Ollama 各自实现同步与流式调用。新增提供商只需继承并实现 `SendMessage` / `SendMessageStream`，在 `CreateProvider` 工厂方法中注册即可，零侵入扩展。

3. **数据库自愈** — `DataManager::Initialize` 在打开数据库前检测残留的 WAL/SHM 文件，当主数据库文件不存在或损坏时自动清理并重建，避免手动删除数据库后启动失败的常见问题。

4. **生成取消与重试** — 前端流式请求期间可随时点击「停止」按钮取消生成，后端通过 `DELETE /messages/last-assistant` 移除不完整的 AI 回复，并在 AI 消息气泡下方显示「重试」按钮一键重发。

5. **时间分组会话侧栏** — 左侧会话列表按更新时间自动分组（今天 / 昨天 / 近7天 / 近30天 / 按月），显示每条会话最新消息的截断标题而非模型名，会话 ID 对用户不可见。

6. **全 Header-Only SDK** — 所有 C++ 模块以 `.hpp` 头文件交付，`ai_sdk.cpp` 作为聚合编译单元生成静态库，外部项目只需包含头文件并链接 `libai_sdk.a` 即可集成。

7. **Ollama 模型自动发现** — 启动时调用 `DiscoverOllamaModels(endpoint)` 查询 Ollama `/api/tags` 端点，自动注册所有本地可用模型，无需手动配置。

---

## License

MIT