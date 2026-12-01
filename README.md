# Syntax Downloader

Syntax Downloader is a native Windows download manager written in **C++20 and Win32**.

## Architecture

- **Download Engine, Sockets, Segments, Resume & Hashing (`src-cpp/engine/`)**:
  - Raw Winsock2 TCP sockets with SChannel TLS (`sspi.h` / `schannel.h`) for HTTP/1.1 & HTTPS transfers, redirects, chunked transfer encoding, and bounded timeouts.
  - Multi-segment parallel byte-range downloads (`Range` / `Content-Range`) with automatic single-connection fallback, `ETag`/`Last-Modified` resume validation, exponential backoff with `Retry-After`, and process-wide leaky-bucket speed limiting.
  - Native C++ FIPS 180-4 SHA-256 verification (`Sha256` / `sha256_file`).
  - Streaming media downloads via bundled `bin/yt-dlp.exe`, `bin/deno.exe`, and optional `ffmpeg.exe` using Win32 Job Objects and hidden console pipes.
- **Win32 OS Integration (`src-cpp/win32/`)**:
  - **File I/O**: `CreateFileW` with `FILE_FLAG_OVERLAPPED` for concurrent positioned segment writes (`OVERLAPPED`), `SetEndOfFile` preallocation, `FlushFileBuffers`, and `MoveFileExW` atomic updates.
  - **Clipboard**: `AddClipboardFormatListener` (`WM_CLIPBOARDUPDATE`) and `CF_UNICODETEXT` link monitoring.
  - **System Tray**: `Shell_NotifyIconW` tray icon, popup menu, and balloon notifications.
  - **Registry**: `RegCreateKeyExW` / `RegSetValueExW` / `RegDeleteValueW` for Windows startup (`HKCU\Software\Microsoft\Windows\CurrentVersion\Run`) and Chrome/Edge native messaging host registration.
  - **Native Messaging**: Win32 `GetStdHandle` / `ReadFile` / `WriteFile` 4-byte length-prefixed JSON host + `CreateProcessW` launcher.
- **Browser Extension Bridge (`src-cpp/bridge/`)**:
  - Loopback-only Winsock2 HTTP server on `127.0.0.1:36855` restricted to the companion extension (`extension/`).
- **UI Rendering (`src-cpp/ui/`)**:
  - MFC-style C++ Win32 window & control classes (`CWnd`, `CFrameWnd`, `CDialog`, `CToolBar`, `CStatusBar`, `CTreeCtrl`, `CListCtrl` with `NM_CUSTOMDRAW` progress bars, `CTabCtrl`, `CSliderCtrl`, `CDateTimeCtrl`, and a double-buffered GDI+ `CSpeedGraphCtrl`).

## Build & Test on Windows

Requires CMake 3.20+, Ninja, and MinGW-W64 (UCRT) or MSVC with the Windows SDK.

```powershell
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Launch the desktop app:

```powershell
.\build\syntax-downloader.exe
```

Or double-click `start-syntax-downloader.bat`.

## Load the companion extension manually

In Chrome or Edge, open `chrome://extensions` or `edge://extensions`, enable Developer mode, select **Load unpacked**, and choose the project's `extension` folder.
