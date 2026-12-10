<#
.SYNOPSIS
    Verifies the portable release and starts the application in an isolated environment.

.DESCRIPTION
    Checks for the executable, Qt DLLs, plugins, yt-dlp and ffmpeg, then runs
    StreamDownloader.exe --smoke-test with a PATH limited to Windows to confirm that
    the application does not depend on the development environment.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\verify-release.ps1
#>
[CmdletBinding()]
param(
    [string]$ReleaseDir = "release"
)

$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot
$release = Join-Path $repoRoot $ReleaseDir
$exe = Join-Path $release "StreamDownloader.exe"

if (-not (Test-Path $exe)) {
    throw "Executable not found: $exe"
}

$required = @(
    "Qt6Core.dll",
    "Qt6Gui.dll",
    "Qt6Widgets.dll",
    "Qt6Network.dll",
    "platforms\qwindows.dll",
    "styles\qmodernwindowsstyle.dll",
    "yt-dlp.exe",
    "ffmpeg.exe",
    "vcruntime140.dll",
    "msvcp140.dll"
)
$missing = @()
foreach ($item in $required) {
    if (-not (Test-Path (Join-Path $release $item))) { $missing += $item }
}
if ($missing.Count -gt 0) {
    throw "Incomplete release. Missing files: $($missing -join ', ')"
}

$oldPath = $env:PATH
$oldPluginPath = $env:QT_PLUGIN_PATH
$oldQmlPath = $env:QML2_IMPORT_PATH
try {
    $env:PATH = "C:\Windows\System32;C:\Windows"
    Remove-Item Env:QT_PLUGIN_PATH -ErrorAction SilentlyContinue
    Remove-Item Env:QML2_IMPORT_PATH -ErrorAction SilentlyContinue

    $process = Start-Process -FilePath $exe -ArgumentList "--smoke-test" `
        -WorkingDirectory $release -Wait -PassThru
    if ($process.ExitCode -ne 0) {
        throw "The startup test failed with code $($process.ExitCode)."
    }
} finally {
    $env:PATH = $oldPath
    if ($oldPluginPath) { $env:QT_PLUGIN_PATH = $oldPluginPath }
    if ($oldQmlPath) { $env:QML2_IMPORT_PATH = $oldQmlPath }
}

$log = Join-Path $env:LOCALAPPDATA "Julien48003\Stream Downloader\logs\streamdownloader.log"
Write-Host ""
Write-Host "Release verified: standalone startup succeeded." -ForegroundColor Green
Write-Host "Executable: $exe"
if (Test-Path $log) { Write-Host "Log: $log" }
