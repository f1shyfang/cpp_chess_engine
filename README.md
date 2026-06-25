# Chess Engine

A C++17 UCI chess engine using bitboard representation, magic-bitboard sliding-piece attacks, and Lazy-SMP multi-threaded search. Implements the full UCI protocol; drop it into any UCI-compatible chess GUI.

See [UCI_COMPATIBILITY.md](UCI_COMPATIBILITY.md) for the complete protocol reference, engine options, and GUI integration instructions.

## Features

- Bitboard board representation with magic-bitboard sliding attacks and incremental Zobrist hashing
- PVS iterative deepening with aspiration windows, null-move pruning, reverse futility pruning, razoring, ProbCut, singular extensions, LMR, LMP, SEE-based pruning, and quiescence search
- Lockless transposition table (Hyatt XOR validation, depth-preferred + generational replacement)
- Tapered evaluation: PSTs, mobility, bishop pair, passed/doubled/isolated pawns, king safety, rook on open files, knight outposts
- Lazy-SMP root parallelism (Threads option)
- Polyglot opening book (OwnBook / Book File options)
- Pondering and MultiPV
- Chess960 (UCI_Chess960 option)
- Move generator verified against the standard perft suite (all positions exact to tested depth)

## Build

### Linux (GCC/Clang)

```bash
sudo apt install build-essential cmake   # Debian/Ubuntu
cmake -S . -B build && cmake --build build -j
```

Produces: `build/chess_engine`, `build/perft_test`, `build/tactics`, `build/benchmark`

### Windows — MSVC

Open the folder in Visual Studio 2019+ (it detects CMakeLists.txt automatically), or from a Developer Command Prompt:

```cmd
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
```

### Windows — MinGW cross-build from Linux

```bash
sudo apt install mingw-w64 cmake build-essential
chmod +x scripts/cross_build_windows.sh
./scripts/cross_build_windows.sh
```

Produces Windows executables in `build-win/`.

## Run

```bash
./build/chess_engine
```

The engine speaks UCI on stdin/stdout. Type `uci` to verify:

```
uci
id name Chess Engine
id author ...
option name Hash type spin default 16 min 1 max 33554432
...
uciok
```

Then interact normally:

```
position startpos
go depth 8
```

## Tests

```bash
./build/perft_test   # move-generator correctness (all positions must PASS)
./build/tactics      # tactics suite (should report checks 4/4)
```

Expected tactics output:

```
checks 4/4   total 6224343 nodes in <ms>ms   (<nps> nps)
```

Node counts are deterministic; wall-clock time and nps vary by machine.

Sample search times at depth 8: startpos ~157ms / 198k nodes; Kiwipete-like position ~900ms / 846k nodes.

## Helper scripts

The `build/` directory contains wrapper scripts copied there by CMake:

- `build/chess_engine.sh` — POSIX shell launcher (Linux/macOS)
- `build/chess_engine.bat` — Windows batch launcher
- `build/launch_engine.py` — cross-platform Python launcher (auto-detects binary)

`bin/chess_engine.exe.bat` is a Windows batch wrapper in the `bin/` directory; use it on Windows when pointing a GUI to the engine.

## Windows GUI

`windows_app/ChessGUI/` contains a .NET 6 WinForms GUI. To build and run on Windows 10+:

```cmd
cd windows_app\ChessGUI
build.bat
```

The script compiles the engine, builds the GUI, bundles them, and offers to launch. See `windows_app/INSTALLATION_GUIDE.md` for details.

## GUI integration

Any UCI-compatible GUI (Arena, ChessBase, Lichess, PyChess, Scid, etc.) can use this engine. Add it as a UCI engine and point it at `build/chess_engine` (Linux) or the Windows executable. See [UCI_COMPATIBILITY.md](UCI_COMPATIBILITY.md) for GUI-specific setup steps.
