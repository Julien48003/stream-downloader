# YT Downloader Help

YT Downloader manages downloads for content you own or are authorized to
download. The software does not bypass technical protection, DRM or access
restrictions.

## Add a download

1. Click **Add Task** (Ctrl+N) or the toolbar button.
2. Paste the video address, then click **Analyze**.
3. Choose a format and quality. Available qualities can include **4K (2160p)**,
   **1440p (2K)**, **1080p (Full HD)**, 720p, 480p, 360p and lower resolutions,
   as well as M4A and MP3 audio.
4. Check the destination folder and click **Download**. The task starts
   automatically within the simultaneous download limit.

## Manage tasks

- **Start / Resume** (Ctrl+R): restart a paused, failed or canceled task.
- **Pause** (Ctrl+P): stop the transfer cleanly. Resume when the source supports it.
- **Cancel** (Ctrl+Del): stop the transfer and delete its temporary files.
- **Open Folder** (Ctrl+E): reveal the file in Windows Explorer.
- **Open File**: open a completed file that still exists.
- **Remove** (Del): remove the task from the list. Downloaded files are never
  deleted automatically.
- **Show Error Details**: available for a failed task.

The toolbar and menu commands act on all selected tasks.

## Formats and components

The engine uses the free **yt-dlp** component. Video/audio merging and audio
conversion use **ffmpeg**. Both are supplied with the installed application.

**Tools > Check Components** shows their presence, version and location.
**Tools > Open Log Folder** opens the technical log directory.

## Settings and history

Settings are stored in an INI file and history in a JSON file in the user
profile:

- `%APPDATA%\Julien48003\YT Downloader`: settings, history, session;
- `%LOCALAPPDATA%\Julien48003\YT Downloader`: logs, partial files.

They survive restarts. If the application closes during a transfer, the task is
restored as paused on the next start.

## Troubleshooting

- Check **Tools > Check Components** first.
- Error messages describe the likely cause: network, write permission,
  unavailable content or insufficient disk space.
- Consult the log in **Tools > Open Log Folder**.
- If the destination is on a removable drive, make sure it is connected and
  writable.

## Terms of use

You must respect copyright and the source website's terms of use. Use this
software only for content you own or are explicitly authorized to download.
Playlists and live streams are not supported. YT Downloader is proprietary
software; copying and redistribution are prohibited.
