add_executable(ai_chat_server
    main.cpp
    ChatServer.hpp
)

target_include_directories(ai_chat_server PRIVATE
    ${CMAKE_SOURCE_DIR}/sdk
)

target_compile_definitions(ai_chat_server PRIVATE
    STATIC_DIR="${CMAKE_SOURCE_DIR}/sdk/server/static"
)

target_link_libraries(ai_chat_server PRIVATE ai_sdk)

# 将可执行文件输出到项目根目录的 output/ 目录
set_target_properties(ai_chat_server PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/output"
)
