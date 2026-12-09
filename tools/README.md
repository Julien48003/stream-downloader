# Runtime components

This folder receives the external binaries required by the application:

- `yt-dlp.exe` - address analysis and transfer;
- `ffmpeg.exe` - video/audio merging and conversion;
- `ffprobe.exe` - optional, used for diagnostics.

They are not versioned because of their size. Run:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\fetch-tools.ps1
```

The script downloads the official versions and verifies that they start.
The build and deployment scripts copy them automatically into the application
folder (`build\bin\Release`, then `release`).
