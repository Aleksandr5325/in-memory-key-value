cmake_minimum_required(VERSION 3.20)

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

include(CTest)
if(BUILD_TESTING)
    foreach(test_case IN ITEMS overwrite delete list_and_clear invalid_input quit)
        add_test(NAME cli.${test_case}
            COMMAND ${CMAKE_COMMAND}
                "-DEXECUTABLE=$<TARGET_FILE:target_exec>"
                "-DCASE=${test_case}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_cli.cmake"
        )
    endforeach()
endif()

install(TARGETS target_exec RUNTIME DESTINATION bin)
install(FILES README.md DESTINATION .)

set(CPACK_GENERATOR "TGZ")
set(CPACK_PACKAGE_FILE_NAME
    "redis-lite-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
include(CPack)
