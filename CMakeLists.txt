cmake_minimum_required(VERSION 3.10)
project(chess_solver)

set(CMAKE_CXX_STANDARD 17)

find_package(Threads REQUIRED)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Platform-specific optimization flags
if(MSVC)
    # Windows / Visual Studio
    set(CMAKE_CXX_FLAGS_RELEASE "/O2 /Oi /GL")
    set(CMAKE_EXE_LINKER_FLAGS_RELEASE "/LTCG")
    set(CMAKE_CXX_FLAGS_DEBUG "/Zi /Od")
    add_compile_definitions(_USE_MATH_DEFINES)
else()
    # GCC / Clang (Linux, Mac, MinGW)
    set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -flto")
    set(CMAKE_CXX_FLAGS_DEBUG "-g -O0")
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# If we're using the MinGW-w64 cross-compiler, prefer static linking
# of libgcc and libstdc++ to avoid distributing runtime DLLs like
# libgcc_s_seh-1.dll alongside the .exe.
if(CMAKE_CXX_COMPILER MATCHES "x86_64-w64-mingw32.*")
    set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} -static-libgcc -static-libstdc++")
endif()

# Main engine executable
add_executable(chess_engine
    src/main.cpp
    src/bitboard.cpp
    src/move.cpp
    src/position.cpp
    src/evaluation.cpp
    src/search.cpp
    src/book.cpp
    src/uci.cpp
    src/engine.cpp
)

target_include_directories(chess_engine PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(chess_engine PRIVATE Threads::Threads)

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
target_link_libraries(perft_test PRIVATE Threads::Threads)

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
target_link_libraries(benchmark PRIVATE Threads::Threads)

# Tactics / strength regression harness
add_executable(tactics
    tests/tactics.cpp
    src/bitboard.cpp
    src/move.cpp
    src/position.cpp
    src/evaluation.cpp
    src/search.cpp
    src/engine.cpp
)

target_include_directories(tactics PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(tactics PRIVATE Threads::Threads)
