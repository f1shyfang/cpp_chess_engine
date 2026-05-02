cmake_minimum_required(VERSION 3.10)
project(chess_solver)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -flto")
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0")

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Main engine executable
add_executable(chess_engine
    src/main.cpp
    src/bitboard.cpp
    src/move.cpp
    src/position.cpp
    src/evaluation.cpp
    src/search.cpp
    src/uci.cpp
    src/engine.cpp
)

target_include_directories(chess_engine PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Perft test executable
add_executable(perft_test
    tests/perft.cpp
    src/bitboard.cpp
    src/move.cpp
    src/position.cpp
    src/evaluation.cpp
    src/search.cpp
    src/engine.cpp
)

target_include_directories(perft_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Benchmark executable
add_executable(benchmark
    tests/benchmark.cpp
    src/bitboard.cpp
    src/move.cpp
    src/position.cpp
    src/evaluation.cpp
    src/search.cpp
    src/engine.cpp
)

target_include_directories(benchmark PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
