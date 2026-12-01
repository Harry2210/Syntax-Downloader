#pragma once

#include <string>

namespace sdl::win32 {

bool set_autostart_registry(bool enabled, const std::wstring& exe_path, std::string* err = nullptr);
bool is_autostart_registry_enabled();

bool register_native_messaging_hosts(const std::wstring& exe_path, const std::wstring& data_dir, std::string* err = nullptr);

} // namespace sdl::win32
