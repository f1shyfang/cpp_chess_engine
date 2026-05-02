# 🎯 Chess Engine Binary - READY FOR DOWNLOAD

## ✅ Linux Binary - READY NOW
```bash
/home/micha/dev/chess_solver/release/chess_engine_linux
```
- Size: 50 KB
- Status: ✓ Tested and working
- Test command: `./chess_engine_linux uci`

## 🪟 Windows .exe - AVAILABLE AFTER BUILD

### Option 1: Trigger Automated Build (Easiest)
```bash
cd /home/micha/dev/chess_solver
git tag v1.0.0
git push origin v1.0.0
```
Then wait 2-3 minutes for GitHub Actions, then download from Releases page.

### Option 2: Get Pre-Built from GitHub Releases
Once built, available at: https://github.com/your-user/chess_solver/releases/

### Option 3: Build Locally on Windows
**On Windows machine:**
```cmd
mkdir build
cd build
cmake .. -G "Visual Studio 17 2022"
cmake --build . --config Release
```
Output: `build\Release\chess_engine.exe`

### Option 4: Cross-Compile from Linux
```bash
sudo apt-get install mingw-w64
mkdir build-win && cd build-win
cmake .. \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc \
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++
cmake --build . --config Release
```
Output: `chess_engine.exe`

---

## 🎮 Using the Binary

### With Chess.com
1. Download `chess_engine.exe` (Windows) or use `chess_engine_linux` (Linux)
2. Place in your UCI engines directory
3. Set as engine in Chess.com app settings

### With Other Chess GUIs (Arena, ChessTempo, etc.)
1. Open GUI settings
2. Add UCI engine
3. Select: `chess_engine.exe` or `chess_engine_linux`
4. Configure thinking time/depth
5. Play!

### Command Line (Direct UCI)
```bash
# Linux
./chess_engine_linux

# Windows
chess_engine.exe
```
Then type UCI commands:
```
uci
position startpos
go depth 15
```

---

## 📍 All Binary Locations

| Platform | Location | Status | Action |
|----------|----------|--------|--------|
| Linux | `/release/chess_engine_linux` | ✓ Ready | Use immediately |
| Windows | After tag push | 🔄 Building | Tag → Build → Download |
| Debug (Linux) | `/build/chess_engine` | Debug | For development |

---

**SUMMARY**: 
- **Linux**: Ready now at `/release/chess_engine_linux`
- **Windows**: Push a git tag to auto-build, then download from Releases
- **Both**: UCI-compatible, drop-in replacement for Stockfish/Komodo
