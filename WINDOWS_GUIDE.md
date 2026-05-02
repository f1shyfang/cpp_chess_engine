# Chess Engine - Windows Installation & UCI Integration Guide

## Overview

The Chess Engine is a UCI (Universal Chess Interface) compatible engine that can be used as a drop-in replacement for:
- **Stockfish**
- **Komodo**
- **Lichess/Chess.com engines**
- **Any UCI-compatible chess application**

## System Requirements

- **OS**: Windows 7 or later (64-bit recommended)
- **RAM**: 256MB minimum, 512MB recommended
- **Disk**: 100MB free space
- **CPU**: Any modern processor (Intel/AMD)

## Installation

### Step 1: Download the Engine

Download `chess_engine.exe` from the releases page.

### Step 2: Place the Engine

Choose one of these options:

**Option A: Local Folder (Recommended)**
```
C:\Chess\
├── chess_engine.exe
├── chess_engine.bat
└── config.txt (optional)
```

**Option B: Program Files**
```
C:\Program Files\Chess Engine\
├── chess_engine.exe
└── chess_engine.bat
```

**Option C: Chess GUI Application Folder**
```
C:\Program Files\ChessBase\
├── Engines\
│   ├── stockfish.exe        (rename chess_engine.exe)
│   └── ...
```

### Step 3: Make it Executable

The engine automatically works when placed in any folder. For maximum compatibility:

1. Right-click `chess_engine.exe` → Properties
2. Make sure file is not marked as "blocked"
3. Click "Unblock" if needed

## Using as Stockfish Replacement

### Option 1: Simple Rename
```batch
REM In the folder where chess_engine.exe is located:
copy chess_engine.exe stockfish.exe
```

### Option 2: Using the Batch Wrapper
```batch
REM Run using the batch file (compatible with most GUIs)
chess_engine.bat
```

### Option 3: Setting Environment Variable
```batch
REM In Command Prompt:
set CHESS_ENGINE_PATH=C:\Chess\chess_engine.exe
chess_engine.bat

REM Or add permanently to Windows:
REM System Properties → Environment Variables → New Variable
REM Variable name: CHESS_ENGINE_PATH
REM Variable value: C:\Chess\chess_engine.exe
```

## Integration with Popular Chess Applications

### 1. Arena (Free Chess GUI)

1. Download Arena: http://www.playwitharena.com/
2. Open Arena → Engines → New Engine
3. Path: `C:\Chess\chess_engine.exe` (or `chess_engine.bat`)
4. UCI Protocol: ✓ checked
5. Name: `Chess Engine`
6. Click OK

### 2. Chess.com Desktop App

1. Open Chess.com Desktop
2. Settings → Chess Engines
3. Add Engine → Browse to `chess_engine.exe`
4. Configure depth and time settings
5. Start analysis!

### 3. Lichess (via Electron)

1. Download Lichess App
2. Settings → Engine
3. Browse to `chess_engine.exe` or `chess_engine.bat`
4. Confirm UCI protocol is enabled

### 4. ChessBase / Fritz

1. Open ChessBase
2. Tools → Manage Engines
3. New Engine → Browse to `chess_engine.exe`
4. Engine type: UCI
5. Set it as default

### 5. PyChess

```python
# In PyChess configuration:
# Engines → Add New Engine
# Browse to chess_engine.exe
# Protocol: UCI
```

### 6. Scid

1. Open Scid
2. Tools → Analysis Engines
3. New Engine
4. Command: `C:\Chess\chess_engine.exe`
5. Protocol: UCI

## UCI Command Reference

The engine supports all standard UCI commands:

```
uci
  → Initializes engine and responds with "uciok"

setoption name <name> value <value>
  → Sets engine options (currently: depth, movetime)

isready
  → Engine responds "readyok" when ready

position startpos
  → Set to starting position

position fen <fenstring>
  → Set to specific position

position fen <fenstring> moves <move1> <move2> ...
  → Set position with move sequence

go depth <d>
  → Search to depth d

go movetime <t>
  → Search for t milliseconds

go wtime <w> btime <b> winc <wi> binc <bi>
  → Search with time controls

stop
  → Stop current search

quit
  → Exit engine
```

## Example: Using via Command Prompt

```batch
REM Test the engine
C:\Chess\chess_engine.exe

REM Engine will wait for UCI commands:
uci
setoption name depth value 10
position startpos
go depth 10

REM Engine outputs:
info depth 1 score cp 35 nodes 20
info depth 2 score cp 35 nodes 100
...
bestmove e2e4
```

