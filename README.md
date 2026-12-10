# Stream Downloader

**Stream Downloader 2.0.0** is a native Windows download manager written in
C++20 with Qt 6 Widgets and built with MSVC. Its interface follows the sober
style of traditional Windows desktop software: neutral grey surfaces, a
complete menu bar, a toolbar, a task table and a status panel. It is not an
Electron app and contains no web interface.

> **Terms of use** - Stream Downloader is intended for content you own or are
> authorized to download. The software does not bypass DRM, age restrictions,
> access controls or authentication. You must respect copyright and the source
> site's terms of use.

> **Proprietary software** - This project is private and proprietary. Copying,
> redistribution, modification and derivative works are prohibited. See
> `LICENSE`.

## Features

- Classic native window: **File, Edit, View, Downloads, Tools, Help** menus,
  toolbar, task table and bottom status panel.
- Table with seven columns: **Name, Format, Quality, Size, Progress, Speed,
  Status**.
- Add a task by URL with real metadata and format detection through `yt-dlp`.
- Downloads from **YouTube, Twitch, Kick** and other sources supported by
  yt-dlp, including videos, VODs, clips and live channels.
- Live recording for public Twitch and Kick channels. Recording continues until
  the stream ends or the task is canceled; pausing is unavailable for live tasks.
- Real HTTP(S) fallback engine for direct media links.
- Quality choices include **4K (2160p)**, **1440p (2K)**, **1080p (Full HD)**,
  720p, 480p and lower resolutions when the source provides them, plus audio
  formats.
- Destination folder per task and a default folder in Settings.
- Multi-task queue with a configurable limit of 1 to 8 simultaneous downloads.
- Live progress, size and speed without blocking the interface.
- Pause and resume for regular transfers:
  - HTTP(S) with `Range` resume when the server supports it;
  - `yt-dlp` using persistent partial files.
- Cancel with process termination and temporary-file cleanup. Canceling an
  active live recording asks for confirmation and deletes the temporary capture.
- The entire application interface and installer are in **English**.
- Clear error messages for network, permission, disk-space and ffmpeg failures.
- Open the destination folder in Explorer or the completed file directly.
- Persistent JSON history of completed, failed and canceled downloads.
- Interrupted tasks are restored as paused after a restart.
- Persistent settings via `QSettings`: default folder, concurrency, automatic
  folder opening, removal confirmation and display options.
- Drag and drop an address onto the main window.
- Runtime component check (`yt-dlp`, `ffmpeg`, `ffprobe`) and technical log.
- NSIS installer and clean uninstaller.

## Technologies

| Component | Version / choice |
|---|---|
| Language | C++20 |
| Interface | Qt 6.8.3 Widgets (MSVC 2022 x64) |
| Network | Qt Network (`QNetworkAccessManager`) |
| External processes | `QProcess` |
| Build | CMake 3.24+, Visual Studio 2022 |
| Tests | Qt Test + CTest |
| Media engine | yt-dlp |
| Merge / conversion | ffmpeg |
| Persistence | `QSettings` (INI), JSON, `QSaveFile` |
| Installer | NSIS 3.13 Unicode |
| Target | Windows 11 x64 (Windows 10 x64 compatible) |

The project does **not** use Electron, HTML or a web-based interface. All UI is
built with Qt Widgets.

## Build

### Requirements

1. Windows 10/11 64-bit.
2. Visual Studio 2022 with **Desktop development with C++** (MSVC x64 and the
   Windows SDK).
3. CMake 3.24 or newer.
4. Qt 6.5 or newer, **MSVC 2022 64-bit** build. Validated with Qt 6.8.3 in
   `C:\Qt\6.8.3\msvc2022_64`.
5. NSIS 3.13 for the installer (optional).

### Fetch runtime components

Large third-party binaries are not committed to Git:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\fetch-tools.ps1
```

This downloads `yt-dlp.exe`, `ffmpeg.exe` and `ffprobe.exe` into `tools/` and
checks that they start.

### Build, test and deploy

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -QtDir C:\Qt\6.8.3\msvc2022_64
powershell -ExecutionPolicy Bypass -File scripts\deploy.ps1
powershell -ExecutionPolicy Bypass -File scripts\make-installer.ps1 -NsisDir "C:\Program Files (x86)\NSIS"
```

`build.ps1` configures CMake with the Visual Studio 2022 generator, builds
Release, runs CTest, then deploys Qt and the MSVC runtime with `windeployqt`.

### Manual build

