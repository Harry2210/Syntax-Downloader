#define NOMINMAX
#include "win32/win32_registry.hpp"
#include "core/json.hpp"
#include "core/utf8.hpp"
#include "win32/win32_file.hpp"

#include <windows.h>

namespace sdl::win32 {

namespace {
constexpr wchar_t kRunSubkey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValueName[] = L"Syntax Downloader";
constexpr wchar_t kChromeNativeSubkey[] = L"Software\\Google\\Chrome\\NativeMessagingHosts\\com.syntax.downloader";
constexpr wchar_t kEdgeNativeSubkey[] = L"Software\\Microsoft\\Edge\\NativeMessagingHosts\\com.syntax.downloader";
constexpr wchar_t kBraveNativeSubkey[] = L"Software\\BraveSoftware\\Brave-Browser\\NativeMessagingHosts\\com.syntax.downloader";
constexpr wchar_t kVivaldiNativeSubkey[] = L"Software\\Vivaldi\\NativeMessagingHosts\\com.syntax.downloader";
constexpr wchar_t kChromiumNativeSubkey[] = L"Software\\Chromium\\NativeMessagingHosts\\com.syntax.downloader";
constexpr wchar_t kAppSubkey[] = L"Software\\Syntax Downloader";
constexpr wchar_t kFirstRunValueName[] = L"FirstRunCompleted";

bool reg_write_sz(HKEY root, const wchar_t* subkey, const wchar_t* value_name, const std::wstring& data, std::string* err) {
    HKEY key = nullptr;
    LONG rc = RegCreateKeyExW(root, subkey, 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &key, nullptr);
    if (rc != ERROR_SUCCESS) {
        if (err) *err = format_win32_error(static_cast<DWORD>(rc));
        return false;
    }
    DWORD bytes = static_cast<DWORD>((data.size() + 1) * sizeof(wchar_t));
    rc = RegSetValueExW(key, value_name, 0, REG_SZ, reinterpret_cast<const BYTE*>(data.c_str()), bytes);
    RegCloseKey(key);
    if (rc != ERROR_SUCCESS) {
        if (err) *err = format_win32_error(static_cast<DWORD>(rc));
        return false;
    }
    return true;
}

bool reg_delete_value(HKEY root, const wchar_t* subkey, const wchar_t* value_name, std::string* err) {
    HKEY key = nullptr;
    LONG rc = RegOpenKeyExW(root, subkey, 0, KEY_SET_VALUE, &key);
    if (rc == ERROR_FILE_NOT_FOUND) return true;
    if (rc != ERROR_SUCCESS) {
        if (err) *err = format_win32_error(static_cast<DWORD>(rc));
        return false;
    }
    rc = RegDeleteValueW(key, value_name);
    RegCloseKey(key);
    if (rc == ERROR_FILE_NOT_FOUND || rc == ERROR_SUCCESS) return true;
    if (err) *err = format_win32_error(static_cast<DWORD>(rc));
    return false;
}
} // namespace

bool set_autostart_registry(bool enabled, const std::wstring& exe_path, std::string* err) {
    if (enabled) {
        if (exe_path.empty()) return false;
        std::wstring cmd = L"\"" + exe_path + L"\" --minimized";
        return reg_write_sz(HKEY_CURRENT_USER, kRunSubkey, kRunValueName, cmd, err);
    }
    return reg_delete_value(HKEY_CURRENT_USER, kRunSubkey, kRunValueName, err);
}

bool is_autostart_registry_enabled() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunSubkey, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) {
        return false;
    }
    DWORD type = 0;
    DWORD size = 0;
    LONG rc = RegQueryValueExW(key, kRunValueName, nullptr, &type, nullptr, &size);
    RegCloseKey(key);
    return rc == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) && size > sizeof(wchar_t);
}

bool register_native_messaging_hosts(const std::wstring& exe_path, const std::wstring& data_dir, std::string* err) {
    if (exe_path.empty() || data_dir.empty()) return false;
    std::wstring manifest_path = join_path(data_dir, L"syntax-downloader-native-host.json");

    JsonValue manifest = JsonValue::object();
    manifest.set("name", "com.syntax.downloader");
    manifest.set("description", "Syntax Downloader browser launcher");
    manifest.set("path", wide_to_utf8(exe_path));
    manifest.set("type", "stdio");
    JsonValue origins = JsonValue::array();
    origins.push_back("chrome-extension://nnpckdcdceigkdffaamlckhaelgllooo/");
    origins.push_back("chrome-extension://bipnlkimdcbalpjhfdohfkglafnikjla/");
    origins.push_back("chrome-extension://fclinadjfodfgiebcojfbmpnghhpopog/");
    origins.push_back("chrome-extension://logpiblkdgjnalfgcdoifonflilcaldi/");
    origins.push_back("chrome-extension://cojodoieakkaigljdgmehhdlbncacbmc/");
    // Stable ID for unpacked loads of extension/manifest.json (manifest "key").
    origins.push_back("chrome-extension://amepbmlihicokjagofjdnhgmldhoholn/");
    // Path-derived ID of the unpacked copy used on this machine, kept so the
    // extension keeps working before it is reloaded with the stable key.
    origins.push_back("chrome-extension://hbfbmfebinjmbjmolhfoopjmmeejdblp/");
    // Microsoft Edge Add-ons store build.
    origins.push_back("chrome-extension://jaklgbecoeeeapglckfcidkenmmfhhpk/");
    manifest.set("allowed_origins", std::move(origins));

    std::string body = manifest.dump(2);
    if (!write_bytes_atomic(manifest_path, body.data(), body.size(), err)) {
        return false;
    }
    bool ok = true;
    for (const wchar_t* subkey : {kChromeNativeSubkey, kEdgeNativeSubkey, kBraveNativeSubkey, kVivaldiNativeSubkey, kChromiumNativeSubkey}) {
        if (!reg_write_sz(HKEY_CURRENT_USER, subkey, L"", manifest_path, err)) ok = false;
    }
    return ok;
}

bool is_first_run() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kAppSubkey, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) {
        return true;
    }
    DWORD type = 0;
    DWORD value = 0;
    DWORD size = sizeof(value);
    LONG rc = RegQueryValueExW(key, kFirstRunValueName, nullptr, &type,
                               reinterpret_cast<BYTE*>(&value), &size);
    RegCloseKey(key);
    return !(rc == ERROR_SUCCESS && type == REG_DWORD && value != 0);
}

void mark_first_run_completed() {
    HKEY key = nullptr;
    LONG rc = RegCreateKeyExW(HKEY_CURRENT_USER, kAppSubkey, 0, nullptr,
                              REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &key, nullptr);
    if (rc != ERROR_SUCCESS) return;
    DWORD value = 1;
    RegSetValueExW(key, kFirstRunValueName, 0, REG_DWORD,
                   reinterpret_cast<const BYTE*>(&value), sizeof(value));
    RegCloseKey(key);
}

} // namespace sdl::win32
