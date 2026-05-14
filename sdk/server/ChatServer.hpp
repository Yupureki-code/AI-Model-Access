#ifndef CHAT_SERVER_HPP
#define CHAT_SERVER_HPP

#include <string>
#include <memory>
#include <httplib.h>

#include <jsoncpp/json/json.h>
#include <jsoncpp/json/reader.h>
#include <jsoncpp/json/writer.h>

#include <mutex>
#include <condition_variable>
#include <algorithm>

#include "../comm/comm.hpp"
#include "../manager/SessionManager.hpp"
#include "../manager/LLMManager.hpp"

/// @brief 将 LLM 提供商枚举转换为小写字符串
/// @param p 提供商枚举值
/// @return 字符串标识（"ollama"、"chatgpt"、"gemini"、"deepseek"）
static std::string ProviderToString(ns_ai_access::LLMProviders p)
{
    switch (p) {
        case ns_ai_access::OLLAMA:   return "ollama";
        case ns_ai_access::CHATGPT:  return "chatgpt";
        case ns_ai_access::GEMINI:   return "gemini";
        case ns_ai_access::DEEPSEEK:
        default:                     return "deepseek";
    }
}

namespace ns_ai_access
{
    /// HTTP 聊天服务器，提供 REST API 与前端静态文件托管
    class ChatServer {
    private:
        std::string _static_dir;

        /// @brief 将单个会话序列化为 JSON 字符串
        /// @param s 会话结构体
        /// @return 紧凑 JSON 字符串
        std::string SessionToJson(const ns_ai_access::Session& s)
        {
            Json::Value j;
            j["id"]         = s.id;
            j["model_name"] = s.model.model_name;
            j["provider"]   = ProviderToString(s.model.provider);
            j["created_at"] = static_cast<Json::Int64>(s.created_at);
            j["updated_at"] = static_cast<Json::Int64>(s.updated_at);

            Json::StreamWriterBuilder builder;
            builder["indentation"] = "";
            return Json::writeString(builder, j);
        }

        /// @brief 将单条消息序列化为 JSON 字符串
        /// @param m 消息结构体
        /// @return 紧凑 JSON 字符串
        std::string MessageToJson(const ns_ai_access::Message& m)
        {
            Json::Value j;
            j["id"]        = m.id;
            j["role"]      = m.role;
            j["content"]   = m.content;
            j["timestamp"] = static_cast<Json::Int64>(m.timestamp);

            Json::StreamWriterBuilder builder;
            builder["indentation"] = "";
            return Json::writeString(builder, j);
        }

        /// @brief 将会话列表序列化为 JSON 数组字符串
        /// @param sessions 会话列表
        /// @return 紧凑 JSON 数组字符串
        std::string SessionsToJson(const std::vector<ns_ai_access::Session>& sessions)
        {
            Json::Value arr(Json::arrayValue);
            for (const auto& s : sessions) {
                Json::Value j;
                j["id"]         = s.id;
                j["model_name"] = s.model.model_name;
                j["provider"]   = ProviderToString(s.model.provider);
                j["created_at"] = static_cast<Json::Int64>(s.created_at);
                j["updated_at"] = static_cast<Json::Int64>(s.updated_at);
                arr.append(j);
            }
            Json::StreamWriterBuilder builder;
            builder["indentation"] = "";
            return Json::writeString(builder, arr);
        }

        /// @brief 将消息列表序列化为 JSON 数组字符串
        /// @param msgs 消息列表
        /// @return 紧凑 JSON 数组字符串
        std::string MessagesToJson(const std::vector<ns_ai_access::Message>& msgs)
        {
            Json::Value arr(Json::arrayValue);
            for (const auto& m : msgs) {
                Json::Value j;
                j["id"]        = m.id;
                j["role"]      = m.role;
                j["content"]   = m.content;
                j["timestamp"] = static_cast<Json::Int64>(m.timestamp);
                arr.append(j);
            }
            Json::StreamWriterBuilder builder;
            builder["indentation"] = "";
            return Json::writeString(builder, arr);
        }

