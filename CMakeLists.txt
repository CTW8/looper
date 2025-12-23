cmake_minimum_required(VERSION 3.12)
project(looper LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(looper
    src/ALooper.cpp
    src/AHandler.cpp
    src/AMessage.cpp
)

target_include_directories(looper PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_executable(looper_async_example
    examples/async_test.cpp
)

target_link_libraries(looper_async_example PRIVATE looper)

add_executable(looper_full_test
    examples/full_test.cpp
)

target_link_libraries(looper_full_test PRIVATE looper)
