#pragma once

#include <cstdint>
#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace sdl::win32 {

// RAII wrapper for a Win32 file HANDLE supporting concurrent overlapped positioned writes.
class Win32File {
public:
    Win32File() = default;
    ~Win32File();

    Win32File(const Win32File&) = delete;
    Win32File& operator=(const Win32File&) = delete;
    Win32File(Win32File&& other) noexcept;
    Win32File& operator=(Win32File&& other) noexcept;

    enum class OpenMode {
        ReadExisting,
        WriteExisting,      // Opens existing file for overlapped random-access write
        WriteCreateTruncate // Creates or truncates file for overlapped random-access write
    };

    bool open(const std::wstring& path, OpenMode mode, bool overlapped, std::string* err = nullptr);
    void close();
    bool is_open() const { return handle_ != INVALID_HANDLE_VALUE; }
    HANDLE native_handle() const { return handle_; }

    bool set_length(uint64_t size, std::string* err = nullptr);
    bool write_at(uint64_t offset, const void* data, size_t size, std::string* err = nullptr);
    bool write_seq(const void* data, size_t size, std::string* err = nullptr);
    bool read_seq(void* buffer, size_t capacity, size_t& bytes_read, std::string* err = nullptr);
    bool flush(std::string* err = nullptr);

private:
    HANDLE handle_ = INVALID_HANDLE_VALUE;
    bool overlapped_ = false;
};

std::string format_win32_error(DWORD code);

bool file_exists(const std::wstring& path);
bool dir_exists(const std::wstring& path);
bool create_directories(const std::wstring& path, std::string* err = nullptr);
bool get_file_size(const std::wstring& path, uint64_t& size_out, std::string* err = nullptr);
bool remove_file(const std::wstring& path, std::string* err = nullptr);
bool move_file_replace(const std::wstring& src, const std::wstring& dst, std::string* err = nullptr);
bool copy_file_replace(const std::wstring& src, const std::wstring& dst, std::string* err = nullptr);

bool read_all_bytes(const std::wstring& path, std::string& out, std::string* err = nullptr);
bool write_bytes_atomic(const std::wstring& path, const void* data, size_t size, std::string* err = nullptr);

struct DirEntry {
    std::wstring name;
    bool is_dir = false;
    uint64_t size = 0;
};
bool list_directory(const std::wstring& dir, std::vector<DirEntry>& entries, std::string* err = nullptr);

std::wstring join_path(const std::wstring& dir, const std::wstring& child);
std::wstring dirname_wide(const std::wstring& path);
std::wstring filename_wide(const std::wstring& path);
std::wstring extension_wide(const std::wstring& path);
std::wstring unique_destination(const std::wstring& dir, const std::wstring& filename);

std::wstring get_exe_path();
std::wstring get_exe_dir();
bool is_portable_mode();
std::wstring get_app_data_dir();
std::wstring get_default_downloads_dir();
std::wstring resolve_resource_path(const std::wstring& relative);

bool open_with_shell(const std::wstring& path_or_url, std::string* err = nullptr);

} // namespace sdl::win32
