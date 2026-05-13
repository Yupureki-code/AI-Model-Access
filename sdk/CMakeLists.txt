# ---- Dependencies ----
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

# zstd: required by httplib config (target zstd::libzstd_shared aliased to zstd::libzstd)
find_package(zstd REQUIRED)
if(NOT TARGET zstd::libzstd AND TARGET zstd::libzstd_shared)
    add_library(zstd::libzstd ALIAS zstd::libzstd_shared)
endif()

# httplib: header-only with cmake config
find_package(httplib REQUIRED)

# jsoncpp: provides imported target jsoncpp_lib
find_package(jsoncpp REQUIRED)

# SQLite3: cmake ships FindSQLite3 module (provides SQLite::SQLite3)
find_package(SQLite3 REQUIRED)

# Logger: external system library at /usr/local/lib/libLogger.so
find_library(Logger_LIBRARY Logger REQUIRED)
if(Logger_LIBRARY AND NOT TARGET Logger)
    add_library(Logger INTERFACE IMPORTED)
    set_target_properties(Logger PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "/usr/local/include"
        INTERFACE_LINK_LIBRARIES "${Logger_LIBRARY}"
    )
endif()

# ---- SDK Library ----
add_library(ai_sdk STATIC
    ai_sdk.cpp
    comm/comm.hpp
    providers/DeepSeekProvider.hpp
    providers/OllamaProvider.hpp
    manager/DataManager.cpp
    manager/SessionManager.hpp
    manager/SessionManager.cpp
)

target_include_directories(ai_sdk PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/comm
    ${CMAKE_CURRENT_SOURCE_DIR}/providers
    ${CMAKE_CURRENT_SOURCE_DIR}/manager
)

target_compile_definitions(ai_sdk PUBLIC CPPHTTPLIB_OPENSSL_SUPPORT)

target_link_libraries(ai_sdk PUBLIC
    jsoncpp_lib
    SQLite::SQLite3
    OpenSSL::SSL
    OpenSSL::Crypto
    Threads::Threads
    Logger
    httplib::httplib
)

# ---- Tests ----
add_subdirectory(test)
