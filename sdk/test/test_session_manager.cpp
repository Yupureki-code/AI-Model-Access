#include <gtest/gtest.h>
#include <thread>
#include <chrono>
#include "manager/DataManager.hpp"
#include "manager/SessionManager.hpp"

using namespace ns_ai_access;

class SessionManagerTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        dm = std::make_shared<DataManager>();
        ASSERT_TRUE(dm->Initialize(":memory:"));
        sm = std::make_shared<SessionManager>(dm);
    }

    std::shared_ptr<DataManager> dm;
    std::shared_ptr<SessionManager> sm;
};

TEST_F(SessionManagerTest, CreateSessionReturnsValidId)
{
    std::string id = sm->CreateSession("test-model", DEEPSEEK, "test-endpoint");
    EXPECT_FALSE(id.empty());
}

TEST_F(SessionManagerTest, CreateTwoSessionsHaveDifferentIds)
{
    std::string id1 = sm->CreateSession("model-a", DEEPSEEK, "endpoint-a");
    std::string id2 = sm->CreateSession("model-b", OLLAMA, "endpoint-b");
    EXPECT_NE(id1, id2);
}

TEST_F(SessionManagerTest, GetSessionReturnsCorrectSession)
{
    std::string id = sm->CreateSession("test-model", DEEPSEEK, "test-endpoint");

    Session result = sm->GetSession(id);
    EXPECT_EQ(result.id, id);
    EXPECT_EQ(result.model.model_name, "test-model");
    EXPECT_EQ(result.model.provider, DEEPSEEK);
}

TEST_F(SessionManagerTest, ListSessionsReturnsAll)
{
    sm->CreateSession("model-a", DEEPSEEK, "endpoint-a");
    sm->CreateSession("model-b", OLLAMA, "endpoint-b");

    std::vector<Session> sessions = sm->ListSessions();
    ASSERT_EQ(sessions.size(), 2);
}

TEST_F(SessionManagerTest, DeleteSessionRemovesIt)
{
    std::string id = sm->CreateSession("test-model", DEEPSEEK, "test-endpoint");
    EXPECT_TRUE(sm->DeleteSession(id));

    Session result = sm->GetSession(id);
    EXPECT_TRUE(result.id.empty());
}

TEST_F(SessionManagerTest, AddMessageAndGetMessages)
{
    std::string id = sm->CreateSession("test-model", DEEPSEEK, "test-endpoint");

    sm->AddMessage(id, "user", "First message");
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    sm->AddMessage(id, "assistant", "Second message");

    std::vector<Message> msgs = sm->GetMessages(id);
    ASSERT_EQ(msgs.size(), 2);
    EXPECT_EQ(msgs[0].role, "user");
    EXPECT_EQ(msgs[0].content, "First message");
    EXPECT_EQ(msgs[1].role, "assistant");
    EXPECT_EQ(msgs[1].content, "Second message");
}

TEST_F(SessionManagerTest, GetNonexistentSessionReturnsEmpty)
{
    Session result = sm->GetSession("nonexistent-id");
    EXPECT_TRUE(result.id.empty());
}