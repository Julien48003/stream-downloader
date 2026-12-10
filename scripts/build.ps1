<#
.SYNOPSIS
    Builds Stream Downloader in Release, runs the tests and deploys Qt locally.

.DESCRIPTION
    Requirements: Visual Studio 2022 (C++ x64 tools), CMake 3.24+, Qt 6.5+
    (MSVC 2022 x64). The Qt location can be supplied with -QtDir.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\build.ps1
    powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -QtDir C:\Qt\6.8.3\msvc2022_64 -Clean
#>
[CmdletBinding()]
param(
    [string]$QtDir = "C:\Qt\6.8.3\msvc2022_64",
    [string]$BuildDir = "build",
    [ValidateSet("Release", "Debug", "RelWithDebInfo")]
    [string]$Configuration = "Release",
    [switch]$Clean,
    [switch]$SkipTests
)

$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot
Set-Location $repoRoot

function Find-CMake {
    $fromPath = Get-Command cmake -ErrorAction SilentlyContinue
    if ($fromPath) { return $fromPath.Source }
    $pythonCmake = Join-Path $env:APPDATA "Python\Python314\Scripts\cmake.exe"
    if (Test-Path $pythonCmake) { return $pythonCmake }
    $vsCmake = "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    if (Test-Path $vsCmake) { return $vsCmake }
    throw "CMake was not found. Install CMake 3.24 or newer."
}

if (-not (Test-Path (Join-Path $QtDir "lib\cmake\Qt6\Qt6Config.cmake"))) {
    throw "Qt 6 MSVC 2022 x64 was not found in $QtDir. Use -QtDir to specify the correct folder."
}

$cmake = Find-CMake
$buildPath = Join-Path $repoRoot $BuildDir

if ($Clean -and (Test-Path $buildPath)) {
    Remove-Item $buildPath -Recurse -Force
}

if (-not (Test-Path (Join-Path $buildPath "CMakeCache.txt"))) {
    Write-Host "Configuring the build..." -ForegroundColor Cyan
    & $cmake -S . -B $buildPath -G "Visual Studio 17 2022" -A x64 `
        "-DCMAKE_PREFIX_PATH=$($QtDir -replace '\\','/')"
    if ($LASTEXITCODE -ne 0) { throw "CMake configuration failed." }
}

Write-Host "Building $Configuration..." -ForegroundColor Cyan
& $cmake --build $buildPath --config $Configuration --parallel 8
if ($LASTEXITCODE -ne 0) { throw "The build failed." }

if (-not $SkipTests) {
    Write-Host "Running tests..." -ForegroundColor Cyan
    $ctest = Join-Path (Split-Path $cmake) "ctest.exe"
    if (-not (Test-Path $ctest)) {
        $ctestCommand = Get-Command ctest -ErrorAction SilentlyContinue
        if (-not $ctestCommand) { throw "CTest was not found." }
        $ctest = $ctestCommand.Source
    }
    & $ctest --test-dir $buildPath -C $Configuration --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw "At least one test failed." }
}

$exe = Join-Path $buildPath "bin\$Configuration\StreamDownloader.exe"
if (-not (Test-Path $exe)) {
    throw "The compiled executable was not found: $exe"
}

$windeployqt = Join-Path $QtDir "bin\windeployqt.exe"
if (Test-Path $windeployqt) {
    Write-Host "Deploying Qt libraries..." -ForegroundColor Cyan
    $deploy = Start-Process -FilePath $windeployqt `
        -ArgumentList @("--release", "--no-system-d3d-compiler", "--no-opengl-sw", "--no-translations", "`"$exe`"") `
        -Wait -NoNewWindow -PassThru
    if ($deploy.ExitCode -ne 0) { throw "windeployqt failed (code $($deploy.ExitCode))." }
}

# The application is English-only; do not keep Qt translation catalogs from a
# previous deployment.
$translationDirectory = Join-Path (Split-Path $exe) "translations"
if (Test-Path $translationDirectory) {
    Remove-Item $translationDirectory -Recurse -Force
}

# windeployqt needs VCINSTALLDIR to copy the MSVC runtime. Copy it explicitly
# from the Visual Studio redistributable files instead.
$crtRoots = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Redist\MSVC" `
    -Directory -ErrorAction SilentlyContinue | Sort-Object Name -Descending
foreach ($crtRoot in $crtRoots) {
    $crt = Join-Path $crtRoot.FullName "x64\Microsoft.VC143.CRT"
    if (Test-Path $crt) {
        Copy-Item (Join-Path $crt "*.dll") (Split-Path $exe) -Force
        break
    }
}

Write-Host ""
Write-Host "Build completed." -ForegroundColor Green
Write-Host "Executable: $exe"
