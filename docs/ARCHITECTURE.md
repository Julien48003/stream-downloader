# Architecture

## Overview

Stream Downloader is a native C++20 / Qt 6 Widgets application compiled into a
Windows executable. The interface never blocks during a transfer: network
requests and external processes are asynchronous and driven by the Qt event
loop.

```
main.cpp
  └─ MainWindow (interface)
       ├─ DownloadManager (queue, concurrency)
       │    ├─ YtDlpEngine (QProcess, yt-dlp)
       │    ├─ HttpDownloadEngine (QNetworkAccessManager, Range)
       │    └─ HistoryStore / session JSON
       ├─ DownloadTableModel + ProgressDelegate
       ├─ AddTaskDialog ── MetadataFetcher (yt-dlp -J)
       ├─ SettingsDialog ── Settings (QSettings INI)
       └─ HistoryDialog
```

## Modules

### `core`

- `Types`: task states, media formats, download requests.
- `Formatting`: English byte, speed, duration and date formatting.
- `UrlValidator`: HTTP(S) validation, direct-media detection, Windows filename
  sanitization and writable-folder checks.
- `ErrorUtils`: translates yt-dlp and Qt Network errors into clear English
  messages.
- `Settings`: INI storage through `QSettings`, bounded values and fallback
  folder.
- `HistoryStore`: atomic JSON history (`QSaveFile`), limited to 200 entries.
- `DownloadTask`: serializable task model.
- `ToolResolver`: locates yt-dlp/ffmpeg in the application folder, its `tools`
  subfolder, then the PATH. No development path is required.
- `MetadataFetcher`: asynchronous `yt-dlp -J`, JSON parsing and quality-format
  choice construction (including live streams, 4K and 1440p labels).
- `DownloadEngine`: abstract interface (start, pause, cancel, signals).
- `YtDlpEngine`: yt-dlp process, progress marker parsing, partial files for
  resume and ffmpeg finalization.
- `HttpDownloadEngine`: direct HTTP(S) transfer, `Range` requests, resume,
  filenames from `Content-Disposition` or the URL.
- `DownloadManager`: queue, concurrency limit, engine life cycle, history and
  session restoration.

Engines emit Qt signals only; the manager never blocks. An engine is deleted
with `deleteLater()` after a terminal signal.

### `ui`

- `MainWindow`: menus, toolbar, table, bottom panel, context menu, drag & drop,
  session restoration and clean shutdown.
- `DownloadTableModel`: seven columns and progress/state roles.
- `ProgressDelegate`: compact progress bar drawn in the cell.
- `AddTaskDialog`: asynchronous analysis, format choice, destination, direct
  link fallback and legal notice.
- `SettingsDialog`: folder, concurrency, options, display and language.
- `HistoryDialog`: view, open and clear history.
- `HelpDialog`: integrated English help.
- `Theme`: shared sober stylesheet without gradients.
- `IconFactory`: icons drawn in code, with no external dependency.

## Persistence

| File | Location | Content |
|---|---|---|
| `settings.ini` | `%APPDATA%\Julien48003\Stream Downloader` | QSettings preferences |
| `history.json` | same | last 200 entries |
| `session.json` | same | unfinished tasks, restored as paused |
| `streamdownloader.log` | `%LOCALAPPDATA%\Julien48003\Stream Downloader\logs` | log |
| `partials/` | `%LOCALAPPDATA%\Julien48003\Stream Downloader` | partial files |

JSON writes use `QSaveFile` to avoid truncated files.

## Task life cycle

```
Queued → Preparing → Downloading → Finalizing → Completed
                 │          │
                 │          ├─ Paused → (resume, regular transfers)
                 │          ├─ Failed → (retry possible)
                 │          └─ Canceled
                 └─ Failed
```

Live tasks are marked as `Recording` while active. They cannot be paused;
canceling an active recording requires confirmation and deletes the temporary
capture. The concurrency limit is enforced by `DownloadManager::schedule()`.
Closing the application stops engines without deleting partial files, then
writes the session. On startup, tasks are restored as paused and can be resumed.

## Security and limits

- No bypass of DRM, age restrictions or access controls. yt-dlp runs without
  cookies or credentials.
- Public live Twitch and Kick streams are recorded from the moment the task
  starts; past broadcast content is not captured.
- Only HTTP/HTTPS URLs are accepted.
- File names are sanitized for Windows (invalid characters, reserved names,
  length).
- Write, disk-space and network errors are reported without blocking other
  tasks.
- ffmpeg and yt-dlp are external processes; their libraries are not loaded into
  the application process.
