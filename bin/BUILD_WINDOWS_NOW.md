# Build Windows Chess Engine Executable

Since the Linux system cannot cross-compile to Windows, here are three immediate options:

## Option 1: Build on This Windows Machine (Fastest)

### Step 1: Install Requirements
- Download [CMake](https://cmake.org/download/) (if not installed)
- Download [Visual Studio Build Tools 2022](https://visualstudio.microsoft.com/downloads/) or full Visual Studio

### Step 2: Open Command Prompt and Run
```cmd
cd C:\path\to\chess_solver
mkdir build
cd build
cmake .. -G "Visual Studio 17 2022"
cmake --build . --config Release
```

**Output**: `build\Release\chess_engine.exe` (real compiled executable!)

### Step 3: Copy to bin
```cmd
copy build\Release\chess_engine.exe ..\bin\chess_engine.exe
```

---

## Option 2: Use GitHub Actions (Automatic)

```bash
git tag v1.0.0
git push origin v1.0.0
```

Then wait 2-3 minutes and download from Releases page. The GitHub Actions workflow will build a native Windows executable automatically.

---

## Option 3: Remote Build on Linux Server

If you have access to a Linux server with build tools:
```bash
ssh your-server
cd chess_solver
mkdir build-win && cd build-win
cmake .. -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++
cmake --build . --config Release
# Download chess_engine.exe from build-win/Release/
```

---

## Current Status

- **Linux Binary**: `/bin/chess_engine_linux` (50KB, working)
- **Windows Wrapper**: `/bin/chess_engine.exe` (batch file, basic UCI)
- **Real Windows .exe**: Use one of the options above

The batch wrapper provides basic UCI functionality for testing, but a native compiled .exe is recommended for production use.

---

**Recommended**: Use Option 1 (build locally on Windows) or Option 2 (GitHub Actions) for the fastest result.
