# Third-Party Notices

Stream Downloader is proprietary software. See `LICENSE` for the terms that apply
to the application itself. The following third-party components remain governed
by their own licenses.

## Qt 6

- Website: https://www.qt.io/
- License: GNU Lesser General Public License v3 (LGPL v3)
- Use: graphical interface (Qt Widgets), networking (Qt Network), build and
  deployment tools.
- Qt libraries are loaded dynamically (DLL). Their source code is available at
  https://download.qt.io/ and the libraries may be replaced in accordance with
  the LGPL v3 terms.

## yt-dlp

- Website: https://github.com/yt-dlp/yt-dlp
- License: Unlicense (public domain)
- Use: address analysis and downloading of authorized content.
- The unmodified `yt-dlp.exe` binary is supplied in the application folder. Its
  version is shown in Tools > Check Components.

## FFmpeg

- Website: https://ffmpeg.org/
- Source: https://ffmpeg.org/download.html
- Build: FFmpeg essentials for Windows by gyan.dev
  (https://www.gyan.dev/ffmpeg/builds/), under the GNU General Public License v3.
- Use: video/audio stream merging and audio conversion.
- The unmodified `ffmpeg.exe` binary is supplied with the application. In
  accordance with the GPL, the corresponding source code is available from the
  official FFmpeg sources and the build provider. The full FFmpeg license can be
  displayed with `ffmpeg -L`.

## Microsoft Visual C++ Redistributable

- The `vcruntime140*.dll`, `msvcp140*.dll` and `concrt140.dll` files are
  redistributable components of Microsoft Visual Studio 2022.
- Terms: https://visualstudio.microsoft.com/license-terms/

## Fonts and icons

- The application icon and interface icons were created for this project. No
  third-party icon library is used.
- The interface uses the Segoe UI system font supplied with Windows.

## Downloaded content

Stream Downloader does not provide any content. The user is solely responsible for
the content they download and must comply with copyright and the terms of use of
the source website.
