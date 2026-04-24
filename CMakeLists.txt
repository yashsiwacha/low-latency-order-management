cmake_minimum_required(VERSION 3.20)
project(low_latency_matching_engine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_library(matching_engine_lib
    src/order_book.cpp
    src/matching_engine.cpp
)

target_include_directories(matching_engine_lib
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(matching_engine_lib
    PUBLIC
        Threads::Threads
)

add_executable(matching_engine_app
    src/main.cpp
)

target_link_libraries(matching_engine_app
    PRIVATE
        matching_engine_lib
)

enable_testing()

add_executable(matching_engine_tests
    tests/test_matching_engine.cpp
)

target_link_libraries(matching_engine_tests
    PRIVATE
        matching_engine_lib
)

add_test(
    NAME matching_engine_tests
    COMMAND matching_engine_tests
)
