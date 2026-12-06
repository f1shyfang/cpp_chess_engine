# Chess Solver

> **Correct first, fast second. Then both.**
> A C++17 UCI chess engine built on bitboards, magic-bitboard sliding attacks, incremental Zobrist hashing and a Lazy-SMP parallel search — wired to the full UCI protocol so it drops into any chess GUI with no glue code.

[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square)](https://en.cppreference.com/w/cpp/17)
[![CMake](https://img.shields.io/badge/CMake-3.10%2B-064F8C?style=flat-square)](CMakeLists.txt)
[![Protocol](https://img.shields.io/badge/Protocol-UCI-FF5A29?style=flat-square)](UCI_COMPATIBILITY.md)
[![Perft](https://img.shields.io/badge/Perft-All%20positions%20exact-brightgreen?style=flat-square)](#testing)
[![Tests](https://img.shields.io/badge/Tests-Passing-brightgreen?style=flat-square)](#testing)
[![Platforms](https://img.shields.io/badge/Platforms-Linux%20%7C%20Windows-black?style=flat-square)](.github/workflows/build-windows.yml)

---

## Demo & Visual Preview

The engine is a stdin/stdout UCI process, so the "demo" is a GUI or a shell:

```text
$ ./build/chess_engine
uci
id name Chess Engine
id author Chess Solver Project
option name Hash type spin default 16 min 1 max 33554432
option name Threads type spin default 1 min 1 max 512
...
uciok
position startpos moves e2e4 e7e5 g1f3
go depth 8
info depth 7 seldepth 19 multipv 1 score cp -11 nodes 106449 nps 1716919 time 62 hashfull 4 pv b8c6 b1c3 g8f6 f1b5 f8b4 b5c6 d7c6
info depth 8 seldepth 19 multipv 1 score cp -12 nodes 267499 nps 1573523 time 170 hashfull 23 pv b8c6 b1c3 f8b4 f1b5 g8f6 d1e2 d8e7 e1g1
bestmove b8c6
```

<sub><b>▶ Every search line is reproducible: node counts are deterministic, only wall-clock time and NPS move between machines.</b></sub>

---

## The Vision

Most hobby engines fail in the same place: the move generator is *almost* right, castling and en-passant edge cases hide illegal moves, and every later optimisation is built on a shaky base. Correctness bugs then surface as silent eval noise instead of crashes.

**Chess Solver** takes the opposite order:

1. **Provably correct move generation:** castling rights, en passant (including discovered-check legality) and all four under-promotions are implemented, and the generator reproduces the standard perft node counts exactly on all six reference positions. Zobrist hashing is cross-checked against full rebuilds over millions of nodes.
2. **A search worth running:** PVS iterative deepening with aspiration windows, null move, reverse futility, razoring, ProbCut, singular extensions, LMR/LMP, SEE pruning, capture history and quiescence — plus a lockless Hyatt-XOR transposition table and a tapered evaluation.
3. **Zero-friction integration:** one `chess_core` library, one executable, one protocol. Point Arena, ChessBase, PyChess, Scid or the bundled WinForms GUI at the binary and play — including Chess960 and a Polyglot opening book.

---

## Architecture

```mermaid
flowchart TD
    subgraph Client ["Client / Frontend"]
        GUI["chess GUI or shell<br/>UCI over stdin/stdout"]
        WIN["windows_app/ChessGUI<br/>.NET WinForms GUI"]
    end

    subgraph Core ["Core Runtime — chess_core static library"]
        MAIN["src/main.cpp<br/>Bitboards::init + UCI::run"]
        UCI["src/uci.cpp<br/>protocol loop, worker thread"]
        OPT["src/uci_options.cpp<br/>option registry + effects"]
        TM["src/time_manager.cpp<br/>clock budget, infinite search"]
        SE["src/search_engine.cpp<br/>iterative deepening, info/bestmove"]
        SRCH["src/search.cpp<br/>negamax, quiescence, TT, Lazy-SMP"]
        EVAL["src/evaluation.cpp<br/>tapered eval, PSTs, king safety"]
        POS["src/position.cpp<br/>FEN, movegen, make/unmake"]
        BB["src/bitboard.cpp<br/>magic attacks, Zobrist"]
        BOOK["src/book.cpp<br/>Polyglot probe"]
    end

    subgraph External ["External inputs"]
        PG["Polyglot .bin book"]
    end

    GUI -->|"position / go / stop"| UCI
    WIN -->|"position / go / stop"| UCI
    MAIN --> UCI
    UCI --> OPT
    UCI --> TM
    UCI --> SE
    SE --> SRCH
    SE --> BOOK
    SRCH --> EVAL
    SRCH --> POS
    POS --> BB
    BOOK -->|key lookup| PG
    SE -->|"info / bestmove"| GUI
```

**Layer contract.** `UCI` owns the `Position`, the `UciOptions` and the worker thread; it never searches. `SearchEngine` owns `Search` + `OpeningBook`, drives iterative deepening and formats `info`/`bestmove` lines. `Search` owns pruning and the transposition table and only talks to `Position`. `Position` owns board state and answers move generation and make/unmake. That separation is what keeps the perft test and the search benchmark able to link the same library as the engine.

---

## Repository layout

```text
src/
  main.cpp            entry point: init magic bitboards, run UCI loop
  bitboard.{h,cpp}    attacks, magic tables, Zobrist keys
  position.{h,cpp}    FEN, legal movegen, incremental make/unmake, Chess960
  evaluation.{h,cpp}  tapered evaluation
  search.{h,cpp}      negamax, quiescence, TT, move ordering, Lazy-SMP
  search_engine.{h,cpp}  iterative deepening, aspiration windows, multipv, book probe
  book.{h,cpp}        Polyglot opening book reader
  time_manager.{h,cpp}   clock allocation, infinite/ponder detection
  uci_options.{h,cpp}    UCI option registry and side-effect dispatch
  uci.{h,cpp}         protocol parsing, worker-thread lifecycle
tests/
  perft.cpp           perft suite (movegen correctness)
  makemove.cpp        make/unmake + Zobrist restoration + Chess960 castling
  tactics.cpp         tactical suite with deterministic node counts
  benchmark.cpp       movegen and search throughput
windows_app/ChessGUI/ .NET 6 WinForms GUI that drives the engine over UCI
```

---

## Build

Every target links one static library, `chess_core`, so a new source file means one edit in `CMakeLists.txt`.

### Linux (GCC/Clang)

```bash
sudo apt install build-essential cmake   # Debian/Ubuntu
cmake -S . -B build && cmake --build build -j
```

Produces `build/chess_engine`, `build/perft_test`, `build/makemove`, `build/tactics`, `build/benchmark`.

### Windows — MSVC

Open the folder in Visual Studio 2019+ (it detects `CMakeLists.txt`), or from a Developer Command Prompt:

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

Produces a static Windows executable in `build-win/`.

---

## Run

```bash
./build/chess_engine
```

Then talk UCI:

```text
uci
position startpos
go depth 8
```

Helper launchers live in `bin/` and are copied into `build/` by CMake: `chess_engine.sh` (POSIX), `chess_engine.bat` (Windows), `launch_engine.py` (cross-platform, auto-detects the binary).

---

## Testing

```bash
./build/perft_test    # move-generator correctness — must print ALL PERFT TESTS PASSED
./build/makemove      # make/unmake, Zobrist and FEN restoration, Chess960 castling
./build/tactics       # tactics suite — must print checks 4/4
./build/benchmark     # movegen and search throughput
```

Current state on this machine: perft exact on all six reference positions, makemove `[PASS]`, tactics `checks 4/4` at roughly 0.9–1.1M nps over the suite. Node counts are deterministic; time and NPS are not.

The move generator is additionally cross-checked against incremental Zobrist hashing — incremental keys must match a full rebuild at every node.

---

## Playing with a GUI

Add the binary as a UCI engine in Arena, ChessBase, PyChess, Scid, Lichess or any other UCI host:

- Linux: `build/chess_engine`
- Windows: the MSVC/MinGW `chess_engine.exe`

Supported options: `Hash`, `Threads`, `MultiPV`, `Ponder`, `UCI_AnalyseMode`, `UCI_Chess960`, `Move Overhead`, `Clear Hash`, `OwnBook`, `Book File`, `FutilityMargin`, `FutilityHistory`, `QSSeePruneDepth`.

A self-contained Windows GUI ships in `windows_app/ChessGUI/`:

```cmd
cd windows_app\ChessGUI
build.bat
```

See [UCI_COMPATIBILITY.md](UCI_COMPATIBILITY.md) for the full protocol reference, per-option semantics, perft verification table and GUI-specific setup steps.
