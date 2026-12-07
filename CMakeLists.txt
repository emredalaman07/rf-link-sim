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
    src/crc32.cpp
    src/frame.cpp
    src/hamming.cpp
    src/interleaver.cpp
    src/modulation.cpp
    src/lfsr.cpp
    src/spread.cpp
    src/channel.cpp
    src/arq.cpp
    src/link_pipeline.cpp
)
target_include_directories(rflink PUBLIC include)

add_executable(rflink_cli src/main.cpp)
target_link_libraries(rflink_cli PRIVATE rflink)

enable_testing()

add_executable(test_bit_buffer tests/test_bit_buffer.cpp)
target_link_libraries(test_bit_buffer PRIVATE rflink)
add_test(NAME bit_buffer COMMAND test_bit_buffer)

add_executable(test_frame tests/test_frame.cpp)
target_link_libraries(test_frame PRIVATE rflink)
add_test(NAME frame COMMAND test_frame)

add_executable(test_fec tests/test_fec.cpp)
target_link_libraries(test_fec PRIVATE rflink)
add_test(NAME fec COMMAND test_fec)

add_executable(test_modulation tests/test_modulation.cpp)
target_link_libraries(test_modulation PRIVATE rflink)
add_test(NAME modulation COMMAND test_modulation)

add_executable(test_spread tests/test_spread.cpp)
target_link_libraries(test_spread PRIVATE rflink)
add_test(NAME spread COMMAND test_spread)

add_executable(test_channel tests/test_channel.cpp)
target_link_libraries(test_channel PRIVATE rflink)
add_test(NAME channel COMMAND test_channel)

add_executable(test_arq tests/test_arq.cpp)
target_link_libraries(test_arq PRIVATE rflink)
add_test(NAME arq COMMAND test_arq)

add_executable(test_pipeline tests/test_pipeline.cpp)
target_link_libraries(test_pipeline PRIVATE rflink)
add_test(NAME pipeline COMMAND test_pipeline)
