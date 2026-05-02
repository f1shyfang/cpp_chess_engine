@echo off
REM Build script for Chess GUI on Windows

setlocal enabledelayedexpansion

echo ========================================
echo Chess Engine GUI - Build Script
echo ========================================
echo.

REM Check if dotnet is installed
where dotnet >nul 2>nul
if errorlevel 1 (
    echo ERROR: .NET SDK is not installed or not in PATH
    echo Please install .NET 6.0 or later from https://dotnet.microsoft.com/download
    pause
    exit /b 1
)

echo Building chess engine...
cd ..\..\
if not exist build mkdir build
cd build
cmake -G "Visual Studio 17 2022" .. >nul 2>&1
if errorlevel 1 (
    echo ERROR: CMake configuration failed
    pause
    exit /b 1
)

cmake --build . --config Release >nul 2>&1
if errorlevel 1 (
    echo ERROR: Chess engine build failed
    pause
    exit /b 1
)

if not exist ..\bin mkdir ..\bin
copy Release\chess_engine.exe ..\bin\ >nul
echo [OK] Chess engine built: bin\chess_engine.exe
cd ..\windows_app\ChessGUI
echo.

echo Building Chess GUI...
dotnet build -c Release >nul 2>&1
if errorlevel 1 (
    echo ERROR: GUI build failed
    echo Retrying with verbose output...
    dotnet build -c Release
    pause
    exit /b 1
)

REM Copy engine binary to output directory
for /f "tokens=*" %%i in ('dotnet build -c Release --no-build --property TargetFrameworkVersion='' 2^>nul ^| findstr /R "bin"') do (
    set output_dir=%%i
)

REM Try common output paths
if exist "bin\Release\net6.0-windows" (
    copy ..\..\bin\chess_engine.exe bin\Release\net6.0-windows\ >nul
    set output_dir=bin\Release\net6.0-windows
) else if exist "bin\Release\net472" (
    copy ..\..\bin\chess_engine.exe bin\Release\net472\ >nul
    set output_dir=bin\Release\net472
) else (
    for /d %%d in (bin\Release\*) do (
        if exist "%%d\ChessGUI.exe" (
            copy ..\..\bin\chess_engine.exe "%%d\" >nul
            set output_dir=%%d
        )
    )
)

echo [OK] Chess GUI built successfully
echo.

echo ========================================
echo Build Complete!
echo ========================================
echo.
if defined output_dir (
    echo Application ready at: %output_dir%\ChessGUI.exe
    echo.
    set /p run="Run the application now? (Y/N): "
    if /i "!run!"=="Y" (
        cd !output_dir!
        ChessGUI.exe
    )
) else (
    echo Warning: Could not determine output directory
    echo Please run ChessGUI.exe from one of these locations:
    echo  - bin\Release\net6.0-windows\ChessGUI.exe
    echo  - bin\Release\net472\ChessGUI.exe
)

pause