Open a **Developer PowerShell for VS 2022**, then run:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
C:\Qt\6.8.3\msvc2022_64\bin\windeployqt.exe --release build\bin\Release\StreamDownloader.exe
```

The executable is written to `build\bin\Release\StreamDownloader.exe`. The runtime
components in `tools/` are copied next to it automatically by the build.

## Installation

### Windows installer

After running the scripts, the installer is available at:

```
release\installer\StreamDownloader-2.0.0-Setup.exe
```

It installs the application for the current user without administrator
privileges in:

```
%LOCALAPPDATA%\Programs\Stream Downloader
```

It creates Start Menu shortcuts, an optional desktop shortcut, an entry in
**Apps & features**, and an uninstaller. The uninstaller offers to delete
settings, history and logs; downloaded files are never deleted.

### Portable version

`release/` also contains the complete portable application: executable, Qt DLLs,
plugins, `yt-dlp.exe`, `ffmpeg.exe`, documentation and the MSVC runtime. It does
not depend on a Qt installation or on the development machine.
`Launch Stream Downloader.cmd` starts it from that folder.

## Project layout

```
yt-downloader/
├─ CMakeLists.txt
├─ README.md
├─ LICENSE
├─ THIRD_PARTY_NOTICES.md
├─ include/ytdownloader/
│  ├─ core/          models, engines, persistence, tooling
│  └─ ui/            main window, tables, dialogs, theme, icons
├─ src/
│  ├─ core/          core and engine implementations
│  ├─ ui/            user interface implementation
│  └─ main.cpp       application entry point
├─ resources/        icon, Windows manifest, Qt resources
├─ tests/            8 Qt Test suites
├─ scripts/          fetch, build, deploy, installer, verification
├─ installer/        NSIS script
├─ docs/             help, architecture, tests
├─ cmake/            runtime component copy helper
├─ tools/            yt-dlp and ffmpeg (downloaded, not versioned)
└─ release/          generated delivery folder (not versioned)
```

## User data

| Data | Location |
|---|---|
| Settings | `%APPDATA%\Julien48003\Stream Downloader\settings.ini` |
| History | `%APPDATA%\Julien48003\Stream Downloader\history.json` |
| Session | `%APPDATA%\Julien48003\Stream Downloader\session.json` |
| Logs | `%LOCALAPPDATA%\Julien48003\Stream Downloader\logs\streamdownloader.log` |
| Partial files | `%LOCALAPPDATA%\Julien48003\Stream Downloader\partials` |

The history keeps the 200 most recent entries. Downloads are written to the
folder selected by the user (default: `Downloads\Stream Downloader`). On first
start, settings, history and session from a previous `YT Downloader` install are
copied when the new files do not exist.

## Tests

```powershell
ctest --test-dir build -C Release --output-on-failure
```

The tests cover formatting, URL validation, settings, history, task states,
metadata parsing (including live-stream choices and 4K/1440p qualities),
manager concurrency and session persistence, and the real HTTP engine with a
local server and `Range` resume. See `docs/TESTS.md`.

## Dependencies and licenses

- **Qt 6**: LGPL v3, dynamically linked and replaceable.
- **yt-dlp**: Unlicense.
- **ffmpeg**: GPL v3 (gyan.dev essentials build).
- **MSVC runtime**: Microsoft redistributable components.
- The Stream Downloader source itself is proprietary; see `LICENSE`.

See `THIRD_PARTY_NOTICES.md` for details and source links.

## Known limitations

- Playlists are refused. Use a single video, VOD, clip or live channel address.
- Live recordings start when the task starts and stop when the stream ends or
  the task is canceled. Pausing is unavailable for live tasks. A fully saved
  live file is produced when the stream ends; canceling a live task discards its
  temporary capture.
- Private, members-only, age-restricted, access-controlled or DRM-protected
  content is not supported; no bypass is attempted.
- Platforms may change formats or require anti-bot verification. `yt-dlp` may
  then fail and the application displays the reason.
- Direct HTTP resume depends on server support for `Range`. Otherwise the
  transfer restarts from the beginning.
- Pausing is unavailable during ffmpeg finalization and for live recordings;
  cancellation remains possible.
- The simultaneous download limit is intentionally capped at 8.
- Partial files are reused on resume and removed on cancellation, but are not
  automatically purged after a crash.
- Estimated sizes may differ slightly from the final file. The real size and
  container format are shown after the merge completes.
- The executable and installer are not code-signed; Windows SmartScreen may
  display a warning on first launch.
- Only Windows 64-bit is supported; no 32-bit build is provided.
- The application is proprietary and private; copying and redistribution are
  prohibited.