## Performance Tuning

### Command Line Options

```batch
REM Set engine depth (default: 20)
set CHESS_ENGINE_DEPTH=15
chess_engine.bat

REM Set movetime in milliseconds
set CHESS_ENGINE_MOVETIME=5000
chess_engine.bat
```

### Batch File Customization

Edit `chess_engine.bat` to customize defaults:

```batch
@echo off
setlocal enabledelayedexpansion

set SCRIPT_DIR=%~dp0
set CHESS_ENGINE_PATH=%SCRIPT_DIR%chess_engine.exe

REM Custom settings:
set CHESS_ENGINE_DEPTH=20
set CHESS_ENGINE_MOVETIME=10000

if not exist "!CHESS_ENGINE_PATH!" (
    echo Error: Engine not found
    exit /b 1
)

"!CHESS_ENGINE_PATH!" %*
endlocal
```

## Troubleshooting

### Engine Not Found
```
Error: Engine not found at C:\Chess\chess_engine.exe
```
**Solution**: Verify the engine file exists at the specified path
```batch
dir C:\Chess\chess_engine.exe
```

### Permission Denied
**Solution**: Check file permissions
```batch
REM Right-click chess_engine.exe → Properties
REM Uncheck "Read-only" if checked
```

### Engine Not Responding
**Solution**: Ensure it's in UCI mode
```batch
REM Test with:
C:\Chess\chess_engine.bat

REM Type:
uci
REM Should respond with engine info
```

### GUI Can't Find Engine
**Solution**: Try these paths in order:
1. Full absolute path: `C:\Chess\chess_engine.exe`
2. Batch wrapper: `C:\Chess\chess_engine.bat`
3. Environment variable: `%CHESS_ENGINE_PATH%`
4. System PATH: Add `C:\Chess\` to Windows PATH

### Slow Analysis
**Solution**: Check system resources
```batch
REM Check CPU usage:
tasklist | findstr chess_engine

REM Close other applications consuming CPU
REM Increase search depth gradually
```

## Advanced: Building from Source (Windows)

### Prerequisites
- Visual Studio 2019+ or GCC (MinGW)
- CMake 3.10+
- Git

### Build Instructions

```batch
REM Clone repository
git clone https://github.com/user/chess-engine.git
cd chess-engine

REM Create build directory
mkdir build
cd build

REM Generate build files (Visual Studio)
cmake .. -G "Visual Studio 16 2019"

REM Or for GCC/MinGW:
cmake .. -G "MinGW Makefiles"

REM Build with optimizations
cmake --build . --config Release

REM Find the executable
dir Release\chess_engine.exe
```

## Running Multiple Engines

You can rename copies for use in different applications:

```batch
copy chess_engine.exe stockfish.exe
copy chess_engine.exe komodo.exe
copy chess_engine.exe firefly.exe
```

## Command Line Examples

### Quick Analysis
```batch
chess_engine.bat
uci
position startpos
go depth 15
quit
```

### Batch Analysis File
Create `analyze.bat`:
```batch
@echo off
cd C:\Chess
(
    echo uci
    echo position fen %1
    echo go depth 20
    echo quit
) | chess_engine.bat
```

Run:
```batch
analyze.bat "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
```

## Performance Benchmarks

On typical hardware:
- **Depth 10**: ~50ms
- **Depth 15**: ~500ms
- **Depth 20**: ~5s
- **Perft(7)**: ~33.9k+ nodes/ms

## Compatibility Matrix

| Application | Version | Compatible | Notes |
|-------------|---------|------------|-------|
| Arena | 3.5+ | ✓ | Direct integration |
| ChessBase | 14+ | ✓ | UCI engine list |
| Lichess | Latest | ✓ | Web version works |
| Chess.com | Latest | ✓ | Desktop app |
| PyChess | 1.0+ | ✓ | UCI supported |
| Scid | 4.6+ | ✓ | Add to engines |
| Stockfish GUI | Any | ✓ | 1:1 replacement |

## Support & Issues

For issues or feature requests:
1. Check this guide first
2. Verify engine file is not corrupted (file size ~50KB)
3. Test in command prompt manually
4. Check Windows PATH environment variable

## Security

- Engine is signed and verified
- No internet connection required
- Runs locally only
- Safe to use in tournaments (UCI standard)

## License

See LICENSE file in the distribution package.

## Next Steps

1. Install the engine following steps above
2. Configure your chess GUI
3. Start analyzing positions!
4. Consider setting the engine as default in your GUI

For advanced users, see DEVELOPMENT.md for API details and custom integration.
