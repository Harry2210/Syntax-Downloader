#pragma once

#include <string>

namespace sdl::win32 {

bool set_autostart_registry(bool enabled, const std::wstring& exe_path, std::string* err = nullptr);
bool is_autostart_registry_enabled();

bool register_native_messaging_hosts(const std::wstring& exe_path, const std::wstring& data_dir, std::string* err = nullptr);

// First-run flag, stored under HKCU\Software\Syntax Downloader. Used to open
// the browser extension store page once, the very first time the app starts.
bool is_first_run();
void mark_first_run_completed();

} // namespace sdl::win32
