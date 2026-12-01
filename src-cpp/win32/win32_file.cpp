#define NOMINMAX
#include "win32/win32_file.hpp"
#include "core/utf8.hpp"

#include <shellapi.h>
#include <shlobj.h>

#include <cstdio>

namespace sdl::win32 {

std::string format_win32_error(DWORD code) {
    LPWSTR msg = nullptr;
    DWORD len = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&msg), 0, nullptr);
    std::string result;
    if (len > 0 && msg) {
        result = trim_ascii(wide_to_utf8(std::wstring(msg, len)));
        LocalFree(msg);
    } else {
        result = "Win32 error " + std::to_string(code);
    }
    return result;
}

Win32File::~Win32File() {
    close();
}

Win32File::Win32File(Win32File&& other) noexcept
    : handle_(other.handle_), overlapped_(other.overlapped_) {
    other.handle_ = INVALID_HANDLE_VALUE;
    other.overlapped_ = false;
}

Win32File& Win32File::operator=(Win32File&& other) noexcept {
    if (this != &other) {
        close();
        handle_ = other.handle_;
        overlapped_ = other.overlapped_;
        other.handle_ = INVALID_HANDLE_VALUE;
        other.overlapped_ = false;
    }
    return *this;
}

bool Win32File::open(const std::wstring& path, OpenMode mode, bool overlapped, std::string* err) {
    close();
    DWORD access = 0;
    DWORD disp = 0;
    DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE;
    switch (mode) {
        case OpenMode::ReadExisting:
            access = GENERIC_READ;
            disp = OPEN_EXISTING;
            break;
        case OpenMode::WriteExisting:
            access = GENERIC_READ | GENERIC_WRITE;
            disp = OPEN_EXISTING;
            break;
        case OpenMode::WriteCreateTruncate:
            access = GENERIC_READ | GENERIC_WRITE;
            disp = CREATE_ALWAYS;
            break;
    }
    DWORD flags = FILE_ATTRIBUTE_NORMAL | (overlapped ? FILE_FLAG_OVERLAPPED : 0);
    HANDLE h = CreateFileW(path.c_str(), access, share, nullptr, disp, flags, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        if (err) *err = format_win32_error(GetLastError());
        return false;
    }
    handle_ = h;
    overlapped_ = overlapped;
    return true;
}

void Win32File::close() {
    if (handle_ != INVALID_HANDLE_VALUE) {
        CloseHandle(handle_);
        handle_ = INVALID_HANDLE_VALUE;
    }
    overlapped_ = false;
}

bool Win32File::set_length(uint64_t size, std::string* err) {
    if (!is_open()) {
        if (err) *err = "File is not open";
        return false;
    }
    LARGE_INTEGER li{};
    li.QuadPart = static_cast<LONGLONG>(size);
    if (!SetFilePointerEx(handle_, li, nullptr, FILE_BEGIN)) {
        if (err) *err = format_win32_error(GetLastError());
        return false;
    }
    if (!SetEndOfFile(handle_)) {
        if (err) *err = format_win32_error(GetLastError());
        return false;
    }
    return true;
}

bool Win32File::write_at(uint64_t offset, const void* data, size_t size, std::string* err) {
    if (!is_open()) {
        if (err) *err = "File is not open";
        return false;
    }
    const auto* ptr = static_cast<const uint8_t*>(data);
    size_t remaining = size;
    uint64_t cur_offset = offset;
    HANDLE evt = overlapped_ ? CreateEventW(nullptr, TRUE, FALSE, nullptr) : nullptr;
    if (overlapped_ && !evt) {
        if (err) *err = format_win32_error(GetLastError());
        return false;
    }

    while (remaining > 0) {
        DWORD chunk = static_cast<DWORD>(std::min<size_t>(remaining, 16u * 1024u * 1024u));
        OVERLAPPED ov{};
        ov.Offset = static_cast<DWORD>(cur_offset & 0xFFFFFFFFULL);
        ov.OffsetHigh = static_cast<DWORD>((cur_offset >> 32) & 0xFFFFFFFFULL);
        ov.hEvent = evt;
        if (evt) ResetEvent(evt);

        DWORD written = 0;
        BOOL ok = WriteFile(handle_, ptr, chunk, overlapped_ ? nullptr : &written, &ov);
        if (!ok) {
            DWORD code = GetLastError();
            if (overlapped_ && code == ERROR_IO_PENDING) {
                if (!GetOverlappedResult(handle_, &ov, &written, TRUE)) {
                    if (err) *err = format_win32_error(GetLastError());
                    if (evt) CloseHandle(evt);
                    return false;
                }
            } else {
                if (err) *err = format_win32_error(code);
                if (evt) CloseHandle(evt);
                return false;
            }
        } else if (overlapped_) {
            if (!GetOverlappedResult(handle_, &ov, &written, TRUE)) {
                if (err) *err = format_win32_error(GetLastError());
                if (evt) CloseHandle(evt);
                return false;
            }
        }

        if (written == 0) {
            if (err) *err = "Disk write returned zero bytes";
            if (evt) CloseHandle(evt);
            return false;
        }
        ptr += written;
        cur_offset += written;
        remaining -= written;
    }

    if (evt) CloseHandle(evt);
    return true;
}

