#pragma once

#include <optional>
#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace sdl::win32 {

// Validates a clipboard string as a single http:// or https:// URL without whitespace.
std::optional<std::string> clipboard_download_url(const std::string& text);

// Reads CF_UNICODETEXT from the Win32 clipboard.
std::optional<std::string> get_clipboard_text(HWND owner = nullptr);

// Writes UTF-8 text as CF_UNICODETEXT to the Win32 clipboard.
bool set_clipboard_text(HWND owner, const std::string& utf8_text);

// Manages AddClipboardFormatListener on a Win32 HWND and suppresses initial/duplicate URLs.
class ClipboardMonitor {
public:
    void attach(HWND hwnd);
    void detach();
    std::optional<std::string> on_clipboard_update();

private:
    HWND hwnd_ = nullptr;
    DWORD last_seq_ = 0;
    std::string last_text_;
};

} // namespace sdl::win32
