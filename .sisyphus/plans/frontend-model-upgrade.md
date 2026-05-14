# 前端模型选择 + 暂停 + 流式切换 升级计划

## TL;DR

> **Quick Summary**: 添加可调用模型列表 API + 前端模型选择器、流式输出暂停按钮、流式/全量切换开关。
>
> **Deliverables**:
> - LLMManager: `ListModels()` + `DiscoverOllamaModels()` 方法
> - ChatServer: `GET /api/models` 端点
> - main.cpp: 启动时自动发现 Ollama 本地模型
> - 前端: 模型选择器 + 暂停按钮 + 流式/全量切换

## Scope (边界)

### IN
- 后端模型列表 API (`GET /api/models`)
- Ollama 本地模型启动时自动发现 (`/api/tags`)
- 前端模型选择下拉框（新建会话时）
- 流式输出暂停/恢复按钮（后端持续发送，前端暂停显示）
- 流式/全量返回切换开关

### OUT
- 不修改已有 API 的请求/响应格式
- 不修改 Session 表结构
- 不修改 Provider 实现

---

## TODOs

### Wave 1: 后端（可并行）

- [ ] 1. LLMManager 添加 `ListModels()` 和 `DiscoverOllamaModels()`

  **What to do**:
  - 在 `sdk/manager/LLMManager.hpp` 中添加两个方法：
    - `std::vector<std::string> ListModels() const` — 遍历 `_models` map 返回所有模型名
    - `bool DiscoverOllamaModels(const std::string& endpoint)` — 调用 Ollama `/api/tags`，为每个模型创建 `OllamaProvider` 并以 `"Ollama-{name}"` 格式注册到 `_models`
  - LLMManager.hpp 需要添加 `#include <jsoncpp/json/reader.h>` 和 `#include <jsoncpp/json/value.h>`

  **QA Scenarios**:
  - 编译通过：`cmake --build build` 零错误
  - 单元测试验证：创建 LLMManager，调用 `DiscoverOllamaModels`，`ListModels` 返回非空列表

- [ ] 2. ChatServer 添加 `GET /api/models` 路由

  **What to do**:
  - 在 `sdk/server/ChatServer.hpp` 的 `SetupRoutes` 中添加：
    ```cpp
    svr.Get("/api/models", [this](const httplib::Request&, httplib::Response& res) {
        auto models = _lm->ListModels();
        Json::Value arr(Json::arrayValue);
        for (const auto& name : models) arr.append(name);
        Json::StreamWriterBuilder builder;
        builder["indentation"] = "";
        res.set_content(Json::writeString(builder, arr), "application/json");
    });
    ```

  **QA Scenarios**:
  - 启动服务器后用 `curl http://localhost:8080/api/models` 验证返回 JSON 数组

- [ ] 3. main.cpp 启动时自动发现 Ollama 模型

  **What to do**:
  - 在 `sdk/server/main.cpp` 中，创建 DeepSeek 模型后添加：
    ```cpp
    lm->DiscoverOllamaModels("http://localhost:11434");
    ```

  **QA Scenarios**:
  - 启动服务器，`curl /api/models` 应包含 `"deepseek-v4-pro"` 和 `"Ollama-xxx"` 格式的模型名

### Wave 2: 前端（依赖 Wave 1）

- [ ] 4. 重写 `index.html` — 添加模型选择器和控制按钮

  **What to do**:
  - 在 sidebar-header 区域添加模型选择下拉框 `<select id="model-select">`
  - 在 input-area 区域添加：
    - 流式/全量切换 `<label><input type="checkbox" id="stream-toggle" checked> Stream</label>`
    - 暂停按钮 `<button id="btn-pause" style="display:none">Pause</button>`
  - 新建会话时发送选中的模型名

  **QA Scenarios**:
  - 页面加载后模型下拉框显示可用模型列表
  - 切换流式/全量开关正常工作

- [ ] 5. 重写 `app.js` — 模型选择 + 暂停 + 流式切换逻辑

  **What to do**:
  - **模型选择**：
    - 页面加载时调用 `GET /api/models` 填充 `<select>`
    - `createSession()` 发送选中的 `model_name`
  - **流式/全量切换**：
    - 读取 `#stream-toggle` 状态
    - 流式时调用 `/messages/stream`（SSE），全量时调用 `/messages`（同步）
  - **暂停逻辑**：
    - 添加全局变量 `let isPaused = false` 和当前流式的 `bubble` 引用
    - 暂停时：`isPaused = true`，按钮文字改为 "Resume"，后端继续接收但前端不更新 `bubble.textContent`
    - 恢复时：`isPaused = false`，将累积的缓冲内容一次性显示
    - 流式回调中：检查 `if (isPaused) { buffer += content; return; }` 来暂停显示
    - 流式结束后清空缓冲区

  **QA Scenarios**:
  - 选择 "Ollama-xxx" 模型创建会话，成功
  - 流式输出时点击 Pause，消息停止更新；点击 Resume，继续显示
  - 切换为全量模式，发送消息后等待完整回复一次性显示

- [ ] 6. 更新 `style.css` — 新控件的样式

  **What to do**:
  - 模型选择下拉框样式：暗色主题适配
  - 流式切换开关样式
  - 暂停/恢复按钮样式（红色/绿色区分）
  - 所有新控件与现有暗色主题一致

  **QA Scenarios**:
  - 所有新控件在页面上正确渲染，与暗色主题协调

---

## Verification

```bash
# 编译
cmake --build build

# 启动服务器
./output/ai_chat_server

# 验证模型列表 API
curl http://localhost:8080/api/models
# Expected: ["deepseek-v4-pro","Ollama-llama3.2",...]
```

## Commit Strategy

| 序号 | Message | Files |
|------|---------|-------|
| 1 | `feat(sdk): add ListModels and DiscoverOllamaModels to LLMManager` | `sdk/manager/LLMManager.hpp` |
| 2 | `feat(server): add GET /api/models route and Ollama auto-discovery` | `sdk/server/ChatServer.hpp`, `sdk/server/main.cpp` |
| 3 | `feat(frontend): add model selector, pause button, stream toggle` | `server/static/*` |
