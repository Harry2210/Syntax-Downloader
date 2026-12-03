#define NOMINMAX
#include <winsock2.h>
#include <windows.h>
#include <commctrl.h>
#include <gdiplus.h>
#include <objbase.h>
#include <ole2.h>
#include <shellapi.h>

#include "bridge/extension_bridge.hpp"
#include "engine/download_engine.hpp"
#include "ui/main_frame.hpp"
#include "win32/win32_file.hpp"
#include "win32/win32_native_messaging.hpp"
#include "win32/win32_registry.hpp"

#include <string>

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    if (sdl::win32::is_native_messaging_invocation()) {
        return sdl::win32::run_native_messaging_host();
    }

    {
        int pre_argc = 0;
        bool reg_only = false;
        if (LPWSTR* pre_argv = CommandLineToArgvW(GetCommandLineW(), &pre_argc)) {
            for (int i = 1; i < pre_argc; ++i) {
                if (wcscmp(pre_argv[i], L"--register-native-host") == 0) {
                    reg_only = true;
                    break;
                }
            }
            LocalFree(pre_argv);
        }
        if (reg_only) {
            std::wstring data_dir = sdl::win32::get_app_data_dir();
            return sdl::win32::register_native_messaging_hosts(sdl::win32::get_exe_path(), data_dir) ? 0 : 1;
        }
    }

    HANDLE instance_mutex = CreateMutexW(nullptr, FALSE, L"Local\\SyntaxDownloaderSingleInstance");
    if (instance_mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (sdl::bridge::focus_existing_instance()) {
            CloseHandle(instance_mutex);
            return 0;
        }
    }

    HRESULT ole_hr = OleInitialize(nullptr);

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_WIN95_CLASSES | ICC_BAR_CLASSES | ICC_LISTVIEW_CLASSES |
                ICC_TREEVIEW_CLASSES | ICC_TAB_CLASSES | ICC_DATE_CLASSES | ICC_UPDOWN_CLASS;
    InitCommonControlsEx(&icc);

    Gdiplus::GdiplusStartupInput gdip_input;
    ULONG_PTR gdip_token = 0;
    Gdiplus::GdiplusStartup(&gdip_token, &gdip_input, nullptr);

    std::wstring data_dir = sdl::win32::get_app_data_dir();
    if (!sdl::win32::is_portable_mode()) {
        sdl::win32::register_native_messaging_hosts(sdl::win32::get_exe_path(), data_dir);
    }

    // Ensure yt-dlp subprocesses always emit UTF-8 filenames/metadata over stdio pipes.
    SetEnvironmentVariableW(L"PYTHONIOENCODING", L"utf-8");
    SetEnvironmentVariableW(L"PYTHONUTF8", L"1");

    sdl::engine::DownloadEngine engine(data_dir);
    sdl::bridge::ExtensionBridgeServer bridge(engine);
    std::string bridge_err;
    if (!bridge.start(36855, &bridge_err)) {
        // If port is owned by another instance that raced with us, try focusing it.
        if (sdl::bridge::focus_existing_instance()) {
            Gdiplus::GdiplusShutdown(gdip_token);
            if (SUCCEEDED(ole_hr)) OleUninitialize();
            return 0;
        }
    }

    bool minimized_arg = false;
    bool force_open_ui = false;
    int argc = 0;
    if (LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc)) {
        for (int i = 1; i < argc; ++i) {
            if (wcscmp(argv[i], L"--minimized") == 0 || wcscmp(argv[i], L"--autostart") == 0) {
                minimized_arg = true;
            } else if (wcscmp(argv[i], L"--open-ui") == 0) {
                force_open_ui = true;
            }
        }
        LocalFree(argv);
    }
    bool start_minimized = !force_open_ui && (minimized_arg || engine.get_settings().get("startMinimized").as_bool(false));

    int exit_code = 0;
    {
        sdl::ui::CMainFrame frame(engine);
        if (!frame.CreateMainWindow(hInstance, start_minimized)) {
            MessageBoxW(nullptr, L"Failed to create the main Syntax Downloader window.",
                        L"Syntax Downloader", MB_ICONERROR | MB_OK);
            exit_code = 1;
        } else {
            // On the very first launch, open the Edge Add-ons page so the user
            // can install the browser extension right away.
            if (sdl::win32::is_first_run()) {
                constexpr wchar_t kExtensionStoreUrl[] =
                    L"https://microsoftedge.microsoft.com/addons/detail/syntax-downloader/"
                    L"jaklgbecoeeeapglckfcidkenmmfhhpk";
                if (sdl::win32::open_with_shell(kExtensionStoreUrl)) {
                    sdl::win32::mark_first_run_completed();
                }
            }
            exit_code = frame.RunMessageLoop();
        }
    }

    bridge.stop();
    engine.stop_all_services();
    Gdiplus::GdiplusShutdown(gdip_token);
    if (SUCCEEDED(ole_hr)) OleUninitialize();
    if (instance_mutex) CloseHandle(instance_mutex);
    return exit_code;
}
