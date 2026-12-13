cmake_minimum_required(VERSION 3.20)
project(colengine VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# ---- core library ----
add_library(engine src/table.cpp src/csv_reader.cpp src/ops.cpp)
target_include_directories(engine PUBLIC include)
target_compile_options(engine PRIVATE -Wall -Wextra -Wpedantic)

# Sanitizers only in Debug (they slow things down; never benchmark with them)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
  target_compile_options(engine PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(engine PUBLIC -fsanitize=address,undefined)
endif()

# ---- CLI ----
add_executable(colengine src/main.cpp)
target_link_libraries(colengine PRIVATE engine)

# ---- tests ----
include(FetchContent)
FetchContent_Declare(googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip)
FetchContent_MakeAvailable(googletest)
enable_testing()
add_executable(tests tests/test_table.cpp tests/test_csv_reader.cpp tests/test_ops.cpp)
target_link_libraries(tests PRIVATE engine GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(tests)