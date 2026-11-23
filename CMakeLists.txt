cmake_minimum_required(VERSION 3.10)

project(in_memory_key_value VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(target_exec)

target_sources(target_exec
    PRIVATE
        src/main.cpp
        src/application.cpp
        src/command_parser.cpp
        src/key_value_store.cpp
)

target_include_directories(target_exec
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)