        /// @brief 构造错误 JSON 响应
        /// @param msg 错误描述
        /// @param code HTTP 状态码
        /// @return 紧凑 JSON 字符串
        std::string ErrorJson(const std::string& msg, int code)
        {
            Json::Value j;
            j["error"] = msg;
            j["code"]  = code;

            Json::StreamWriterBuilder builder;
            builder["indentation"] = "";
            return Json::writeString(builder, j);
        }

        /// @brief 将字符串解析为 LLM 提供商枚举（不区分大小写）
        /// @param str 提供商字符串标识
        /// @return 对应的枚举值，未匹配时默认返回 DEEPSEEK
        ns_ai_access::LLMProviders ParseProvider(const std::string& str)
        {
            std::string upper = str;
            std::transform(upper.begin(), upper.end(), upper.begin(), ::toupper);

            if (upper == "OLLAMA")  return ns_ai_access::OLLAMA;
            if (upper == "CHATGPT") return ns_ai_access::CHATGPT;
            if (upper == "GEMINI")  return ns_ai_access::GEMINI;
            return ns_ai_access::DEEPSEEK;
        }

        /// @brief 注册所有 REST API 路由与静态文件挂载
        /// @param svr httplib 服务器实例
        ///
        /// 路由表：
        /// | 方法   | 路径                                    | 功能                     |
        /// |--------|----------------------------------------|--------------------------|
        /// | GET    | /api/sessions                          | 列出所有会话              |
        /// | POST   | /api/sessions                          | 创建新会话                |
        /// | GET    | /api/sessions/{id}                     | 获取会话及消息             |
        /// | DELETE | /api/sessions/{id}                     | 删除会话                  |
        /// | GET    | /api/models                            | 列出已注册模型             |
        /// | POST   | /api/sessions/{id}/messages            | 同步发送消息              |
        /// | POST   | /api/sessions/{id}/messages/stream     | 流式发送消息（SSE）       |
        /// | DELETE | /api/sessions/{id}/messages/last-assistant | 删除最后一条 AI 消息   |
        void SetupRoutes(httplib::Server& svr)
        {
            svr.Get("/api/sessions", [this](const httplib::Request&, httplib::Response& res) {
                auto sessions = _sm->ListSessions();
                res.set_content(SessionsToJson(sessions), "application/json");
            });

            svr.Post("/api/sessions", [this](const httplib::Request& req, httplib::Response& res) {
                Json::Value body;
                Json::Reader reader;
                if (!reader.parse(req.body, body)) {
                    res.status = 400;
                    res.set_content(ErrorJson("Invalid JSON body", 400), "application/json");
                    return;
                }

                std::string model_name = body.get("model_name", "").asString();
                std::string provider_str = body.get("provider", "DEEPSEEK").asString();
                std::string endpoint = body.get("endpoint", "").asString();

                if (model_name.empty()) {
                    res.status = 400;
                    res.set_content(ErrorJson("model_name is required", 400), "application/json");
                    return;
                }

                auto provider = ParseProvider(provider_str);
                std::string session_id = _sm->CreateSession(model_name, provider, endpoint);

                auto session = _sm->GetSession(session_id);
                res.set_content(SessionToJson(session), "application/json");
            });

            svr.Get(R"(/api/sessions/([a-f0-9]+))", [this](const httplib::Request& req, httplib::Response& res) {
                std::string session_id = req.matches[1];
                auto session = _sm->GetSession(session_id);

                if (session.id.empty()) {
                    res.status = 404;
                    res.set_content(ErrorJson("Session not found", 404), "application/json");
                    return;
                }

                Json::Value j;
                j["id"]         = session.id;
                j["model_name"] = session.model.model_name;
                j["provider"]   = ProviderToString(session.model.provider);
                j["created_at"] = static_cast<Json::Int64>(session.created_at);
                j["updated_at"] = static_cast<Json::Int64>(session.updated_at);

                auto msgs = _sm->GetMessages(session_id);
                Json::Value msgs_arr(Json::arrayValue);
                for (const auto& m : msgs) {
                    Json::Value mj;
                    mj["id"]        = m.id;
                    mj["role"]      = m.role;
                    mj["content"]   = m.content;
                    mj["timestamp"] = static_cast<Json::Int64>(m.timestamp);
                    msgs_arr.append(mj);
                }
                j["messages"] = msgs_arr;

                Json::StreamWriterBuilder builder;
                builder["indentation"] = "";
                res.set_content(Json::writeString(builder, j), "application/json");
            });

            svr.Get("/api/models", [this](const httplib::Request&, httplib::Response& res) {
                const auto& models = _lm->ListModels();
                Json::Value arr(Json::arrayValue);
                for (const auto& m : models) {
                    Json::Value obj;
                    obj["name"]     = m.second->GetModel().model_name;
                    obj["provider"] = ProviderToString(m.second->GetModel().provider);
                    obj["endpoint"] = m.second->GetModel().endpoint;
                    arr.append(obj);
                }
                Json::StreamWriterBuilder builder;
                builder["indentation"] = "";
                res.set_content(Json::writeString(builder, arr), "application/json");
            });

            svr.Delete(R"(/api/sessions/([a-f0-9]+))", [this](const httplib::Request& req, httplib::Response& res) {
                std::string session_id = req.matches[1];

                if (!_sm->DeleteSession(session_id)) {
                    res.status = 404;
                    res.set_content(ErrorJson("Session not found", 404), "application/json");
                    return;
                }

                Json::Value j;
                j["ok"] = true;
                Json::StreamWriterBuilder builder;
                builder["indentation"] = "";
                res.set_content(Json::writeString(builder, j), "application/json");
            });

            svr.Delete(R"(/api/sessions/([a-f0-9]+)/messages/last-assistant)", [this](const httplib::Request& req, httplib::Response& res) {
                std::string session_id = req.matches[1];

                if (!_sm->DeleteLastAssistantMessage(session_id)) {
                    res.status = 404;
                    res.set_content(ErrorJson("No assistant message to delete", 404), "application/json");
                    return;
                }

                Json::Value j;
                j["ok"] = true;
                Json::StreamWriterBuilder builder;
                builder["indentation"] = "";
                res.set_content(Json::writeString(builder, j), "application/json");
            });

            svr.Post(R"(/api/sessions/([a-f0-9]+)/messages)", [this](const httplib::Request& req, httplib::Response& res) {
                std::string session_id = req.matches[1];

                Json::Value body;
                Json::Reader reader;
                if (!reader.parse(req.body, body)) {
                    res.status = 400;
                    res.set_content(ErrorJson("Invalid JSON body", 400), "application/json");
                    return;
                }

                std::string content = body.get("content", "").asString();
                if (content.empty()) {
                    res.status = 400;
                    res.set_content(ErrorJson("content is required", 400), "application/json");
                    return;
                }

                auto session = _sm->GetSession(session_id);
                if (session.id.empty()) {
                    res.status = 404;
                    res.set_content(ErrorJson("Session not found", 404), "application/json");
                    return;
                }

                _sm->AddMessage(session_id, "user", content);

                auto updated_session = _sm->GetSession(session_id);
                std::string reply;
                _lm->SendMessage(updated_session.model.model_name,updated_session, content,&reply);

                if (reply.empty()) {
                    res.status = 500;
                    res.set_content(ErrorJson("LLM returned empty response", 500), "application/json");
                    return;
                }

                auto reply_msg = _sm->AddMessage(session_id, "assistant", reply);
                res.set_content(MessageToJson(reply_msg), "application/json");
            });

            svr.Post(R"(/api/sessions/([a-f0-9]+)/messages/stream)", [this](const httplib::Request& req, httplib::Response& res) {
                std::string session_id = req.matches[1];

                Json::Value body;
                Json::Reader reader;
                if (!reader.parse(req.body, body)) {
                    res.status = 400;
                    res.set_content(ErrorJson("Invalid JSON body", 400), "application/json");
                    return;
                }

                std::string content = body.get("content", "").asString();
                if (content.empty()) {
                    res.status = 400;
                    res.set_content(ErrorJson("content is required", 400), "application/json");
                    return;
                }

                auto session = _sm->GetSession(session_id);
                if (session.id.empty()) {
                    res.status = 404;
                    res.set_content(ErrorJson("Session not found", 404), "application/json");
                    return;
                }

                _sm->AddMessage(session_id, "user", content);
                auto updated_session = _sm->GetSession(session_id);

                res.set_chunked_content_provider(
                    "text/event-stream",
                    [this, session_id, updated_session, content](size_t offset, httplib::DataSink& sink) -> bool {
                        (void)offset;

                        std::mutex mtx;
                        std::condition_variable cv;
                        bool stream_finished = false;
                        std::string accumulated;

                        /// SSE 流式回调：每次收到片段时将 JSON 编码的内容写入 SSE 帧
                        auto callback = [&](const std::string& chunk, bool is_done) {
                            std::lock_guard<std::mutex> lk(mtx);
                            if (!chunk.empty()) {
                                accumulated += chunk;
                                Json::Value chunkJson;
                                chunkJson["content"] = chunk;
                                Json::StreamWriterBuilder wb;
                                wb["indentation"] = "";
                                std::string jsonStr = Json::writeString(wb, chunkJson);
                                std::string frame = "data: " + jsonStr + "\n\n";
                                sink.write(frame.data(), frame.size());
                            }
                            if (is_done) {
                                stream_finished = true;
                            }
                            cv.notify_one();
                        };
                        std::string reply;
                        _lm->SendMessageStream(updated_session.model.model_name, updated_session, content, &reply, callback);

                        {
                            std::unique_lock<std::mutex> lk(mtx);
                            cv.wait(lk, [&stream_finished] { return stream_finished; });
                        }

                        sink.write("data: [DONE]\n\n", 15);

                        /// 流结束后将完整回复持久化到数据库
                        if (!accumulated.empty()) {
                            _sm->AddMessage(session_id, "assistant", accumulated);
                        }

                        sink.done();
                        return true;
                    });
            });
        }
    public:
        /// @brief 构造聊天服务器
        /// @param sm 会话管理器共享指针
        /// @param lm LLM 管理器共享指针
        /// @param static_dir 前端静态文件目录路径
        ChatServer(std::shared_ptr<SessionManager> sm, std::shared_ptr<LLMManager> lm, const std::string& static_dir = "./sdk/server/static")
            : _sm(sm)
            , _lm(lm)
            , _static_dir(static_dir)
        {
        }

        /// @brief 启动 HTTP 服务器并阻塞
        /// @param port 监听端口号
        /// @return 服务器正常退出返回 true
        bool Start(int port)
        {
            _svr = std::make_unique<httplib::Server>();
            SetupRoutes(*_svr);
            _svr->set_mount_point("/", _static_dir);
            return _svr->listen("0.0.0.0", port);
        }

        /// @brief 停止 HTTP 服务器
        void Stop()
        {
            if (_svr) {
                _svr->stop();
            }
        }

    private:

        std::shared_ptr<ns_ai_access::SessionManager> _sm;  ///< 会话管理器
        std::shared_ptr<ns_ai_access::LLMManager> _lm;;     ///< LLM 管理器
        std::unique_ptr<httplib::Server> _svr;               ///< HTTP 服务器实例

    };
};


#endif