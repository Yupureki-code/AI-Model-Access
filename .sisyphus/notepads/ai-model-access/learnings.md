# AI Model Access - Learnings

## Conventions
- Namespace: `ns_ai_access`
- All SDK headers are currently .hpp files (header-only)
- Dependencies: cpp-httplib, jsoncpp, sqlite3, Logger (system lib), OpenSSL, pthread
- C++ Standard: C++17
- Build: CMake + system dependencies (no conan/vcpkg)

## Key Decisions
- Single-threaded MVP (cpp-httplib default)
- Per-request provider instantiation
- Session IDs: UUID strings (hex random)
- Server config: env vars (AI_SERVER_PORT, AI_DB_PATH)
- Frontend: static HTML/CSS/JS, served from server/static/
- Logger: external system library, link directly
- No auth (users table schema only)
- Only DeepSeek + Ollama providers (no ChatGPT/Gemini)

## Gotchas
- LLMProviders enum currently missing OLLAMA (OllamaProvider uses DEEPSEEK as workaround)
- Session struct has no `id` field
- Message constructor doesn't set `id` or `timestamp`
- Ollama API request uses "message" (singular) instead of "messages" (plural)
- OllamaProvider::SendMessageStream is empty stub returning ""
- CMakeLists.txt is completely empty
- No test framework exists

## T1 Fix (comm.hpp)
- Added `OLLAMA` to LLMProviders enum after `GEMINI` — preserves existing order
- Added `std::string id` field to Session struct (before `model`)
- Added `Message() = default;` default constructor
- Message constructor now auto-generates `id` as 32-char random hex string via `<random>` and `<sstream>` with `<iomanip>` for hex formatting
- Message constructor now sets `timestamp = std::time(nullptr)`
- Required new includes: `<random>`, `<iomanip>`, `<sstream>`

## T2 CMake Build System
- Root CMakeLists.txt: cmake 3.16+, C++17, subdirs `sdk` and `server`
- sdk/CMakeLists.txt: static lib `ai_sdk` with dummy `ai_sdk.cpp` (CMake needs at least one .cpp for linker language)
- Dependencies found via find_package: OpenSSL, Threads, httplib (config), jsoncpp (config), SQLite3 (module), zstd (config, needed by httplib)
- httplib cmake config requires `zstd::libzstd` but packaged zstd provides `zstd::libzstd_shared` — added alias: `add_library(zstd::libzstd ALIAS zstd::libzstd_shared)`
- Logger: external system lib at `/usr/local/lib/libLogger.so` — found via `find_library`, wrapped as INTERFACE IMPORTED target
- Systems with no cmake config (SQLite3): CMake ships FindSQLite3 module providing `SQLite::SQLite3`
- server/ CMakeLists.txt: executable linking `ai_sdk` PRIVATE
- sdk/test/CMakeLists.txt: skeleton with `enable_testing()` only (tests deferred to T3)
- .gitignore: `build/`, `data/`, `*.db`
- `data/` directory created for runtime state
- CMake generator must be `Unix Makefiles` (default) — existing build/ dir may have stale Ninja cache

## T1 Fix (comm.hpp) — Revert unauthorized changes
- LLMProvider virtual signatures corrected: `bool SendMessage(...,std::string*)` → `std::string SendMessage(const std::vector<Message>& messages)`, same for `SendMessageStream`
- `Init` simplified (without `isremote` param) kept as-is
- Added `SetStreamCallBack` method and `StreamCallBack _cb` member preserved
- `_api_key` removed from LLMProvider (was part of unauthorized restructure; committed version had it in base class)
- DeepSeekProvider.hpp reverted to committed version via `git checkout`
- `_api_key` missing from both base and derived — added as private member of `DeepSeekProvider`

## T3 Fix DeepSeekProvider Init signature
- Removed `bool isremote = true` from Init params to match base class `Init(const std::string&, const std::string&, const Config&)`
- Removed `if(isremote)` guard — `_api_key = getenv("DEEPSEEK_API_KEY")` called unconditionally
- Added `private: std::string _api_key;` to DeepSeekProvider (was missing after reversion)
- Verifies: `g++ -std=c++17 -I sdk -fsyntax-only sdk/providers/DeepSeekProvider.hpp` compiles clean, no `isremote` remaining

## T10 LLMManager (Provider Factory & Message Routing)
- Created `sdk/manager/LLMManager.hpp` and `sdk/manager/LLMManager.cpp`
- `StreamCallBack` typedef is `private` in `LLMProvider` — used raw `std::function<void(const std::string&,bool)>` in public API
- Factory `CreateProvider(LLMProviders)` returns fresh `unique_ptr<LLMProvider>` per call (no caching)
- `SendMessage(stream)` builds message list: optional system prompt → session.messages (history) → new user message
- Pre-existing bugs discovered and fixed:
  - `sdk/comm/comm.hpp` had NO include guards — added `#pragma once` at top (blocked including both providers in same TU)
  - `DeepSeekProvider.hpp` was abstract (missing `SendMessageStream` override) — added fallback that delegates to `SendMessage` and fires callback once with full result, then done signal
- Updated `sdk/CMakeLists.txt`: added `manager/LLMManager.hpp` and `manager/LLMManager.cpp` to ai_sdk sources

## T13 Frontend (server/static/)
- Three files: index.html (32 lines), style.css (454 lines), app.js (174 lines)
- Server serves via `svr.set_mount_point("/", "./server/static")` (cpp-httplib)
- CSS uses custom property design tokens (no hardcoded values): colors, typography scale, spacing (8px base), shadows, transitions, border-radii
- Accent color: #e94560 (warm coral) for buttons; user bubble: #4a90d9 (blue); assistant: #2d2d44 (dark surface)
- SSE streaming: server sends raw text chunks (not JSON-wrapped) per ChatServer.cpp line 292. app.js handles both: tries JSON.parse first (for json.content), falls back to raw text on parse failure
- Non-streaming endpoint returns JSON with `content` field
- Session item rendering uses `<br><small>` elements — CSS targets `.session-item small` selector
- Error messages auto-dismiss after 8s
- JS syntax verified: `node --check` passes

## F2 Code Quality Review (2026-05-14)

### Automated: PASS
- `cmake --build build` → 8/8 targets
- `ctest` → 29/29 pass
- lsp_diagnostics → clean across sdk/providers/, server/; unused-include warnings in comm.hpp + DataManager.cpp

### Critical Defects in DeepSeekProvider.hpp (REJECT)
1. **SendMessage line 26-27**: `!_is_init` logs error but no `return ""` — execution continues uninitialized
2. **SendMessage line 51-52**: HTTP failure logs error but no `return ""` — line 55 dereferences `response->body` on null → crash
3. **SendMessage line 21/47**: `getenv("DEEPSEEK_API_KEY")` not null-checked → `"Bearer " + nullptr` → crash

### Verified Clean
- DataManager.cpp: all sqlite3_finalize paths correct; prepare failure means stmt is NULL per SQLite spec
- ChatServer.cpp: all 6 HTTP handlers have error responses (400/404/500)
- comm.hpp: no experimental code, no commented-out blocks

### Minor
- 6 unused includes (2 comm.hpp, 4 DataManager.cpp)
- Providers use deprecated `Json::FastWriter` → prefer `Json::StreamWriterBuilder`
- Chinese error messages in providers
