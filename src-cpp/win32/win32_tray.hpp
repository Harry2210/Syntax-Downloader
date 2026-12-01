#pragma once

#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>

namespace sdl::win32 {

class TrayIcon {
public:
    static constexpr UINT kCallbackMsg = WM_APP + 101;
    static constexpr UINT kCmdOpen = 40001;
    static constexpr UINT kCmdStartAll = 40002;
    static constexpr UINT kCmdStopAll = 40003;
    static constexpr UINT kCmdExit = 40004;

    TrayIcon() = default;
    ~TrayIcon();

    bool create(HWND hwnd, HICON icon, const std::wstring& tooltip);
    void destroy();
    void recreate();
    void set_tooltip(const std::wstring& tooltip);
    void show_balloon(const std::wstring& title, const std::wstring& message, DWORD info_flags = NIIF_INFO);
    void show_context_menu();

    UINT taskbar_created_msg() const { return taskbar_created_msg_; }

private:
    NOTIFYICONDATAW nid_{};
    bool added_ = false;
    UINT taskbar_created_msg_ = 0;
};

} // namespace sdl::win32
