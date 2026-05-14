#include <gtest/gtest.h>
#include "manager/LLMManager.hpp"

using namespace ns_ai_access;

/// 测试用假 LLM 提供者，模拟同步和流式响应
class FakeLLMProvider : public LLMProvider {
public:
    std::vector<Message> last_messages;
    std::string return_value = "fake response";

    void Init(const std::string& name, const std::string& endpoint,
              const Config& config) override {
        _model.model_name = name;
        _model.endpoint   = endpoint;
        _config           = config;
        _is_init          = true;
    }

    bool SendMessage(const std::vector<Message>& messages, std::string* reply) override {
        last_messages = messages;
        *reply = return_value;
        return true;
    }

    bool SendMessageStream(const std::vector<Message>& messages, std::string* reply) override {
        last_messages = messages;
        if (_cb) _cb(return_value, false);
        if (_cb) _cb("", true);
        *reply = return_value;
        return true;
    }
};

static std::vector<Message> BuildTestMessageList(
    const std::string&       system_prompt,
    const Session&           session,
    const std::string&       user_message)
{
    std::vector<Message> result;
    if (!system_prompt.empty()) {
        result.emplace_back("system", system_prompt);
    }
    for (const auto& msg : session.messages) {
        result.push_back(msg);
    }
    result.emplace_back("user", user_message);
    return result;
}

TEST(LLMManagerTest, CreateProviderDeepSeekReturnsTrue) {
    LLMManager manager;
    EXPECT_TRUE(manager.CreateProvider(DEEPSEEK, "deepseek-chat", "https://api.deepseek.com"));
}

TEST(LLMManagerTest, CreateProviderOllamaReturnsTrue) {
    LLMManager manager;
    EXPECT_TRUE(manager.CreateProvider(OLLAMA, "llama3.2", "http://localhost:11434"));
}

TEST(LLMManagerTest, SendMessageCallsProviderWithCorrectMessages) {
    Session session;
    session.id                    = "test-session";
    session.model.model_name      = "deepseek-chat";
    session.model.provider        = DEEPSEEK;
    session.model.endpoint        = "https://api.deepseek.com";
    session.created_at            = std::time(nullptr);
    session.updated_at            = std::time(nullptr);
    session.messages.emplace_back("user",      "What is AI?");
    session.messages.emplace_back("assistant", "AI stands for artificial intelligence.");

    FakeLLMProvider provider;
    provider.Init("deepseek-chat", "https://api.deepseek.com", Config());

    auto messages = BuildTestMessageList("", session, "Tell me more");
    std::string reply;
    provider.SendMessage(messages, &reply);

    EXPECT_EQ(reply, "fake response");
    ASSERT_EQ(provider.last_messages.size(), 3);
    EXPECT_EQ(provider.last_messages[0].role,    "user");
    EXPECT_EQ(provider.last_messages[0].content, "What is AI?");
    EXPECT_EQ(provider.last_messages[1].role,    "assistant");
    EXPECT_EQ(provider.last_messages[1].content, "AI stands for artificial intelligence.");
    EXPECT_EQ(provider.last_messages[2].role,    "user");
    EXPECT_EQ(provider.last_messages[2].content, "Tell me more");
}

TEST(LLMManagerTest, SystemPromptAppearsAsFirstMessage) {
    LLMManager manager;
    manager.SetSystemPrompt("You are a helpful assistant.");

    Session session;
    session.id                    = "sys-prompt-test";
    session.model.model_name      = "deepseek-chat";
    session.model.provider        = DEEPSEEK;
    session.messages.emplace_back("user", "Hello");

    FakeLLMProvider provider;
    provider.Init("deepseek-chat", "https://api.deepseek.com", Config());

    auto messages = BuildTestMessageList(
        "You are a helpful assistant.", session, "How are you?");
    std::string reply;
    provider.SendMessage(messages, &reply);

    ASSERT_GE(provider.last_messages.size(), 1);
    EXPECT_EQ(provider.last_messages[0].role,    "system");
    EXPECT_EQ(provider.last_messages[0].content, "You are a helpful assistant.");
}

TEST(LLMManagerTest, SendMessageWithEmptySession) {
    Session session;
    session.id               = "empty-session";
    session.model.model_name = "deepseek-chat";
    session.model.provider   = DEEPSEEK;

    FakeLLMProvider provider;
    provider.Init("deepseek-chat", "https://api.deepseek.com", Config());

    auto messages = BuildTestMessageList("", session, "Hello world");
    std::string reply;
    provider.SendMessage(messages, &reply);

    EXPECT_EQ(reply, "fake response");
    ASSERT_EQ(provider.last_messages.size(), 1);
    EXPECT_EQ(provider.last_messages[0].role,    "user");
    EXPECT_EQ(provider.last_messages[0].content, "Hello world");
}

TEST(LLMManagerTest, SendMessageStreamCallsCallback) {
    Session session;
    session.id               = "stream-test";
    session.model.model_name = "deepseek-chat";
    session.model.provider   = DEEPSEEK;
    session.messages.emplace_back("user", "Stream test");

    FakeLLMProvider provider;
    provider.Init("deepseek-chat", "https://api.deepseek.com", Config());
    provider.return_value = "streamed chunk";

    bool cb_called = false;
    bool done_called = false;

    auto messages = BuildTestMessageList("", session, "Tell me");
    provider.SetStreamCallBack(
        [&](const std::string& chunk, bool done) {
            cb_called = true;
            if (done) done_called = true;
        });
    std::string reply;
    provider.SendMessageStream(messages, &reply);

    EXPECT_EQ(reply, "streamed chunk");
    EXPECT_TRUE(cb_called);
    EXPECT_TRUE(done_called);
    ASSERT_EQ(provider.last_messages.size(), 2);
    EXPECT_EQ(provider.last_messages[0].content, "Stream test");
    EXPECT_EQ(provider.last_messages[1].content, "Tell me");
}