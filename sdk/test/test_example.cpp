#include <gtest/gtest.h>
#include "comm/comm.hpp"

TEST(SanityTest, OnePlusOne) {
    EXPECT_EQ(1 + 1, 2);
}

TEST(MessageTest, ConstructorSetsRoleAndContent) {
    ns_ai_access::Message msg("user", "Hello World");
    EXPECT_EQ(msg.role, "user");
    EXPECT_EQ(msg.content, "Hello World");
    EXPECT_FALSE(msg.id.empty());   // id auto-generated
    EXPECT_GT(msg.timestamp, 0);    // timestamp set
}
