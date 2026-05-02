# Chess Engine GUI - Installation & Setup Guide

## Quick Start (For Windows 10)

### Step 1: Install .NET 6.0

1. Visit: https://dotnet.microsoft.com/download/dotnet
2. Download **.NET 6.0** (LTS version recommended)
3. Run the installer and follow the prompts
4. Verify installation:
   ```
   dotnet --version
   ```

### Step 2: Build the Application

**Option A: Using Batch Script (Simplest)**

1. Open File Explorer
2. Navigate to: `chess_solver/windows_app/ChessGUI/`
3. Right-click `build.bat` and select "Run as administrator"
4. Wait for the build to complete
5. When prompted, enter `Y` to run the application

**Option B: Using PowerShell**

1. Right-click on PowerShell and select "Run as Administrator"
2. Navigate to the project:
   ```powershell
   cd C:\path\to\chess_solver\windows_app\ChessGUI
   ```
3. Run the build script:
   ```powershell
   Set-ExecutionPolicy -ExecutionPolicy RemoteSigned -Scope Process
   .\build.ps1 -Run
   ```

**Option C: Manual Build with Commands**

1. Open Command Prompt (cmd.exe)
2. Navigate to the project:
   ```cmd
   cd C:\path\to\chess_solver\windows_app\ChessGUI
   ```
3. Build the project:
   ```cmd
   dotnet build -c Release
   ```
4. Copy the engine binary:
   ```cmd
   xcopy ..\..\bin\chess_engine.exe bin\Release\net6.0-windows\ /Y
   ```
5. Run the application:
   ```cmd
   bin\Release\net6.0-windows\ChessGUI.exe
   ```

### Step 3: Launch the Game

Once built, you can run the application by:
- Double-clicking: `windows_app/ChessGUI/bin/Release/net6.0-windows/ChessGUI.exe`
- Or running the command: `dotnet run -c Release` (from the project directory)

---

## System Requirements

| Component | Requirement |
|-----------|-------------|
| **OS** | Windows 10 or later (64-bit) |
| **.NET** | 6.0 LTS or .NET Framework 4.7.2+ |
| **RAM** | 512 MB minimum |
| **Disk Space** | ~100 MB for installation |
| **Processor** | Any modern processor (SSE2 support recommended) |

---

## Detailed Installation Instructions

### Install CMake (For Engine Rebuilds)

If you need to rebuild the chess engine:

1. Download from: https://cmake.org/download/
2. Install version 3.10 or later
3. Add to PATH during installation (recommended)

### Install Visual Studio Build Tools (Optional but Recommended)

For building the chess engine with Visual Studio:

1. Download: https://visualstudio.microsoft.com/downloads/
2. Choose "Visual Studio Community" (free)
3. Select "Desktop development with C++" workload
4. Install

---

## Troubleshooting

### Problem: ".NET SDK is not installed"

**Solution:**
1. Download .NET 6.0 from https://dotnet.microsoft.com/download
2. Run the installer
3. Restart your command prompt/PowerShell
4. Verify: `dotnet --version`

### Problem: "chess_engine.exe not found!"

**Solution:**
1. Ensure the engine binary is in the correct location
2. Run the build script again - it rebuilds both engine and GUI
3. Manually copy: `bin\chess_engine.exe` → `windows_app/ChessGUI/bin/Release/net6.0-windows/`

### Problem: Application starts but crashes immediately

**Possible causes:**
- Wrong .NET version installed
- Engine binary is missing or corrupted
- Path issues

**Solution:**
1. Verify .NET version: `dotnet --version` (should be 6.0+)
2. Verify engine binary exists and is executable
3. Run from command prompt to see error messages:
   ```cmd
   cd windows_app\ChessGUI\bin\Release\net6.0-windows
   ChessGUI.exe
   ```

### Problem: "Engine is thinking..." but no response

**Possible causes:**
- Engine process didn't start
- Engine binary incompatible with system
- Engine path incorrect

**Solution:**
1. Try manual engine test:
   ```cmd
   cd bin
   chess_engine.exe
   uci
   quit
   ```
   (Should print engine info)

2. If that fails, rebuild the engine:
   ```cmd
   mkdir build
   cd build
   cmake -G "Visual Studio 17 2022" ..
   cmake --build . --config Release
   ```

---

## Building from Source

### Complete Build Process

```batch
REM Build everything from scratch
cd chess_solver

REM Create build directory
mkdir build
cd build

REM Configure with CMake
cmake -G "Visual Studio 17 2022" ..

REM Build the engine
cmake --build . --config Release

REM Copy engine binary
copy Release\chess_engine.exe ..\bin\

REM Go to GUI directory
cd ..\windows_app\ChessGUI

REM Build the GUI
dotnet build -c Release

REM Copy engine to GUI output
xcopy ..\..\bin\chess_engine.exe bin\Release\net6.0-windows\ /Y

REM Run the application
bin\Release\net6.0-windows\ChessGUI.exe
```

---

## Creating a Desktop Shortcut

1. Build the application first (see above)
2. Right-click on desktop → New → Shortcut
3. For location, enter:
   ```
   C:\path\to\chess_solver\windows_app\ChessGUI\bin\Release\net6.0-windows\ChessGUI.exe
   ```
4. Click Next
5. Name it: `Chess Engine`
6. Click Finish

Optional: Right-click shortcut → Properties → Change Icon to customize the icon.

---

## Performance Tips

- **Close background apps**: Other applications compete for CPU
- **Higher difficulty takes longer**: Expert level may take 10-30 seconds per move
- **Reduce search depth**: Use "Easy" or "Medium" for faster gameplay
- **SSD recommended**: Faster disk I/O for application startup

---

## Advanced Configuration

### Custom Engine Path

If you want to use a different chess engine:

1. Open `ChessGUI/MainForm.cs`
2. Find this line:
   ```csharp
   string enginePath = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "chess_engine.exe");
   ```
3. Modify to your engine path (must be UCI compatible)
4. Rebuild the application

### Modify Difficulty Levels

Edit `ChessGUI/MainForm.cs` in the `GetDifficultyDepth()` method:

```csharp
private int GetDifficultyDepth()
{
    return _difficultyCombo.SelectedIndex switch
    {
        0 => 5,   // Easy - modify here
        1 => 10,  // Medium - modify here
        2 => 15,  // Hard - modify here
        3 => 20,  // Expert - modify here
        _ => 10
    };
}
```

---

## Next Steps

Once installed and running:

1. **Start a Game**: Click "New Game"
2. **Play**: Click pieces to select, then destination to move
3. **Adjust Difficulty**: Use dropdown to change engine strength
4. **Undo**: Not yet implemented (see future enhancements)

---

## Getting Help

If you encounter issues:

1. Check the troubleshooting section above
2. Verify all prerequisites are installed
3. Rebuild the entire project from scratch
4. Check application logs (if any error dialogs appear)

---

## Future Improvements

Planned features:
- [ ] Save/Load games
- [ ] Game analysis
- [ ] Time controls
- [ ] Undo/Redo
- [ ] Sound effects
- [ ] Better piece graphics
- [ ] Play as Black
- [ ] Multiplayer (network)

