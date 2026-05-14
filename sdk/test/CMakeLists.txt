enable_testing()

# GTest
find_package(GTest REQUIRED)

# test_main — standalone entry point (can build, not auto-discovered)
add_executable(test_main test_main.cpp)
target_link_libraries(test_main PRIVATE GTest::gtest)

# test_example — auto-discovered by ctest
add_executable(test_example test_example.cpp)
target_link_libraries(test_example PRIVATE GTest::gtest_main ai_sdk)
gtest_discover_tests(test_example)

# test_data_manager — DataManager CRUD unit tests
add_executable(test_data_manager test_data_manager.cpp)
target_link_libraries(test_data_manager PRIVATE GTest::gtest_main ai_sdk)
gtest_discover_tests(test_data_manager)

# test_llm_manager — LLMManager unit tests with FakeLLMProvider
add_executable(test_llm_manager test_llm_manager.cpp)
target_link_libraries(test_llm_manager PRIVATE GTest::gtest_main ai_sdk)
gtest_discover_tests(test_llm_manager)

# test_session_manager — SessionManager unit tests
add_executable(test_session_manager test_session_manager.cpp)
target_link_libraries(test_session_manager PRIVATE GTest::gtest_main ai_sdk)
gtest_discover_tests(test_session_manager)

# test_chat_server — ChatServer integration tests (HTTP)
add_executable(test_chat_server
    test_chat_server.cpp
    ${CMAKE_SOURCE_DIR}/server/ChatServer.cpp
)
target_include_directories(test_chat_server PRIVATE
    ${CMAKE_SOURCE_DIR}/server
)
target_link_libraries(test_chat_server PRIVATE GTest::gtest_main ai_sdk Threads::Threads)
gtest_discover_tests(test_chat_server)