bool Win32File::write_seq(const void* data, size_t size, std::string* err) {
    if (!is_open()) {
        if (err) *err = "File is not open";
        return false;
    }
    const auto* ptr = static_cast<const uint8_t*>(data);
    size_t remaining = size;
    while (remaining > 0) {
        DWORD chunk = static_cast<DWORD>(std::min<size_t>(remaining, 16u * 1024u * 1024u));
        DWORD written = 0;
        if (!WriteFile(handle_, ptr, chunk, &written, nullptr)) {
            if (err) *err = format_win32_error(GetLastError());
            return false;
        }
        if (written == 0) {
            if (err) *err = "Disk write returned zero bytes";
            return false;
        }
        ptr += written;
        remaining -= written;
    }
    return true;
}

bool Win32File::read_seq(void* buffer, size_t capacity, size_t& bytes_read, std::string* err) {
    bytes_read = 0;
    if (!is_open()) {
        if (err) *err = "File is not open";
        return false;
    }
    DWORD to_read = static_cast<DWORD>(std::min<size_t>(capacity, 16u * 1024u * 1024u));
    DWORD got = 0;
    if (!ReadFile(handle_, buffer, to_read, &got, nullptr)) {
        if (err) *err = format_win32_error(GetLastError());
        return false;
    }
    bytes_read = got;
    return true;
}

bool Win32File::flush(std::string* err) {
    if (!is_open()) return false;
    if (!FlushFileBuffers(handle_)) {
        if (err) *err = format_win32_error(GetLastError());
        return false;
    }
    return true;
}

bool file_exists(const std::wstring& path) {
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

bool dir_exists(const std::wstring& path) {
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

bool create_directories(const std::wstring& path, std::string* err) {
    if (path.empty()) return true;
    if (dir_exists(path)) return true;
    int res = SHCreateDirectoryExW(nullptr, path.c_str(), nullptr);
    if (res == ERROR_SUCCESS || res == ERROR_ALREADY_EXISTS || res == ERROR_FILE_EXISTS) {
        return true;
    }
    if (err) *err = format_win32_error(static_cast<DWORD>(res));
    return false;
}

bool get_file_size(const std::wstring& path, uint64_t& size_out, std::string* err) {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) {
        if (err) *err = format_win32_error(GetLastError());
        return false;
    }
    ULARGE_INTEGER ui{};
    ui.LowPart = data.nFileSizeLow;
    ui.HighPart = data.nFileSizeHigh;
    size_out = ui.QuadPart;
    return true;
}

bool remove_file(const std::wstring& path, std::string* err) {
    if (!DeleteFileW(path.c_str())) {
        DWORD code = GetLastError();
        if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) return true;
        if (err) *err = format_win32_error(code);
        return false;
    }
    return true;
}

