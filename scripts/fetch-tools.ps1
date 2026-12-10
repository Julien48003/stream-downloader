<#
.SYNOPSIS
    Downloads the yt-dlp and ffmpeg runtime components into tools/.

.DESCRIPTION
    The binaries are not versioned because of their size. This script fetches
    them from their official sources and verifies that they start.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\fetch-tools.ps1
#>
[CmdletBinding()]
param(
    [switch]$Force
)

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"

$repoRoot = Split-Path -Parent $PSScriptRoot
$toolsDir = Join-Path $repoRoot "tools"
New-Item -ItemType Directory -Force -Path $toolsDir | Out-Null

function Get-RemoteFile {
    param(
        [Parameter(Mandatory = $true)][string]$Url,
        [Parameter(Mandatory = $true)][string]$Destination
    )

    if ((Test-Path $Destination) -and -not $Force) {
        Write-Host "Already present: $Destination"
        return
    }

    Write-Host "Downloading: $Url"
    & curl.exe -L --fail --retry 3 -o $Destination $Url
    if ($LASTEXITCODE -ne 0) {
        throw "Download failed: $Url"
    }
}

$ytdlp = Join-Path $toolsDir "yt-dlp.exe"
Get-RemoteFile -Url "https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe" `
    -Destination $ytdlp

$ffmpeg = Join-Path $toolsDir "ffmpeg.exe"
$ffprobe = Join-Path $toolsDir "ffprobe.exe"
if ((Test-Path $ffmpeg) -and (Test-Path $ffprobe) -and -not $Force) {
    Write-Host "Already present: ffmpeg.exe, ffprobe.exe"
} else {
    $zip = Join-Path $env:TEMP "streamdownloader-ffmpeg-essentials.zip"
    Get-RemoteFile -Url "https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip" `
        -Destination $zip

    $extract = Join-Path $env:TEMP "streamdownloader-ffmpeg-extract"
    if (Test-Path $extract) { Remove-Item $extract -Recurse -Force }
    Expand-Archive -Path $zip -DestinationPath $extract -Force

    $ffmpegSource = Get-ChildItem $extract -Recurse -Filter ffmpeg.exe | Select-Object -First 1
    $ffprobeSource = Get-ChildItem $extract -Recurse -Filter ffprobe.exe | Select-Object -First 1
    if (-not $ffmpegSource) { throw "ffmpeg.exe was not found in the downloaded archive." }

    Copy-Item $ffmpegSource.FullName $ffmpeg -Force
    if ($ffprobeSource) { Copy-Item $ffprobeSource.FullName $ffprobe -Force }
    Remove-Item $extract -Recurse -Force
    Remove-Item $zip -Force
}

Write-Host ""
Write-Host "Checking components:"
& $ytdlp --version
if ($LASTEXITCODE -ne 0) { throw "yt-dlp does not start." }
& $ffmpeg -version 2>&1 | Select-Object -First 1
if ($LASTEXITCODE -ne 0) { throw "ffmpeg does not start." }

Write-Host ""
Write-Host "Components ready in $toolsDir" -ForegroundColor Green
