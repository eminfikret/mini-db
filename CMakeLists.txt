cmake_minimum_required(VERSION 3.20)

project(mini-db LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_CXX_EXTENSIONS OFF)

add_library(minidb_core
    src/meta_command.cpp 
    src/statement.cpp 
    src/table.cpp)

add_executable(mini-db apps/main.cpp)

target_include_directories(minidb_core PUBLIC include)

target_compile_options(minidb_core PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_compile_options(mini-db PRIVATE -Wall -Wextra -Wpedantic -Werror)

target_link_libraries(mini-db PRIVATE minidb_core)

include(FetchContent)

FetchContent_Declare(googletest 
    GIT_REPOSITORY https://github.com/google/googletest.git 
    GIT_TAG v1.18.0
    GIT_SHALLOW TRUE)

FetchContent_MakeAvailable(googletest)

add_executable(minidb_tests 
    tests/statement_test.cpp
    tests/meta_command_test.cpp
    tests/table_test.cpp)

target_link_libraries(minidb_tests PRIVATE minidb_core GTest::gtest_main)

target_compile_options(minidb_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
