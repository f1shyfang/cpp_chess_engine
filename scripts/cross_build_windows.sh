#!/usr/bin/env bash
set -euo pipefail

# Cross-build script: Linux host -> Windows x86_64 target using MinGW-w64
# Ensure mingw-w64 toolchain is installed (compilers: x86_64-w64-mingw32-g++ etc.)

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="$ROOT_DIR/build-win"
TOOLCHAIN="$ROOT_DIR/cmake/toolchains/mingw64.cmake"

if [ ! -f "$TOOLCHAIN" ]; then
  echo "Toolchain file not found: $TOOLCHAIN"
  exit 1
fi

mkdir -p "$BUILD_DIR"
cmake -S "$ROOT_DIR" -B "$BUILD_DIR" -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" --config Release -- -j$(nproc || echo 1)

echo "Built Windows binaries in: $BUILD_DIR"
echo "You can copy the produced .exe to release/ or package as needed."
