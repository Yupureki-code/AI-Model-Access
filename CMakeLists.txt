cmake_minimum_required(VERSION 3.16)
project(ai-model-access VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

set(DB_PATH ${CMAKE_SOURCE_DIR}/data)

configure_file(${CMAKE_SOURCE_DIR}/config.in.h ${CMAKE_SOURCE_DIR}/sdk/comm/config.h)

add_subdirectory(sdk)
