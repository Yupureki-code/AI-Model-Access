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
