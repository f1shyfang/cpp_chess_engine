# Chess Engine Release Guide

## 📦 Available Binaries

### Linux (Ready Now)
- **File**: `chess_engine_linux` (50 KB)
- **Location**: `/release/chess_engine_linux`
- **Usage**: `./chess_engine_linux uci`

### Windows (Build Automatically)
- **Status**: Automated build via GitHub Actions
- **Automated Builds**: Triggered on every git tag (e.g., `v1.0.0`)
- **How to Get**:
  1. Push a git tag: `git tag v1.0.0 && git push origin v1.0.0`
  2. GitHub Actions builds automatically on Windows
  3. Download from [Releases page](../../releases)

## 🚀 Quick Start: Windows Users

### Option 1: Auto-Built Release (Easiest)
1. Go to the [Releases page](../../releases)
2. Download the latest `chess_engine.exe`
3. Place in your chess GUI directory
4. Done! It's UCI-compatible ♟️

### Option 2: Build Yourself on Windows
```batch
REM In the project root:
mkdir build
cd build
cmake .. -G "Visual Studio 17 2022"
cmake --build . --config Release
REM Output: build\Release\chess_engine.exe
```

### Option 3: Cross-Compile on Linux
```bash
# Install MinGW:
sudo apt-get install mingw-w64

# Build for Windows:
mkdir build-win && cd build-win
cmake .. -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc \
         -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++
cmake --build . --config Release
# Output: build-win\Release\chess_engine.exe
```

## 🎮 Using with Chess GUIs

### As UCI Engine in Any Chess GUI
1. Open your chess GUI (Chess.com app, Arena, ChessTempo, etc.)
2. Settings → Add UCI Engine
3. Point to `chess_engine.exe` (or `chess_engine_linux`)
4. Thresholds & limitations:
   - Default UCI depth: 20
   - Time per move: Configurable
   - Supports all UCI protocol features

### Drop-in Replacement
Perfect as a drop-in replacement for Stockfish or Komodo:
- Same UCI protocol interface
- Same command structure
- Same file format (Windows .exe, Linux ELF)

## 📋 File Manifest

```
release/
├── chess_engine_linux       # Linux binary (ready to use)
├── README.md               # This file
├── UCI_COMPATIBILITY.md    # UCI protocol details
└── WINDOWS_INTEGRATION_SUMMARY.md  # Windows setup guide

.github/workflows/
└── build-windows.yml       # GitHub Actions workflow (auto-builds .exe)
```

## ⚙️ Build Configuration

### Optimizations
- **Release Build**: `-O3 -march=native -flto` (Linux/MinGW)
- **Windows MSVC**: `/O2 /Oi /GL` with `/LTCG`
- Result: ~50 KB binary with high performance

### Requirements
- CMake 3.10+
- C++17 compiler
- Optional: Visual Studio 2022, MinGW, or GCC

## 🔗 Integration Points

### Windows .exe Details
- Name: `chess_engine.exe`
- Size: ~50 KB
- Platform: Windows 64-bit
- Language: C++17
- Features: Full UCI protocol support

### UCI Commands Supported
- `uci` - identify as UCI engine
- `isready` - ping
- `position` - set board state
- `go` - compute best move
- `stop` - halt search
- `setoption` - configure engine parameters

## 🔄 Continuous Integration

GitHub Actions workflow automatically:
1. Builds on Windows (Visual Studio 2022)
2. Builds on Linux (GCC)
3. Runs unit tests
4. Creates release artifacts
5. Publishes to Releases page

Triggered by:
- Git tags (e.g., `git tag v1.0.0`)
- Manual trigger (Actions tab)

## 📝 Next Steps

1. **For Windows**: Download from [Releases](../../releases) or tag a new version
2. **For Linux**: Use `release/chess_engine_linux` immediately
3. **For MacOS**: Use Linux binary via Docker/WSL or build with Clang

---

**Ready to play?** Download the binary for your platform and integrate with your favorite chess GUI! ♟️
