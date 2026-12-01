#define NOMINMAX
#include "win32/win32_tray.hpp"

#include <cwchar>

namespace sdl::win32 {

TrayIcon::~TrayIcon() {
    destroy();
}

bool TrayIcon::create(HWND hwnd, HICON icon, const std::wstring& tooltip) {
    destroy();
    taskbar_created_msg_ = RegisterWindowMessageW(L"TaskbarCreated");
    nid_ = {};
    nid_.cbSize = sizeof(NOTIFYICONDATAW);
    nid_.hWnd = hwnd;
    nid_.uID = 1;
    nid_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid_.uCallbackMessage = kCallbackMsg;
    nid_.hIcon = icon;
    wcsncpy_s(nid_.szTip, tooltip.c_str(), _TRUNCATE);

    added_ = Shell_NotifyIconW(NIM_ADD, &nid_) == TRUE;
    return added_;
}

void TrayIcon::destroy() {
    if (added_) {
        Shell_NotifyIconW(NIM_DELETE, &nid_);
        added_ = false;
    }
}

void TrayIcon::recreate() {
    if (nid_.hWnd) {
        nid_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        added_ = Shell_NotifyIconW(NIM_ADD, &nid_) == TRUE;
    }
}

void TrayIcon::set_tooltip(const std::wstring& tooltip) {
    if (!added_) return;
    nid_.uFlags = NIF_TIP;
    wcsncpy_s(nid_.szTip, tooltip.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &nid_);
}

void TrayIcon::show_balloon(const std::wstring& title, const std::wstring& message, DWORD info_flags) {
    if (!added_) return;
    nid_.uFlags = NIF_INFO;
    nid_.dwInfoFlags = info_flags;
    wcsncpy_s(nid_.szInfoTitle, title.c_str(), _TRUNCATE);
    wcsncpy_s(nid_.szInfo, message.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &nid_);
}

void TrayIcon::show_context_menu() {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, kCmdOpen, L"Open Syntax Downloader");
    AppendMenuW(menu, MF_STRING, kCmdStartAll, L"Start All Downloads");
    AppendMenuW(menu, MF_STRING, kCmdStopAll, L"Stop All Downloads");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kCmdExit, L"Exit");
    SetMenuDefaultItem(menu, kCmdOpen, FALSE);

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(nid_.hWnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, nid_.hWnd, nullptr);
    PostMessageW(nid_.hWnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

} // namespace sdl::win32
