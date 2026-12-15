cmake_minimum_required(VERSION 3.20)

project(in_memory_key_value VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(kv_core STATIC
    src/application.cpp
    src/command_parser.cpp
    src/key_value_store.cpp
    src/transaction.cpp
)

target_include_directories(kv_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_executable(target_exec src/main.cpp)
target_link_libraries(target_exec PRIVATE kv_core)

include(CTest)
if(BUILD_TESTING)
    foreach(test_case IN ITEMS
            overwrite
            delete
            list_and_clear
            invalid_input
            quit
            transaction_commit
            transaction_rollback
            transaction_errors
            transaction_quit)
        add_test(NAME cli.${test_case}
            COMMAND ${CMAKE_COMMAND}
                "-DEXECUTABLE=$<TARGET_FILE:target_exec>"
                "-DCASE=${test_case}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_cli.cmake"
        )
    endforeach()

    add_executable(kv_tests tests/unit_tests.cpp)
    target_link_libraries(kv_tests PRIVATE kv_core)
    target_compile_options(kv_tests PRIVATE -Wall -Wextra -Werror)
    add_test(NAME unit.kv_tests COMMAND kv_tests)

    add_executable(kv_stress tests/stress_tests.cpp)
    target_link_libraries(kv_stress PRIVATE kv_core)
    target_compile_options(kv_stress PRIVATE -Wall -Wextra -Werror)
    add_test(NAME stress.kv_stress
        COMMAND kv_stress $<TARGET_FILE:target_exec> ${CMAKE_CURRENT_BINARY_DIR}
    )
    set_tests_properties(stress.kv_stress PROPERTIES TIMEOUT 300)
endif()

install(TARGETS target_exec RUNTIME DESTINATION bin)
install(FILES README.md DESTINATION .)

set(CPACK_GENERATOR "TGZ")
set(CPACK_PACKAGE_FILE_NAME
    "redis-lite-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
include(CPack)
