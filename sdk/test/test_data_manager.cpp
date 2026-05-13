#include <gtest/gtest.h>
#include <thread>
#include <chrono>
#include "manager/DataManager.hpp"

using namespace ns_ai_access;

class DataManagerTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        ASSERT_TRUE(dm.Initialize(":memory:"));
    }

    DataManager dm;
};

TEST_F(DataManagerTest, InitializeCreatesTables)
{
    sqlite3* db = dm.GetDB();
    ASSERT_NE(db, nullptr);

    auto TableExists = [db](const std::string& name) -> bool {
        std::string sql =
            "SELECT 1 FROM sqlite_master WHERE type='table' AND name='" + name + "'";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
            return false;
        bool exists = (sqlite3_step(stmt) == SQLITE_ROW);
        sqlite3_finalize(stmt);
        return exists;
    };

    EXPECT_TRUE(TableExists("users"));
    EXPECT_TRUE(TableExists("sessions"));
    EXPECT_TRUE(TableExists("messages"));
}

TEST_F(DataManagerTest, CreateAndGetSession)
{
    Session s;
    s.id = "test-session-1";
    s.model.model_name  = "test-model";
    s.model.provider    = DEEPSEEK;
    s.created_at        = std::time(nullptr);
    s.updated_at        = std::time(nullptr);

    ASSERT_TRUE(dm.CreateSession(s));

    Session result = dm.GetSession("test-session-1");
    EXPECT_EQ(result.id,                 s.id);
    EXPECT_EQ(result.model.model_name,   s.model.model_name);
    EXPECT_EQ(result.model.provider,     s.model.provider);
    EXPECT_EQ(result.created_at,         s.created_at);
    EXPECT_EQ(result.updated_at,         s.updated_at);
}

TEST_F(DataManagerTest, ListSessions)
{
    time_t now = std::time(nullptr);

    Session s1;
    s1.id = "session-a";
    s1.model.model_name  = "model-a";
    s1.model.provider    = DEEPSEEK;
    s1.created_at        = now;
    s1.updated_at        = now + 5;

    Session s2;
    s2.id = "session-b";
    s2.model.model_name  = "model-b";
    s2.model.provider    = OLLAMA;
    s2.created_at        = now;
    s2.updated_at        = now + 1;

    ASSERT_TRUE(dm.CreateSession(s1));
    ASSERT_TRUE(dm.CreateSession(s2));

    std::vector<Session> sessions = dm.ListSessions();
    ASSERT_EQ(sessions.size(), 2);
    EXPECT_EQ(sessions[0].id, "session-a");
    EXPECT_EQ(sessions[1].id, "session-b");
}

TEST_F(DataManagerTest, DeleteSession)
{
    Session s;
    s.id = "to-delete";
    s.model.model_name  = "del-model";
    s.model.provider    = DEEPSEEK;
    s.created_at        = std::time(nullptr);
    s.updated_at        = std::time(nullptr);

    ASSERT_TRUE(dm.CreateSession(s));
    EXPECT_TRUE(dm.DeleteSession("to-delete"));

    Session result = dm.GetSession("to-delete");
    EXPECT_TRUE(result.id.empty());
}

TEST_F(DataManagerTest, DeleteSessionCascadeMessages)
{
    Session s;
    s.id = "cascade-test";
    s.model.model_name  = "model";
    s.model.provider    = DEEPSEEK;
    s.created_at        = std::time(nullptr);
    s.updated_at        = std::time(nullptr);

    ASSERT_TRUE(dm.CreateSession(s));

    Message msg1("user",      "Hello");
    Message msg2("assistant", "Hi there");
    ASSERT_TRUE(dm.AddMessage("cascade-test", msg1));
    ASSERT_TRUE(dm.AddMessage("cascade-test", msg2));

    EXPECT_EQ(dm.GetMessages("cascade-test").size(), 2);

    ASSERT_TRUE(dm.DeleteSession("cascade-test"));

    EXPECT_TRUE(dm.GetMessages("cascade-test").empty());
}

TEST_F(DataManagerTest, AddAndGetMessages)
{
    Session s;
    s.id = "msg-test";
    s.model.model_name  = "model";
    s.model.provider    = DEEPSEEK;
    s.created_at        = std::time(nullptr);
    s.updated_at        = std::time(nullptr);

    ASSERT_TRUE(dm.CreateSession(s));

    Message msg1("user",      "First message");
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    Message msg2("assistant", "Second message");

    ASSERT_TRUE(dm.AddMessage("msg-test", msg1));
    ASSERT_TRUE(dm.AddMessage("msg-test", msg2));

    std::vector<Message> msgs = dm.GetMessages("msg-test");
    ASSERT_EQ(msgs.size(), 2);
    EXPECT_EQ(msgs[0].role,    "user");
    EXPECT_EQ(msgs[0].content, "First message");
    EXPECT_EQ(msgs[1].role,    "assistant");
    EXPECT_EQ(msgs[1].content, "Second message");
}

TEST_F(DataManagerTest, UpdateSessionTimestamp)
{
    Session s;
    s.id = "timestamp-test";
    s.model.model_name  = "model";
    s.model.provider    = DEEPSEEK;
    s.created_at        = std::time(nullptr);
    s.updated_at        = std::time(nullptr);

    ASSERT_TRUE(dm.CreateSession(s));
    time_t original = s.updated_at;

    std::this_thread::sleep_for(std::chrono::seconds(1));

    ASSERT_TRUE(dm.UpdateSessionTimestamp("timestamp-test"));

    Session result = dm.GetSession("timestamp-test");
    EXPECT_GT(result.updated_at, original);
}

TEST_F(DataManagerTest, GetNonexistentSession)
{
    Session result = dm.GetSession("nonexistent");
    EXPECT_TRUE(result.id.empty());
}
