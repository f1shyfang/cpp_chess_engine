# Build script for Chess GUI on Windows (PowerShell version)

param(
    [switch]$Run = $false
)

Write-Host "========================================" -ForegroundColor Cyan
Write-Host "Chess Engine GUI - Build Script" -ForegroundColor Cyan
Write-Host "========================================" -ForegroundColor Cyan
Write-Host ""

# Check if dotnet is available
try {
    $dotnetVersion = dotnet --version
    Write-Host "[OK] .NET SDK found: $dotnetVersion" -ForegroundColor Green
} catch {
    Write-Host "[ERROR] .NET SDK is not installed or not in PATH" -ForegroundColor Red
    Write-Host "Please install .NET 6.0 or later from https://dotnet.microsoft.com/download"
    exit 1
}

Write-Host ""
Write-Host "Building chess engine..." -ForegroundColor Yellow

# Build chess engine
Push-Location ..\..\
if (-not (Test-Path "build")) {
    New-Item -ItemType Directory -Path "build" -Force | Out-Null
}

Push-Location build
cmake -G "Visual Studio 17 2022" .. | Out-Null
if ($LASTEXITCODE -ne 0) {
    Write-Host "[ERROR] CMake configuration failed" -ForegroundColor Red
    Pop-Location
    exit 1
}

cmake --build . --config Release | Out-Null
if ($LASTEXITCODE -ne 0) {
    Write-Host "[ERROR] Chess engine build failed" -ForegroundColor Red
    Pop-Location
    exit 1
}

if (-not (Test-Path "..\bin")) {
    New-Item -ItemType Directory -Path "..\bin" -Force | Out-Null
}

Copy-Item "Release\chess_engine.exe" "..\bin\" -Force | Out-Null
Write-Host "[OK] Chess engine built: bin\chess_engine.exe" -ForegroundColor Green

Pop-Location
Pop-Location
Push-Location "windows_app\ChessGUI"

Write-Host ""
Write-Host "Building Chess GUI..." -ForegroundColor Yellow

# Build GUI
dotnet build -c Release | Out-Null
if ($LASTEXITCODE -ne 0) {
    Write-Host "[ERROR] GUI build failed" -ForegroundColor Red
    Write-Host "Retrying with verbose output..."
    dotnet build -c Release
    exit 1
}

# Copy engine to output directory
$outputDir = $null

if (Test-Path "bin\Release\net6.0-windows") {
    Copy-Item "..\..\bin\chess_engine.exe" "bin\Release\net6.0-windows\" -Force | Out-Null
    $outputDir = "bin\Release\net6.0-windows"
} elseif (Test-Path "bin\Release\net472") {
    Copy-Item "..\..\bin\chess_engine.exe" "bin\Release\net472\" -Force | Out-Null
    $outputDir = "bin\Release\net472"
} else {
    # Find the first output directory with ChessGUI.exe
    Get-ChildItem -Path "bin\Release" -Directory -Recurse | ForEach-Object {
        if (Test-Path "$($_.FullName)\ChessGUI.exe") {
            Copy-Item "..\..\bin\chess_engine.exe" "$($_.FullName)\" -Force | Out-Null
            $outputDir = $_.FullName
        }
    }
}

Write-Host "[OK] Chess GUI built successfully" -ForegroundColor Green
Write-Host ""
Write-Host "========================================" -ForegroundColor Cyan
Write-Host "Build Complete!" -ForegroundColor Cyan
Write-Host "========================================" -ForegroundColor Cyan
Write-Host ""

if ($null -ne $outputDir) {
    Write-Host "Application ready at: $outputDir\ChessGUI.exe" -ForegroundColor Green
    Write-Host ""
    
    if ($Run) {
        Write-Host "Starting application..." -ForegroundColor Yellow
        & "$outputDir\ChessGUI.exe"
    } else {
        $response = Read-Host "Run the application now? (Y/N)"
        if ($response -eq "Y" -or $response -eq "y") {
            Write-Host "Starting application..." -ForegroundColor Yellow
            & "$outputDir\ChessGUI.exe"
        }
    }
} else {
    Write-Host "Warning: Could not determine output directory" -ForegroundColor Yellow
    Write-Host "Please run ChessGUI.exe from one of these locations:"
    Write-Host "  - bin\Release\net6.0-windows\ChessGUI.exe"
    Write-Host "  - bin\Release\net472\ChessGUI.exe"
}

Pop-Location
