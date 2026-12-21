# Syntax-Downloader

Syntax-Downloader is a Windows desktop download manager. macOS, Linux, and Android are not supported release targets.

## Features

- HTTP and HTTPS downloads
- Download queues and scheduling (start/stop windows per queue)
- Browser integration
- Batch downloads
- Dark and light themes
- Windows desktop support

YouTube downloads are handled natively by the app (no `yt-dlp` required):

- Quality picker (Best/1080p/720p/480p/360p) and audio-only downloads
- Playlist and channel expansion into individual downloads
- Multi-connection stream downloads with pause/resume
- Optional cookies (a Cookie header or a `cookies.txt` file) for age-restricted or account-only videos
- Automatic re-extraction when a signed stream URL expires mid-download

`ffmpeg` is only used to merge a separate video and audio stream (a fast local remux) and is downloaded automatically on first use.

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

Start the desktop app once to register its browser native-messaging host. The download button appears on visible videos with directly downloadable HTTP(S) sources as well as YouTube video players (watch, Shorts, and embeds). YouTube videos are extracted natively by the app (InnerTube player API, then multi-connection download); `ffmpeg` is only needed on desktop to merge a separate video and audio stream. Clicking a direct-video button starts the download and opens the app if it is closed. Live YouTube streams are not supported by the fast path yet. Image buttons and blob/DRM/HLS/DASH sources on non-YouTube sites are not supported.

A Firefox-specific manifest is provided as `browser-extension/manifest.firefox.json` (Firefox uses a background script instead of a service worker). Use it instead of `manifest.json` when loading the extension in Firefox.

The extension also provides a right-click "Send to Syntax-Downloader" menu, a `Ctrl+Shift+Y` shortcut for the current YouTube page, a per-site enable/disable toggle in the popup, and a "Send this page" button that accepts YouTube video, playlist and channel pages.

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
