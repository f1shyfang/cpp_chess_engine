# Chess Engine GUI - Quick Start

## For Windows 10 Users

### Prerequisites (One-time setup)
- [Download .NET 6.0 LTS](https://dotnet.microsoft.com/download/dotnet/6.0)
- Install it (next, next, finish)

### Build & Run (One command)

Navigate to the project folder in Command Prompt:
```cmd
cd path\to\chess_solver\windows_app\ChessGUI
build.bat
```

That's it! The build script will:
1. ✅ Compile the chess engine
2. ✅ Build the GUI
3. ✅ Bundle them together
4. ✅ Ask if you want to run it

### First Game

1. Click **"New Game"** to start
2. Click a white piece to select it (yellow highlight)
3. Click a square to move there
4. Engine responds automatically
5. Repeat!

### Adjust Difficulty
- **Easy**: Engine thinks for ~2-5 seconds
- **Medium**: Engine thinks for ~5-10 seconds
- **Hard**: Engine thinks for ~15-30 seconds
- **Expert**: Engine thinks for ~30+ seconds

### Troubleshooting

| Problem | Solution |
|---------|----------|
| "dotnet not found" | Install .NET 6.0 and restart Command Prompt |
| "chess_engine.exe not found" | Run build.bat again from the correct folder |
| Application crashes | Try running Command Prompt as Administrator |

## File Locations After Build

After successful build, the game is here:
```
windows_app/ChessGUI/bin/Release/net6.0-windows/ChessGUI.exe
```

Create a desktop shortcut to it for easy access!

## Full Documentation

- **Installation Guide**: `windows_app/INSTALLATION_GUIDE.md`
- **README**: `windows_app/README.md`
- **Implementation Details**: `windows_app/IMPLEMENTATION_SUMMARY.md`