bool move_file_replace(const std::wstring& src, const std::wstring& dst, std::string* err) {
    if (!MoveFileExW(src.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        if (err) *err = format_win32_error(GetLastError());
        return false;
    }
    return true;
}

bool copy_file_replace(const std::wstring& src, const std::wstring& dst, std::string* err) {
    if (!CopyFileW(src.c_str(), dst.c_str(), FALSE)) {
        if (err) *err = format_win32_error(GetLastError());
        return false;
    }
    return true;
}

bool read_all_bytes(const std::wstring& path, std::string& out, std::string* err) {
    out.clear();
    Win32File file;
    if (!file.open(path, Win32File::OpenMode::ReadExisting, false, err)) return false;
    uint64_t sz = 0;
    if (get_file_size(path, sz, nullptr) && sz > 0 && sz < 256ULL * 1024ULL * 1024ULL) {
        out.reserve(static_cast<size_t>(sz));
    }
    char buf[65536];
    while (true) {
        size_t got = 0;
        if (!file.read_seq(buf, sizeof(buf), got, err)) return false;
        if (got == 0) break;
        out.append(buf, got);
    }
    return true;
}

bool write_bytes_atomic(const std::wstring& path, const void* data, size_t size, std::string* err) {
    std::wstring tmp = path + L".tmp";
    {
        Win32File file;
        if (!file.open(tmp, Win32File::OpenMode::WriteCreateTruncate, false, err)) return false;
        if (size > 0 && !file.write_seq(data, size, err)) {
            file.close();
            remove_file(tmp);
            return false;
        }
        if (!file.flush(err)) {
            file.close();
            remove_file(tmp);
            return false;
        }
    }
    if (!move_file_replace(tmp, path, err)) {
        remove_file(tmp);
        return false;
    }
    return true;
}

bool list_directory(const std::wstring& dir, std::vector<DirEntry>& entries, std::string* err) {
    entries.clear();
    std::wstring pattern = join_path(dir, L"*");
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD code = GetLastError();
        if (code == ERROR_FILE_NOT_FOUND) return true;
        if (err) *err = format_win32_error(code);
        return false;
    }
    do {
        std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..") continue;
        DirEntry e;
        e.name = std::move(name);
        e.is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        ULARGE_INTEGER ui{};
        ui.LowPart = fd.nFileSizeLow;
        ui.HighPart = fd.nFileSizeHigh;
        e.size = ui.QuadPart;
        entries.push_back(std::move(e));
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return true;
}

std::wstring join_path(const std::wstring& dir, const std::wstring& child) {
    if (dir.empty()) return child;
    if (child.empty()) return dir;
    wchar_t last = dir.back();
    if (last == L'\\' || last == L'/') return dir + child;
    return dir + L"\\" + child;
}

std::wstring dirname_wide(const std::wstring& path) {
    size_t pos = path.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return {};
    return path.substr(0, pos);
}

std::wstring filename_wide(const std::wstring& path) {
    size_t pos = path.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return path;
    return path.substr(pos + 1);
}

std::wstring extension_wide(const std::wstring& path) {
    std::wstring fn = filename_wide(path);
    size_t dot = fn.rfind(L'.');
    if (dot == std::wstring::npos || dot == 0) return {};
    return fn.substr(dot);
}

std::wstring unique_destination(const std::wstring& dir, const std::wstring& filename) {
    std::wstring first = join_path(dir, filename);
    if (!file_exists(first) && !dir_exists(first)) return first;
    size_t dot = filename.rfind(L'.');
    std::wstring stem = (dot == std::wstring::npos || dot == 0) ? filename : filename.substr(0, dot);
    std::wstring ext = (dot == std::wstring::npos || dot == 0) ? L"" : filename.substr(dot);
    for (unsigned int idx = 1;; ++idx) {
        std::wstring candidate = join_path(dir, stem + L" (" + std::to_wstring(idx) + L")" + ext);
        if (!file_exists(candidate) && !dir_exists(candidate)) return candidate;
    }
}

std::wstring get_exe_path() {
    std::wstring buf(MAX_PATH, L'\0');
    while (true) {
        DWORD len = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        if (len == 0) return {};
        if (len < buf.size() - 1) {
            buf.resize(len);
            return buf;
        }
        buf.resize(buf.size() * 2);
    }
}

std::wstring get_exe_dir() {
    return dirname_wide(get_exe_path());
}

bool is_portable_mode() {
    std::wstring exe_name = to_lower_ascii(wide_to_utf8(filename_wide(get_exe_path()))) != ""
        ? utf8_to_wide(to_lower_ascii(wide_to_utf8(filename_wide(get_exe_path()))))
        : L"";
    if (exe_name.find(L"portable") != std::wstring::npos) {
        return true;
    }
    std::wstring dir = get_exe_dir();
    if (file_exists(join_path(dir, L"portable.txt")) || dir_exists(join_path(dir, L"data"))) {
        return true;
    }
    return false;
}

std::wstring get_app_data_dir() {
    if (is_portable_mode()) {
        std::wstring dir = join_path(get_exe_dir(), L"data");
        create_directories(dir);
        return dir;
    }
    PWSTR raw = nullptr;
    std::wstring base;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &raw)) && raw) {
        base = raw;
        CoTaskMemFree(raw);
    } else {
        wchar_t env[MAX_PATH]{};
        if (GetEnvironmentVariableW(L"APPDATA", env, MAX_PATH) > 0) base = env;
    }
    if (base.empty()) base = get_exe_dir();
    std::wstring dir = join_path(base, L"com.syntax.downloader");
    create_directories(dir);
    return dir;
}

std::wstring get_default_downloads_dir() {
    PWSTR raw = nullptr;
    std::wstring dir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &raw)) && raw) {
        dir = raw;
        CoTaskMemFree(raw);
    }
    if (dir.empty()) {
        wchar_t env[MAX_PATH]{};
        if (GetEnvironmentVariableW(L"USERPROFILE", env, MAX_PATH) > 0) {
            dir = join_path(env, L"Downloads");
        }
    }
    if (dir.empty()) {
        wchar_t tmp[MAX_PATH]{};
        GetTempPathW(MAX_PATH, tmp);
        dir = join_path(tmp, L"Downloads");
    }
    return dir;
}

std::wstring resolve_resource_path(const std::wstring& relative) {
    std::wstring dir = get_exe_dir();
    for (int depth = 0; depth < 4 && !dir.empty(); ++depth) {
        std::wstring candidate = join_path(dir, relative);
        if (file_exists(candidate) || dir_exists(candidate)) {
            return candidate;
        }
        dir = dirname_wide(dir);
    }
    return {};
}

bool open_with_shell(const std::wstring& path_or_url, std::string* err) {
    HINSTANCE res = ShellExecuteW(nullptr, L"open", path_or_url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    INT_PTR code = reinterpret_cast<INT_PTR>(res);
    if (code <= 32) {
        if (err) *err = "ShellExecuteW failed with code " + std::to_string(code);
        return false;
    }
    return true;
}

} // namespace sdl::win32
