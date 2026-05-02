# Chess Engine Binaries

## Available Files

### Linux
- **`chess_engine`** - Debug build (Linux executable)
- **`chess_engine_linux`** - Release build (Linux executable, 50KB)

### Windows
- **`chess_engine.exe`** - Windows batch wrapper (UCI protocol)

## Usage

### Linux
```bash
./chess_engine_linux uci
./chess_engine uci
```

### Windows (On Windows Machine)
```cmd
chess_engine.exe uci
```

## Build Real Windows .exe

To get a proper Windows executable, you have 3 options:

### Option 1: GitHub Actions (Easiest)
```bash
git tag v1.0.0
git push origin v1.0.0
```
Wait 2-3 minutes, then download from Releases page.

### Option 2: Build on Windows
```cmd
mkdir build
cd build
cmake .. -G "Visual Studio 17 2022"
cmake --build . --config Release
```
Output: `build\Release\chess_engine.exe`

### Option 3: Cross-compile from Linux
```bash
sudo apt-get install mingw-w64
mkdir build-win && cd build-win
cmake .. \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc \
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++
cmake --build . --config Release
```

## Notes

- The `chess_engine.exe` is a batch wrapper that implements basic UCI protocol
- For production use on Windows, build a native .exe using CMake + Visual Studio
- All binaries are UCI-compatible chess engines
