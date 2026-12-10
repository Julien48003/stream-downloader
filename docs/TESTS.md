# Tests

## Automated suite

Run:

```powershell
ctest --test-dir build -C Release --output-on-failure
```

Eight Qt Test executables cover the following components:

| Test | Content |
|---|---|
| `test_formatting` | English byte/speed units, durations, percentages, dates |
| `test_url` | HTTP validation, direct links, Windows names, unique paths, write access |
| `test_settings` | defaults, INI round trip, bounds and fallback folder |
| `test_history` | JSON persistence, ordering, entry cap, corrupted file |
| `test_task` | states, transitions, progress, JSON serialization |
| `test_metadata` | yt-dlp output parsing, format choices including live streams and 4K/1440p/1080p labels, playlist rejection, offline-channel errors |
| `test_manager` | concurrency limit, history, failure, session, active-task removal |
| `test_http_engine` | real direct download through a local HTTP server, pause/`Range` resume, 404 error |

The HTTP test starts a local TCP server serving a 512 KB or 1 MB file with
`Range` support. It verifies the final content byte for byte and checks the
resume request header.

## Manual verification

- Real metadata analysis with yt-dlp on a Creative Commons video (Big Buck
  Bunny, Blender Foundation), showing title, duration and available formats.
- Real download with the exact `YtDlpEngine` arguments, including ffmpeg
  video/audio merge and the final file marker.
- Full application flow: restore a paused task, select it, start it, transfer
  and merge, show "Completed", record the final size and write the history entry.
- Twitch clip downloaded through the deployed application: 17,795,971 bytes,
  status "Completed", history written.
- Kick live channel recognized and recorded through the application: state
  "Recording", 14,680,064 bytes captured in 12 seconds.
- Legacy YT Downloader settings, history and session migrated to the new
  Stream Downloader profile.
- Standalone start of the deployed executable with a Windows-only `PATH`
  (`--smoke-test`), with no external Qt installation.
- MSVC Release build and NSIS installer install/launch/uninstall test.

## Delivery results

Verified on 10 December 2026 for Stream Downloader 2.0.0:

| Item | Result |
|---|---|
| MSVC 2022 x64 / Qt 6.8.3 Release build | succeeded, no compiler warnings |
| CTest | 8/8 passed |
| English interface and logs | verified |
| YouTube / Twitch / Kick metadata and download paths | verified |
| 4K / 1440p / 1080p quality labels | verified by parser tests |
| Live-stream choices and "Recording" state | verified |
| Twitch clip through the app | succeeded, 17.8 MB, completed |
| Kick live capture through the app | succeeded, state "Recording", 14.7 MB in 12 s |
| Legacy data migration | succeeded, 3 files copied |
| Standalone start with isolated PATH | succeeded (exit 0) |
| Silent NSIS install | succeeded, 39 files, 111.5 MB installer |
| Installed application start | succeeded (exit 0) |
| Uninstall | succeeded, folder and registry removed |
