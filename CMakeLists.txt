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

add_library(chess_core STATIC
    src/bitboard.cpp src/position.cpp src/evaluation.cpp
    src/search.cpp src/book.cpp
    src/time_manager.cpp src/uci_options.cpp
    src/search_engine.cpp src/uci.cpp)
target_include_directories(chess_core PUBLIC src)
target_link_libraries(chess_core PUBLIC Threads::Threads)

add_executable(chess_engine src/main.cpp)
target_link_libraries(chess_engine PRIVATE chess_core)

add_executable(perft_test tests/perft.cpp)
target_link_libraries(perft_test PRIVATE chess_core)

add_executable(benchmark tests/benchmark.cpp)
target_link_libraries(benchmark PRIVATE chess_core)

add_executable(tactics tests/tactics.cpp)
target_link_libraries(tactics PRIVATE chess_core)

add_executable(makemove tests/makemove.cpp)
target_link_libraries(makemove PRIVATE chess_core)
