# ---- Dependencies ----
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)
find_package(ZLIB REQUIRED)

# zstd: required by httplib config (target zstd::libzstd_shared aliased to zstd::libzstd)
find_package(zstd REQUIRED)
if(NOT TARGET zstd::libzstd AND TARGET zstd::libzstd_shared)
    add_library(zstd::libzstd ALIAS zstd::libzstd_shared)
endif()

# Brotli: httplib references Brotli::common, Brotli::encoder, Brotli::decoder
find_package(PkgConfig REQUIRED)
if(NOT TARGET Brotli::common)
    pkg_check_modules(BROTLI_COMMON libbrotlicommon IMPORTED_TARGET)
    if(BROTLI_COMMON_FOUND)
        add_library(Brotli::common ALIAS PkgConfig::BROTLI_COMMON)
    else()
        message(WARNING "Brotli common not found — httplib builds may use fallback")
    endif()
endif()
if(NOT TARGET Brotli::encoder)
    pkg_check_modules(BROTLI_ENCODER libbrotlienc IMPORTED_TARGET)
    if(BROTLI_ENCODER_FOUND)
        add_library(Brotli::encoder ALIAS PkgConfig::BROTLI_ENCODER)
    endif()
endif()
if(NOT TARGET Brotli::decoder)
    pkg_check_modules(BROTLI_DECODER libbrotlidec IMPORTED_TARGET)
    if(BROTLI_DECODER_FOUND)
        add_library(Brotli::decoder ALIAS PkgConfig::BROTLI_DECODER)
    endif()
endif()
# ZLIB::ZLIB is already created by find_package(ZLIB)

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
    manager/DataManager.hpp
    manager/SessionManager.hpp
    manager/LLMManager.hpp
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

# ---- Server ----
add_subdirectory(server)

# ---- Tests ----
#add_subdirectory(test)
