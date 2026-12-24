cmake_minimum_required(VERSION 3.20)

project(mini-db LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_CXX_EXTENSIONS OFF)

add_library(minidb_warnings INTERFACE)

target_compile_options(minidb_warnings INTERFACE 
    -Wall -Wextra -Wpedantic -Werror
    -Wshadow -Wconversion -Wsign-conversion
    -Wold-style-cast -Wimplicit-fallthrough)

add_library(minidb_core
    src/meta_command.cpp 
    src/statement.cpp 
    src/table.cpp
    src/row_serialization.cpp
    src/file.cpp)

add_executable(mini-db apps/main.cpp)

target_include_directories(minidb_core PUBLIC include)

target_link_libraries(mini-db PRIVATE minidb_core)
target_link_libraries(mini-db PRIVATE minidb_warnings)
target_link_libraries(minidb_core PRIVATE minidb_warnings)

include(FetchContent)

FetchContent_Declare(googletest 
    GIT_REPOSITORY https://github.com/google/googletest.git 
    GIT_TAG v1.18.0
    GIT_SHALLOW TRUE)

FetchContent_MakeAvailable(googletest)

enable_testing()

add_executable(minidb_tests 
    tests/statement_test.cpp
    tests/meta_command_test.cpp
    tests/table_test.cpp
    tests/row_serialization_test.cpp
    tests/file_test.cpp)

target_link_libraries(minidb_tests PRIVATE minidb_core GTest::gtest_main)
target_link_libraries(minidb_tests PRIVATE minidb_warnings)

include(GoogleTest)

gtest_discover_tests(minidb_tests)

add_test(NAME e2e.empty_table
        COMMAND sh run_case.sh $<TARGET_FILE:mini-db> empty_table ${CMAKE_CURRENT_BINARY_DIR}
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e)

add_test(NAME e2e.insert_and_select
        COMMAND sh run_case.sh $<TARGET_FILE:mini-db> insert_and_select ${CMAKE_CURRENT_BINARY_DIR}
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e)

add_test(NAME e2e.errors
        COMMAND sh run_case.sh $<TARGET_FILE:mini-db> errors ${CMAKE_CURRENT_BINARY_DIR}
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e)

add_test(NAME e2e.table_full
        COMMAND sh run_case.sh $<TARGET_FILE:mini-db> table_full ${CMAKE_CURRENT_BINARY_DIR}
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e)

add_test(NAME e2e.usage
        COMMAND sh exit_code.sh $<TARGET_FILE:mini-db> 
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e)

set_tests_properties(
    e2e.usage
    PROPERTIES 
    PASS_REGULAR_EXPRESSION 
    "Usage: mini-db <database file>, exit code 1")
 
add_test(NAME e2e.restart
        COMMAND sh run_case.sh $<TARGET_FILE:mini-db> restart ${CMAKE_CURRENT_BINARY_DIR}
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e)

add_test(NAME e2e.open_directory
        COMMAND sh exit_code.sh $<TARGET_FILE:mini-db> .
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e)

set_tests_properties(
    e2e.open_directory
    PROPERTIES 
    PASS_REGULAR_EXPRESSION 
    "Error: cannot open '.': Is a directory, exit code 1")
