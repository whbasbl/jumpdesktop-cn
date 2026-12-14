# Jump Desktop CN - Build Script
# Builds:
#   1) dist/jumpdesktop_zh.dll  (native x64 Qt5 localization engine, zero runtime deps)
#   2) dist/injector.exe        (x64 suspended launcher & live DLL injector via Windows built-in csc.exe)
param(
    [string]$GxxPath = ""
)

$ErrorActionPreference = "Stop"
$Root = $PSScriptRoot
$DistDir = Join-Path $Root "dist"
New-Item -ItemType Directory -Path $DistDir -Force | Out-Null

# 1. Locate g++
if (-not $GxxPath) {
    $cmd = Get-Command g++ -ErrorAction SilentlyContinue
    if ($cmd) {
        $GxxPath = $cmd.Source
    } else {
        $fallback = @(
            "C:\w64devkit\bin\g++.exe",
            "C:\msys64\mingw64\bin\g++.exe",
            "C:\mingw64\bin\g++.exe"
        )
        foreach ($p in $fallback) {
            if (Test-Path $p) { $GxxPath = $p; break }
        }
    }
}

if (-not $GxxPath -or -not (Test-Path $GxxPath)) {
    Write-Host "[ERROR] g++ not found. Pass -GxxPath <path\to\g++.exe> or install MinGW-w64 / w64devkit." -ForegroundColor Red
    exit 1
}

$dllSrc = Join-Path $Root "src\jumpdesktop_zh.cpp"
$dllOut = Join-Path $DistDir "jumpdesktop_zh.dll"
Write-Host "[1/2] Compiling $dllOut using $GxxPath ..." -ForegroundColor Cyan
& $GxxPath -O2 -std=c++17 -Wall -Wextra -shared -static -static-libgcc -static-libstdc++ -s `
    -o $dllOut $dllSrc -luser32 -lkernel32
if ($LASTEXITCODE -ne 0) {
    Write-Host "[ERROR] Failed to compile jumpdesktop_zh.dll" -ForegroundColor Red
    exit $LASTEXITCODE
}
Write-Host "[OK] Built $dllOut ($((Get-Item $dllOut).Length) bytes)" -ForegroundColor Green

# 2. Compile injector.exe with built-in .NET Framework 64-bit csc.exe
$csc = "C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
if (-not (Test-Path $csc)) {
    Write-Host "[ERROR] Windows .NET Framework x64 csc.exe not found at $csc" -ForegroundColor Red
    exit 1
}

$injSrc = Join-Path $Root "src\injector.cs"
$injOut = Join-Path $DistDir "injector.exe"
Write-Host "[2/2] Compiling $injOut using $csc ..." -ForegroundColor Cyan
& $csc /nologo /optimize+ /platform:x64 /target:exe /out:$injOut $injSrc
if ($LASTEXITCODE -ne 0) {
    Write-Host "[ERROR] Failed to compile injector.exe" -ForegroundColor Red
    exit $LASTEXITCODE
}
Write-Host "[OK] Built $injOut ($((Get-Item $injOut).Length) bytes)" -ForegroundColor Green
