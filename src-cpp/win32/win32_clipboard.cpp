#define NOMINMAX
#include "win32/win32_clipboard.hpp"
#include "core/utf8.hpp"

#include <cctype>
#include <cstring>

namespace sdl::win32 {

std::optional<std::string> clipboard_download_url(const std::string& text) {
    std::string value = trim_ascii(text);
    if (value.empty() || value.size() > 4096) return std::nullopt;
    for (unsigned char c : value) {
        if (std::isspace(c)) return std::nullopt;
    }
    std::string lower = to_lower_ascii(value);
    size_t scheme_len = 0;
    if (lower.rfind("http://", 0) == 0) scheme_len = 7;
    else if (lower.rfind("https://", 0) == 0) scheme_len = 8;
    else return std::nullopt;

    std::string rest = value.substr(scheme_len);
    size_t slash = rest.find_first_of("/?#");
    std::string authority = (slash == std::string::npos) ? rest : rest.substr(0, slash);
    if (authority.empty()) return std::nullopt;
    // Strip optional userinfo@
    size_t at = authority.rfind('@');
    std::string hostport = (at == std::string::npos) ? authority : authority.substr(at + 1);
    if (hostport.empty()) return std::nullopt;
    return value;
}

std::optional<std::string> get_clipboard_text(HWND owner) {
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) return std::nullopt;
    if (!OpenClipboard(owner)) return std::nullopt;
    std::optional<std::string> result;
    HANDLE hData = GetClipboardData(CF_UNICODETEXT);
    if (hData) {
        const wchar_t* wide = static_cast<const wchar_t*>(GlobalLock(hData));
        if (wide) {
            result = wide_to_utf8(wide);
            GlobalUnlock(hData);
        }
    }
    CloseClipboard();
    return result;
}

bool set_clipboard_text(HWND owner, const std::string& utf8_text) {
    std::wstring wide = utf8_to_wide(utf8_text);
    if (!OpenClipboard(owner)) return false;
    EmptyClipboard();
    size_t bytes = (wide.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!hMem) {
        CloseClipboard();
        return false;
    }
    void* dst = GlobalLock(hMem);
    if (!dst) {
        GlobalFree(hMem);
        CloseClipboard();
        return false;
    }
    std::memcpy(dst, wide.c_str(), bytes);
    GlobalUnlock(hMem);
    if (!SetClipboardData(CF_UNICODETEXT, hMem)) {
        GlobalFree(hMem);
        CloseClipboard();
        return false;
    }
    CloseClipboard();
    return true;
}

void ClipboardMonitor::attach(HWND hwnd) {
    if (hwnd_) detach();
    hwnd_ = hwnd;
    last_seq_ = GetClipboardSequenceNumber();
    if (auto current = get_clipboard_text(hwnd_)) {
        last_text_ = *current;
    }
    AddClipboardFormatListener(hwnd_);
}

void ClipboardMonitor::detach() {
    if (hwnd_) {
        RemoveClipboardFormatListener(hwnd_);
        hwnd_ = nullptr;
    }
}

std::optional<std::string> ClipboardMonitor::on_clipboard_update() {
    DWORD seq = GetClipboardSequenceNumber();
    if (seq != 0 && seq == last_seq_) return std::nullopt;
    last_seq_ = seq;
    auto text = get_clipboard_text(hwnd_);
    if (!text || *text == last_text_) return std::nullopt;
    last_text_ = *text;
    return clipboard_download_url(*text);
}

} // namespace sdl::win32
