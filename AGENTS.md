# AGENTS.md — AI-Model-Access

C++17 HTTP server acting as a unified LLM gateway. Exposes REST API + web SPA frontend for multi-provider chat (DeepSeek, Ollama).

## Build & Run

```bash
# Configure + build (from project root)
cmake -B build && cmake --build build

# Run all tests
cd build && ctest --output-on-failure

# Run a single test binary
./build/sdk/test/test_data_manager

# Run the server (binary is at build/server/ai_chat_server)
./build/server/ai_chat_server
```

### Environment variables

| Variable | Default | Purpose |
|---|---|---|
| `AI_SERVER_PORT` | `8080` | HTTP listen port |
| `AI_DB_PATH` | `./data/ai_access.db` | SQLite database path |
| `OLLAMA_ENDPOINT` | `http://localhost:11434` | Ollama service URL |
| `DEEPSEEK_API_KEY` | *(empty)* | DeepSeek API key |

### Required system packages

`libssl-dev`, `libsqlite3-dev`, `libjsoncpp-dev`, `libgtest-dev`, `libzstd-dev`, `libbrotli-dev`, `libcpp-httplib-dev`, `zlib1g-dev`

**Logger** is a custom library: `/usr/local/lib/libLogger.so` with headers at `/usr/local/include/Logger/logstrategy.h`. Not available via package manager — must be pre-installed.

## Test targets (GTest + CTest)

| Target | File | What it tests |
|---|---|---|
| `test_example` | test_example.cpp | Sanity, Message constructor |
| `test_data_manager` | test_data_manager.cpp | SQLite CRUD (in-memory) |
| `test_session_manager` | test_session_manager.cpp | Session lifecycle |
| `test_llm_manager` | test_llm_manager.cpp | Provider factory + FakeLLMProvider |
| `test_chat_server` | test_chat_server.cpp | HTTP integration (spins up port 19876) |

`test_main.cpp` is a standalone runner not auto-discovered. `test.cpp` is a manual DeepSeek smoke test not in CMake.

## Architecture

```
sdk/comm/comm.hpp          — Core types: Config, LLMProviders enum, Message, Session, LLMProvider abstract class
sdk/providers/             — LLMProvider implementations (DeepSeek, Ollama)
sdk/manager/DataManager    — SQLite persistence (WAL mode, 3 tables: users/sessions/messages)
sdk/manager/SessionManager — Session business logic, delegates to DataManager
sdk/manager/LLMManager     — Provider registry (unordered_map<string, unique_ptr<LLMProvider>>), factory + dispatch
sdk/server/ChatServer      — cpp-httplib HTTP server, 7 REST routes, SSE streaming
sdk/server/main.cpp        — Entrypoint: init DataManager → SessionManager → LLMManager → ChatServer
sdk/server/static/         — Frontend SPA (index.html, app.js, style.css)
```

All source is **header-only** (recently refactored). `sdk/ai_sdk.cpp` is an aggregator that includes all headers and compiles into `libai_sdk.a`.

### Request flow

```
HTTP → ChatServer route
     → SessionManager::GetSession / AddMessage (persist user msg)
     → LLMManager::SendMessage(model_name, session, content, &reply)
       → LLMProvider::SendMessage (external API call: DeepSeek or Ollama)
     → SessionManager::AddMessage (persist assistant reply)
     → JSON response or SSE stream
```

### REST API

| Method | Path | Purpose |
|---|---|---|
| GET | `/api/sessions` | List all sessions |
| POST | `/api/sessions` | Create session `{model_name, provider, endpoint}` |
| GET | `/api/sessions/{id}` | Get session with messages |
| DELETE | `/api/sessions/{id}` | Delete session |
| GET | `/api/models` | List registered models |
| POST | `/api/sessions/{id}/messages` | Send message, get sync reply |
| POST | `/api/sessions/{id}/messages/stream` | Send message, SSE stream reply |

## Code style (from manual.md)

- **Google C++ Style Guide** with project-specific additions
- Indent: 4 spaces. Line width: 120 chars
- Classes/methods: `PascalCase`. Variables: `snake_case`. Members: `_prefix`. Constants/enums: `kPascalCase`. Macros: `UPPER_SNAKE`
- Header guards: `#pragma once`
- Include order: related header → C system → C++ stdlib → other libs → project headers (blank lines between groups)
- **Avoid circular `.hpp` includes** across modules
- Smart pointers only — no raw-pointer ownership, no `new`/`delete`
- Class member layout: `private:` methods → `public:` methods → `private/protected:` data
- Comments: Doxygen style (`///` or `/** */`) on all public API. **Must be in Chinese**
- Namespace: `ns_ai_access`

## Known gotchas

- **`CHATGPT` and `GEMINI` enum values exist** in `LLMProviders` but have no provider implementations. `LLMManager::CreateProvider()` returns `false` for them.
- **Logger is a custom/non-standard dep** — not on any package manager, must be at `/usr/local/lib/libLogger.so`.
- **`LLMManager` is non-copyable** — `unique_ptr<LLMProvider>` members make copy/move deleted. Use reference or pointer when passing.
- **`LLMManager::DiscoverOllamaModels(endpoint)`** queries Ollama `/api/tags` and auto-registers discovered models. Called from `main.cpp` at startup.
- **`StreamCallBack` is `public`** in `LLMProvider` (`std::function<void(const string&, bool)>`). `LLMManager::SendMessageStream` accepts an optional callback 5th parameter.
- **CMake `find_package(httplib)` requires the cmake config** — if your distro packages it differently, you may need to adjust the find logic.
- **No CI/CD pipeline** — validation is manual (`cmake --build build && ctest`).
- **`build/generated/config.h`** defines `PROJECT_ROOT_DIR` but is not included by any source file currently.
- **SQLite database is auto-created** with `CREATE TABLE IF NOT EXISTS` and seeded with a `default_user`. WAL mode is enabled at init.
- **Frontend files are served raw** — no build/bundle step for `sdk/server/static/`.