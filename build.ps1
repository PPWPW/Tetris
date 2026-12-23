param(
    [switch]$Debug,
    [switch]$Run,
    [switch]$Test
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $root

if (-not (Test-Path "build")) {
    New-Item -ItemType Directory -Path "build" | Out-Null
}

$gpp = "D:\mingw64\bin\g++.exe"
if (-not (Test-Path $gpp)) {
    $gpp = "g++"
}

$opt = if ($Debug) { @("-g", "-O0") } else { @("-O2") }
$out = if ($Debug) { "build\Tetris_debug.exe" } else { "build\Tetris.exe" }

$args = @(
    "-std=c++17"
) + $opt + @(
    "-Wall", "-Wextra",
    "-finput-charset=UTF-8", "-fexec-charset=UTF-8",
    "-DUNICODE", "-D_UNICODE",
    "-mwindows", "-municode",
    "src/main.cpp",
    "src/app.cpp",
    "src/renderer.cpp",
    "src/game_state.cpp",
    "src/ai_engine.cpp",
    "src/leaderboard.cpp",
    "src/audio.cpp",
    "-o", $out,
    "-lgdiplus", "-lgdi32", "-luser32", "-lwinmm", "-ldwmapi", "-lshell32", "-lole32"
)

Write-Host "Building $out ..."
& $gpp @args
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host "Build succeeded: $out"

if ($Test) {
    Write-Host "Building and running AI verification test ..."
    & $gpp -std=c++17 -O2 -Wall -Wextra -finput-charset=UTF-8 -fexec-charset=UTF-8 tests/ai_verify.cpp src/ai_engine.cpp src/game_state.cpp -o build\ai_verify.exe
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & .\build\ai_verify.exe
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

if ($Run) {
    Start-Process (Resolve-Path $out)
}
