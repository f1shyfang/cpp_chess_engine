# Chess Engine GUI - Windows 10 Application

A Windows 10 desktop application that wraps the chess engine with a graphical user interface.

## Features

- **Visual Chessboard**: 8x8 board with piece graphics and move highlighting
- **UCI Engine Integration**: Communicates with the C++ chess engine via UCI protocol
- **Adjustable Difficulty**: 4 difficulty levels (Easy to Expert)
- **Move History**: Displays all moves in the current game
- **New Game**: Start fresh games anytime
- **User-Friendly Interface**: Clean WinForms UI with status updates

## Prerequisites

- **Windows 10** or later
- **.NET 6.0** or .NET Framework 4.7.2+
- **Visual Studio 2022** (recommended) or any IDE supporting C#/.NET
- **Compiled chess engine binary** (chess_engine.exe)

## Build Instructions

### Option 1: Using Visual Studio 2022

1. **Open Visual Studio 2022**

2. **Open the Project**:
   - File → Open → Folder
   - Navigate to: `windows_app/ChessGUI/`
   - Open the folder

3. **Build the Project**:
   - Build → Build Solution (or Ctrl+Shift+B)
   - Output will be in: `windows_app/ChessGUI/bin/Release/net6.0-windows/`

4. **Add the Engine Binary**:
   - Copy `chess_engine.exe` from `bin/` to the output directory:
     ```
     copy bin\chess_engine.exe windows_app\ChessGUI\bin\Release\net6.0-windows\
     ```

5. **Run the Application**:
   - Debug → Start Without Debugging (or Ctrl+F5)
   - Or double-click `ChessGUI.exe` in the output folder

### Option 2: Using .NET CLI

```bash
# Navigate to project directory
cd windows_app/ChessGUI

# Build Release
dotnet build -c Release

# Copy engine binary to output
copy ..\..\bin\chess_engine.exe bin/Release/net6.0-windows/

# Run the application
dotnet run -c Release
```

### Option 3: Command Line Compilation

```bash
# From windows_app/ChessGUI directory
dotnet publish -c Release -r win-x64 --self-contained false
```

## Project Structure

```
windows_app/
└── ChessGUI/
    ├── ChessGUI.csproj        # Project file
    ├── Program.cs             # Application entry point
    ├── MainForm.cs            # Main window and game logic
    ├── ChessboardControl.cs   # Visual board component
    ├── UCIEngine.cs           # UCI protocol wrapper
    └── ChessPosition.cs       # Chess position/move representation
```

## How to Use

1. **Start a Game**: Click "New Game" to start with the standard starting position
2. **Make Moves**: Click a piece to select it (yellow highlight), then click a destination square to move
3. **Engine Response**: The engine will automatically respond after your move
4. **Adjust Difficulty**: Use the dropdown menu to change engine search depth
5. **View Moves**: All moves are displayed in the move history panel

## Engine Communication

The application communicates with `chess_engine.exe` using the UCI protocol:
- **position** command sets the board state
- **go** command requests the best move
- **bestmove** response provides the engine's move

## Troubleshooting

### "chess_engine.exe not found!"
- Ensure the compiled engine binary is in the same directory as ChessGUI.exe
- Or place it in the application's startup directory

### Application crashes on startup
- Verify .NET 6.0 or .NET Framework 4.7.2+ is installed
- Check that the chess engine executable is compatible (must be compiled for Windows)

### No moves available after clicking squares
- Ensure the engine process started successfully (check status label)
- Try restarting the application

## Building the Chess Engine

If you need to rebuild the chess engine for Windows:

```bash
# From the repository root
mkdir build
cd build
cmake -G "Visual Studio 17 2022" ..
cmake --build . --config Release

# Copy the binary
copy Release\chess_engine.exe ..\windows_app\ChessGUI\bin\Release\net6.0-windows\
```

## Future Enhancements

- [ ] Undo/Redo moves
- [ ] Save/Load games (PGN format)
- [ ] Analyze position with engine evaluation
- [ ] Time controls (blitz, rapid, classical)
- [ ] En passant and castling animations
- [ ] Sound effects
- [ ] Play as Black option
- [ ] Network multiplayer

## License

Same as the chess engine project.

## Notes

- The GUI communicates with the engine in real-time using UCI protocol
- Piece graphics are generated programmatically (simplified representation)
- For production, consider replacing with high-quality piece sprites
- Engine searches are configurable by difficulty level (5-20 plies)
