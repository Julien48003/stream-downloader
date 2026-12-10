<#
.SYNOPSIS
    Builds the Windows installer with NSIS.

.DESCRIPTION
    The installer is placed in release/installer/. It installs the application
    for the current user, without administrator privileges, and creates an entry
    in the Windows uninstall list.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\make-installer.ps1
#>
[CmdletBinding()]
param(
    [string]$ReleaseDir = "release",
    [string]$NsisDir = ""
)

$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot
Set-Location $repoRoot

$release = Join-Path $repoRoot $ReleaseDir
if (-not (Test-Path (Join-Path $release "StreamDownloader.exe"))) {
    throw "The release folder is incomplete. Run scripts\deploy.ps1 first."
}

$makensis = $null
if ($NsisDir) {
    $candidate = Join-Path $NsisDir "makensis.exe"
    if (Test-Path $candidate) { $makensis = $candidate }
}
if (-not $makensis) {
    $fromPath = Get-Command makensis -ErrorAction SilentlyContinue
    if ($fromPath) { $makensis = $fromPath.Source }
}
if (-not $makensis) {
    foreach ($candidate in @(
        "C:\Program Files (x86)\NSIS\makensis.exe",
        "C:\Program Files\NSIS\makensis.exe",
        (Join-Path $env:TEMP "nsis-portable\nsis-3.13\makensis.exe")
    )) {
        if (Test-Path $candidate) { $makensis = $candidate; break }
    }
}
if (-not $makensis) {
    throw "NSIS was not found. Install NSIS or pass -NsisDir, then run this script again."
}

$installerDir = Join-Path $release "installer"
New-Item -ItemType Directory -Force -Path $installerDir | Out-Null
$buildInstallerDir = Join-Path $repoRoot "build\installer"
New-Item -ItemType Directory -Force -Path $buildInstallerDir | Out-Null

Write-Host "Building the installer with $makensis..." -ForegroundColor Cyan
& $makensis /V2 (Join-Path $repoRoot "installer\StreamDownloader.nsi")
if ($LASTEXITCODE -ne 0) {
    throw "The installer build failed."
}

$output = Join-Path $buildInstallerDir "StreamDownloader-2.0.0-Setup.exe"
if (-not (Test-Path $output)) {
    throw "The installer was not generated."
}
Copy-Item $output $installerDir -Force
$installer = Get-Item (Join-Path $installerDir "StreamDownloader-2.0.0-Setup.exe")
Write-Host ""
Write-Host "Installer ready: $($installer.FullName)" -ForegroundColor Green
Write-Host ("Size: {0:N1} MB" -f ($installer.Length / 1MB))
