cmake_minimum_required(VERSION 3.20)
project(rf_link_sim LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(rflink STATIC
    src/bit_buffer.cpp
)
target_include_directories(rflink PUBLIC include)

enable_testing()

add_executable(test_bit_buffer tests/test_bit_buffer.cpp)
target_link_libraries(test_bit_buffer PRIVATE rflink)
add_test(NAME bit_buffer COMMAND test_bit_buffer)
