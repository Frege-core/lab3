cmake_minimum_required(VERSION 3.16)

project(ParallelTextProcessor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_executable(parallel_text_processor
    src/main.cpp
)

target_include_directories(parallel_text_processor PRIVATE include)
target_link_libraries(parallel_text_processor PRIVATE Threads::Threads)

if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(parallel_text_processor PRIVATE -Wall -Wextra -Wpedantic)
endif()
