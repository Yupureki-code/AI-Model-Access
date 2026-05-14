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
#include "manager/SessionManager.hpp"
#include "manager/LLMManager.hpp"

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

class ChatServer {
public:
    ChatServer(ns_ai_access::SessionManager* sm, ns_ai_access::LLMManager* lm)
        : _sm(sm)
        , _lm(lm)
    {
    }

    bool Start(int port)
    {
        _svr = std::make_unique<httplib::Server>();
        SetupRoutes(*_svr);
        _svr->set_mount_point("/", "./server/static");
        return _svr->listen("0.0.0.0", port);
    }

    void Stop()
    {
        if (_svr) {
            _svr->stop();
        }
    }

private:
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
            std::string reply = _lm->SendMessage(updated_session, content);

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

                    auto callback = [&](const std::string& chunk, bool is_done) {
                        std::lock_guard<std::mutex> lk(mtx);
                        if (!chunk.empty()) {
                            accumulated += chunk;
                            std::string frame = "data: " + chunk + "\n\n";
                            sink.write(frame.data(), frame.size());
                        }
                        if (is_done) {
                            stream_finished = true;
                        }
                        cv.notify_one();
                    };

                    this->_lm->SendMessageStream(updated_session, content, callback);

                    {
                        std::unique_lock<std::mutex> lk(mtx);
                        cv.wait(lk, [&stream_finished] { return stream_finished; });
                    }

                    sink.write("data: [DONE]\n\n", 15);

                    if (!accumulated.empty()) {
                        _sm->AddMessage(session_id, "assistant", accumulated);
                    }

                    sink.done();
                    return true;
                });
        });
    }

    ns_ai_access::SessionManager* _sm;
    ns_ai_access::LLMManager* _lm;
    std::unique_ptr<httplib::Server> _svr;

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

    std::string ErrorJson(const std::string& msg, int code)
    {
        Json::Value j;
        j["error"] = msg;
        j["code"]  = code;

        Json::StreamWriterBuilder builder;
        builder["indentation"] = "";
        return Json::writeString(builder, j);
    }

    ns_ai_access::LLMProviders ParseProvider(const std::string& str)
    {
        std::string upper = str;
        std::transform(upper.begin(), upper.end(), upper.begin(), ::toupper);

        if (upper == "OLLAMA")  return ns_ai_access::OLLAMA;
        if (upper == "CHATGPT") return ns_ai_access::CHATGPT;
        if (upper == "GEMINI")  return ns_ai_access::GEMINI;
        return ns_ai_access::DEEPSEEK;
    }
};

#endif
