# Syntax-Downloader

Syntax-Downloader is a Windows desktop download manager. macOS, Linux, and Android are not supported release targets.

## Features

- HTTP and HTTPS downloads
- Download queues and scheduling
- Browser integration
- Batch downloads
- Dark and light themes
- Windows desktop support

## Build from Source

Requirements:
- JDK 25
- NSIS to build the Windows installer

Build the Windows installer:

```powershell
.\gradlew.bat :desktop:app:createInstaller
```

The installer is created under `desktop/app/build/custom-installer/`.

## Browser Extension

The Chromium and Firefox-compatible extension source is in `browser-extension/`.

Load it unpacked in developer mode:
- Chrome: open `chrome://extensions`; Edge: open `edge://extensions`. Enable Developer mode and choose `Load unpacked`.
- Firefox: open `about:debugging#/runtime/this-firefox`, choose `Load Temporary Add-on`, and select the manifest.

Start the desktop app once to register its browser native-messaging host. The download button appears on visible videos with directly downloadable HTTP(S) sources as well as YouTube video players (watch, Shorts, live, and embeds, using `yt-dlp` and `ffmpeg` on desktop). Clicking a direct-video button starts the download and opens the app if it is closed. Image buttons and blob/DRM/HLS/DASH sources on non-YouTube sites are not supported.

## Windows Portable

The unpacked portable Windows app with the latest browser-integration fixes is in
`Syntax-Downloader-Portable-2.0.0-Host-Fix/`.
Run `Syntax-Downloader-Portable-2.0.0-Host-Fix/Syntax-Downloader.exe`.

## Check for Updates

The app reads release metadata from the public [Syntax-Downloader update Gist](https://gist.github.com/Harry2210/17580e6406468d657cc324aaeae1359f).
The desktop app checks for updates at startup and opens the update prompt when a newer compatible version is available.
The in-app updater installs Windows `.exe` updates. When publishing a release, update `syntax-downloader-release.json` with the new
`version`, release title in `name`, and direct HTTPS package URL in
`download_url`. Version values like `2.0` are accepted. Windows installer
updates require a direct `.exe` URL.
