add_executable(ai_chat_server
    main.cpp
    ChatServer.hpp
    ChatServer.cpp
)

target_include_directories(ai_chat_server PRIVATE
    ${CMAKE_SOURCE_DIR}/sdk
)

target_link_libraries(ai_chat_server PRIVATE ai_sdk)
