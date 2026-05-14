#include <gtest/gtest.h>
#include <httplib.h>
#include <jsoncpp/json/json.h>
#include <jsoncpp/json/reader.h>
#include <jsoncpp/json/writer.h>
#include "ChatServer.hpp"
#include "manager/DataManager.hpp"
#include "manager/SessionManager.hpp"
#include "manager/LLMManager.hpp"
#include <thread>
#include <chrono>

class ChatServerTest : public ::testing::Test {
protected:
    void SetUp() override {
        dm = std::make_shared<ns_ai_access::DataManager>();
        ASSERT_TRUE(dm->Initialize(":memory:"));
        sm = std::make_shared<ns_ai_access::SessionManager>(dm);
        lm = std::make_shared<ns_ai_access::LLMManager>();
        server = std::make_unique<ns_ai_access::ChatServer>(sm, lm);
        port = 19876;
        t = std::thread([this]() { server->Start(port); });
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }

    void TearDown() override {
        server->Stop();
        if (t.joinable()) t.join();
    }

    std::string CreateTestSession(httplib::Client& cli,
                                  const std::string& model_name,
                                  const std::string& provider) {
        Json::Value req_body;
        req_body["model_name"] = model_name;
        req_body["provider"]   = provider;

        Json::StreamWriterBuilder builder;
        builder["indentation"] = "";

        auto res = cli.Post("/api/sessions",
                            Json::writeString(builder, req_body),
                            "application/json");
        Json::Value json;
        Json::Reader reader;
        reader.parse(res->body, json);
        return json["id"].asString();
    }

    std::shared_ptr<ns_ai_access::DataManager> dm;
    std::shared_ptr<ns_ai_access::SessionManager> sm;
    std::shared_ptr<ns_ai_access::LLMManager> lm;
    std::unique_ptr<ns_ai_access::ChatServer> server;
    std::thread t;
    int port;
};

// ---------------------------------------------------------------------------
// T1 — GET /api/sessions on an empty database returns 200 + valid JSON array
// ---------------------------------------------------------------------------
TEST_F(ChatServerTest, GetSessionsEmpty) {
    httplib::Client cli("localhost", port);
    auto res = cli.Get("/api/sessions");
    ASSERT_TRUE(res != nullptr);
    ASSERT_EQ(res->status, 200);

    Json::Value root;
    Json::Reader reader;
    ASSERT_TRUE(reader.parse(res->body, root));
    EXPECT_TRUE(root.isArray());
    EXPECT_EQ(root.size(), 0);
}

// ---------------------------------------------------------------------------
// T2 — POST /api/sessions creates a session and returns its "id"
// ---------------------------------------------------------------------------
TEST_F(ChatServerTest, CreateSession) {
    httplib::Client cli("localhost", port);

    Json::Value req_body;
    req_body["model_name"] = "test-model";
    req_body["provider"]   = "deepseek";

    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";

    auto res = cli.Post("/api/sessions",
                        Json::writeString(builder, req_body),
                        "application/json");
    ASSERT_TRUE(res != nullptr);
    ASSERT_EQ(res->status, 200);

    Json::Value resp;
    Json::Reader reader;
    ASSERT_TRUE(reader.parse(res->body, resp));
    EXPECT_TRUE(resp.isMember("id"));
    EXPECT_TRUE(resp.isMember("model_name"));
    EXPECT_EQ(resp["model_name"].asString(), "test-model");
}

// ---------------------------------------------------------------------------
// T3 — POST missing model_name → 400
// ---------------------------------------------------------------------------
TEST_F(ChatServerTest, CreateSessionMissingModelNameReturns400) {
    httplib::Client cli("localhost", port);

    Json::Value req_body;
    req_body["provider"] = "deepseek";

    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";

    auto res = cli.Post("/api/sessions",
                        Json::writeString(builder, req_body),
                        "application/json");
    ASSERT_TRUE(res != nullptr);
    EXPECT_EQ(res->status, 400);
}

// ---------------------------------------------------------------------------
// T4 — GET /api/sessions/{id} returns the session with model_name
// ---------------------------------------------------------------------------
TEST_F(ChatServerTest, GetSession) {
    httplib::Client cli("localhost", port);

    std::string sid = CreateTestSession(cli, "test-get", "ollama");
    ASSERT_FALSE(sid.empty());

    auto res = cli.Get("/api/sessions/" + sid);
    ASSERT_TRUE(res != nullptr);
    ASSERT_EQ(res->status, 200);

    Json::Value json;
    Json::Reader reader;
    ASSERT_TRUE(reader.parse(res->body, json));
    EXPECT_TRUE(json.isMember("model_name"));
    EXPECT_EQ(json["model_name"].asString(), "test-get");
    EXPECT_TRUE(json.isMember("messages"));
}

// ---------------------------------------------------------------------------
// T5 — DELETE /api/sessions/{id} removes session; subsequent GET → 404
// ---------------------------------------------------------------------------
TEST_F(ChatServerTest, DeleteSession) {
    httplib::Client cli("localhost", port);

    std::string sid = CreateTestSession(cli, "to-delete", "deepseek");
    ASSERT_FALSE(sid.empty());

    auto del_res = cli.Delete("/api/sessions/" + sid);
    ASSERT_TRUE(del_res != nullptr);
    EXPECT_EQ(del_res->status, 200);

    Json::Value del_json;
    Json::Reader reader;
    ASSERT_TRUE(reader.parse(del_res->body, del_json));
    EXPECT_TRUE(del_json.isMember("ok"));
    EXPECT_TRUE(del_json["ok"].asBool());

    auto get_res = cli.Get("/api/sessions/" + sid);
    ASSERT_TRUE(get_res != nullptr);
    EXPECT_EQ(get_res->status, 404);
}

// ---------------------------------------------------------------------------
// T6 — GET /api/sessions/nonexistent-id → not 200 (route doesn't match)
// ---------------------------------------------------------------------------
TEST_F(ChatServerTest, InvalidRouteReturns404) {
    httplib::Client cli("localhost", port);

    auto res = cli.Get("/api/sessions/nonexistent");
    ASSERT_TRUE(res != nullptr);
    EXPECT_NE(res->status, 200);
}

// T15 — SSE streaming verification:
//
//   Manual curl test for SSE streaming endpoint:
//
//   # Step 1 — create a session
//   SID=$(curl -s -X POST http://localhost:19876/api/sessions \
//     -H "Content-Type: application/json" \
//     -d '{"model_name":"test-stream","provider":"deepseek"}' | jq -r '.id')
//
//   # Step 2 — stream a message
//   curl -N -X POST http://localhost:19876/api/sessions/$SID/messages/stream \
//     -H "Content-Type: application/json" \
//     -d '{"content": "Hello"}'
//
//   Expected output (SSE frames):
//     data: <chunk1>
//     data: <chunk2>
//     ...
//     data: [DONE]
//
//   Note: Requires a real LLM provider configured in LLMManager or a mock
//   provider that streams back data. Without a real provider the request will
//   time out or return empty.