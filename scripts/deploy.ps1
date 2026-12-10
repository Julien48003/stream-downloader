<#
.SYNOPSIS
    Prepares the release/ folder with the portable application and dependencies.

.DESCRIPTION
    Copies the deployed executable, checks for Qt, yt-dlp and ffmpeg, copies the
    documentation and removes test executables from the release folder.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\deploy.ps1
#>
[CmdletBinding()]
param(
    [string]$QtDir = "C:\Qt\6.8.3\msvc2022_64",
    [string]$BuildDir = "build",
    [string]$Configuration = "Release",
    [string]$ReleaseDir = "release"
)

$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot
Set-Location $repoRoot

$source = Join-Path $repoRoot "$BuildDir\bin\$Configuration"
$destination = Join-Path $repoRoot $ReleaseDir

if (-not (Test-Path (Join-Path $source "StreamDownloader.exe"))) {
    throw "Build the application first: scripts\build.ps1"
}
foreach ($required in @("Qt6Core.dll", "Qt6Widgets.dll", "platforms\qwindows.dll")) {
    if (-not (Test-Path (Join-Path $source $required))) {
        throw "Qt deployment is incomplete: $required is missing. Run scripts\build.ps1."
    }
}
foreach ($tool in @("yt-dlp.exe", "ffmpeg.exe")) {
    if (-not (Test-Path (Join-Path $source $tool))) {
        throw "Missing component: $tool. Run scripts\fetch-tools.ps1 and rebuild."
    }
}

if (Test-Path $destination) {
    Remove-Item $destination -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $destination | Out-Null

Write-Host "Copying the portable application..." -ForegroundColor Cyan
Get-ChildItem $source | Where-Object {
    $_.Name -notlike "test_*.exe" -and
    $_.Name -ne "preview_ui.exe" -and
    $_.Name -ne "YTDownloader.exe" -and
    $_.Name -ne "Qt6Test.dll" -and
    $_.Name -ne "Qt6Testd.dll"
} | ForEach-Object {
    Copy-Item $_.FullName $destination -Recurse -Force
}

foreach ($document in @("README.md", "LICENSE", "THIRD_PARTY_NOTICES.md")) {
    $path = Join-Path $repoRoot $document
    if (Test-Path $path) { Copy-Item $path $destination -Force }
}
if (Test-Path (Join-Path $repoRoot "docs")) {
    Copy-Item (Join-Path $repoRoot "docs") $destination -Recurse -Force
}

# Components may be at the root or in tools/ in the build output.
foreach ($tool in @("yt-dlp.exe", "ffmpeg.exe", "ffprobe.exe")) {
    $toolSource = Join-Path $source $tool
    if (-not (Test-Path $toolSource)) {
        $toolSource = Join-Path $source "tools\$tool"
    }
    if (Test-Path $toolSource) {
        Copy-Item $toolSource $destination -Force
    }
}

# Check the MSVC runtime required for a clean installation.
foreach ($runtime in @("vcruntime140.dll", "vcruntime140_1.dll", "msvcp140.dll")) {
    if (-not (Test-Path (Join-Path $destination $runtime))) {
        Write-Warning "Missing runtime library: $runtime. Run scripts\build.ps1 with Visual Studio installed."
    }
}

# Convenience launcher for the portable version.
$launcher = @"
@echo off
start "" "%~dp0StreamDownloader.exe"
"@
Set-Content -Path (Join-Path $destination "Launch Stream Downloader.cmd") -Value $launcher -Encoding ASCII

$size = (Get-ChildItem $destination -Recurse -File | Measure-Object Length -Sum).Sum
Write-Host ""
Write-Host "Portable folder ready: $destination" -ForegroundColor Green
Write-Host ("Size: {0:N1} MB" -f ($size / 1MB))
Write-Host "Executable: $(Join-Path $destination 'StreamDownloader.exe')"
