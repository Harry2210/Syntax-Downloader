#define NOMINMAX
#include "core/utf8.hpp"

#include <windows.h>
#include <objbase.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <vector>

namespace sdl {

std::wstring utf8_to_wide(const std::string& utf8) {
    if (utf8.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), len);
    return out;
}

std::string wide_to_utf8(const std::wstring& wide) {
    if (wide.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), out.data(), len, nullptr, nullptr);
    return out;
}

std::string to_lower_ascii(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

std::string to_upper_ascii(std::string s) {
    for (char& c : s) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return s;
}

bool iequals_ascii(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        char ca = (a[i] >= 'A' && a[i] <= 'Z') ? static_cast<char>(a[i] - 'A' + 'a') : a[i];
        char cb = (b[i] >= 'A' && b[i] <= 'Z') ? static_cast<char>(b[i] - 'A' + 'a') : b[i];
        if (ca != cb) return false;
    }
    return true;
}

std::string trim_ascii(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string percent_decode(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    auto hex_val = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '%' && i + 2 < value.size()) {
            int hi = hex_val(value[i + 1]);
            int lo = hex_val(value[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        out.push_back(value[i]);
    }
    return out;
}

std::string basename_utf8(const std::string& path) {
    size_t pos = path.find_last_of("/\\");
    std::string part = (pos == std::string::npos) ? path : path.substr(pos + 1);
    return trim_ascii(part);
}

std::string sanitize_filename(const std::string& filename) {
    std::string cleaned;
    cleaned.reserve(filename.size());
    const std::string invalid = "/\\?%*:|\"<>";
    for (unsigned char ch : filename) {
        if (ch < 0x20 || ch == 0x7F || invalid.find(static_cast<char>(ch)) != std::string::npos) {
            cleaned.push_back('_');
        } else {
            cleaned.push_back(static_cast<char>(ch));
        }
    }
    auto trim_dots_spaces = [](std::string& s) {
        size_t a = 0;
        while (a < s.size() && (s[a] == '.' || s[a] == ' ')) ++a;
        size_t b = s.size();
        while (b > a && (s[b - 1] == '.' || s[b - 1] == ' ')) --b;
        s = s.substr(a, b - a);
    };
    trim_dots_spaces(cleaned);
    if (cleaned.empty()) return "download";

    // Limit to 200 Unicode code points (or UTF-8 safe truncation)
    std::wstring wide = utf8_to_wide(cleaned);
    if (wide.size() > 200) {
        wide.resize(200);
        cleaned = wide_to_utf8(wide);
    }
    while (!cleaned.empty() && (cleaned.back() == '.' || cleaned.back() == ' ')) {
        cleaned.pop_back();
    }
    if (cleaned.empty()) return "download";

    size_t dot = cleaned.find('.');
    std::string stem = to_upper_ascii(dot == std::string::npos ? cleaned : cleaned.substr(0, dot));
    static const char* kReserved[] = {
        "CON", "PRN", "AUX", "NUL",
        "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
        "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
    };
    for (const char* res : kReserved) {
        if (stem == res) {
            cleaned.insert(cleaned.begin(), '_');
            break;
        }
    }
    return cleaned;
}

std::string new_uuid_v4() {
    GUID guid{};
    if (SUCCEEDED(CoCreateGuid(&guid))) {
        char buf[40];
        std::snprintf(
            buf, sizeof(buf),
            "%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
            static_cast<unsigned long>(guid.Data1),
            static_cast<unsigned>(guid.Data2),
            static_cast<unsigned>(guid.Data3),
            guid.Data4[0], guid.Data4[1],
            guid.Data4[2], guid.Data4[3], guid.Data4[4],
            guid.Data4[5], guid.Data4[6], guid.Data4[7]
        );
        return buf;
    }
    LARGE_INTEGER qpc{};
    QueryPerformanceCounter(&qpc);
    char buf[40];
    std::snprintf(buf, sizeof(buf), "%016llx-%08lx",
        static_cast<unsigned long long>(qpc.QuadPart),
        static_cast<unsigned long>(GetCurrentThreadId()));
    return buf;
}

std::string now_iso_utc() {
    SYSTEMTIME st{};
    GetSystemTime(&st);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    return buf;
}

static int64_t filetime_to_epoch_ms(const FILETIME& ft) {
    ULARGE_INTEGER ui{};
    ui.LowPart = ft.dwLowDateTime;
    ui.HighPart = ft.dwHighDateTime;
    // Windows FILETIME epoch is 1601-01-01; Unix epoch is 1970-01-01 (11644473600 seconds)
    constexpr uint64_t kEpochDiff100ns = 116444736000000000ULL;
    if (ui.QuadPart < kEpochDiff100ns) return 0;
    return static_cast<int64_t>((ui.QuadPart - kEpochDiff100ns) / 10000ULL);
}

static bool parse_iso_to_utc_systemtime(const std::string& iso, SYSTEMTIME& st_out) {
    if (iso.size() < 19) return false;
    int y = 0, m = 0, d = 0, hh = 0, mm = 0, ss = 0;
    if (std::sscanf(iso.c_str(), "%d-%d-%dT%d:%d:%d", &y, &m, &d, &hh, &mm, &ss) < 6) {
        return false;
    }
    int ms = 0;
    size_t dot = iso.find('.');
    if (dot != std::string::npos) {
        int digits = 0;
        int factor = 100;
        for (size_t i = dot + 1; i < iso.size() && digits < 3 && iso[i] >= '0' && iso[i] <= '9'; ++i) {
            ms += (iso[i] - '0') * factor;
            factor /= 10;
            ++digits;
        }
    }
    // Check timezone offset at end (+HH:MM or -HH:MM or Z)
    int tz_offset_min = 0;
    size_t tz_pos = iso.find_first_of("Z+-", 19);
    if (tz_pos != std::string::npos && iso[tz_pos] != 'Z') {
        int sign = (iso[tz_pos] == '-') ? -1 : 1;
        int tzh = 0, tzm = 0;
        if (std::sscanf(iso.c_str() + tz_pos + 1, "%d:%d", &tzh, &tzm) >= 1) {
            tz_offset_min = sign * (tzh * 60 + tzm);
        }
    }

    SYSTEMTIME st{};
    st.wYear = static_cast<WORD>(y);
    st.wMonth = static_cast<WORD>(m);
    st.wDay = static_cast<WORD>(d);
    st.wHour = static_cast<WORD>(hh);
    st.wMinute = static_cast<WORD>(mm);
    st.wSecond = static_cast<WORD>(ss);
    st.wMilliseconds = static_cast<WORD>(ms);
    FILETIME ft{};
    if (!SystemTimeToFileTime(&st, &ft)) return false;

    if (tz_offset_min != 0) {
        ULARGE_INTEGER ui{};
        ui.LowPart = ft.dwLowDateTime;
        ui.HighPart = ft.dwHighDateTime;
        int64_t delta_100ns = static_cast<int64_t>(tz_offset_min) * 60LL * 10000000LL;
        ui.QuadPart = static_cast<uint64_t>(static_cast<int64_t>(ui.QuadPart) - delta_100ns);
        ft.dwLowDateTime = ui.LowPart;
        ft.dwHighDateTime = ui.HighPart;
        if (!FileTimeToSystemTime(&ft, &st_out)) return false;
    } else {
        st_out = st;
    }
    return true;
}

std::optional<int64_t> parse_iso_utc_epoch_ms(const std::string& iso) {
    SYSTEMTIME st{};
    if (!parse_iso_to_utc_systemtime(iso, st)) return std::nullopt;
    FILETIME ft{};
    if (!SystemTimeToFileTime(&st, &ft)) return std::nullopt;
    return filetime_to_epoch_ms(ft);
}

std::string format_local_datetime(const std::string& iso) {
    SYSTEMTIME utc_st{}, local_st{};
    if (!parse_iso_to_utc_systemtime(iso, utc_st)) return iso;
    if (!SystemTimeToTzSpecificLocalTime(nullptr, &utc_st, &local_st)) {
        local_st = utc_st;
    }
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04u-%02u-%02u %02u:%02u:%02u",
        local_st.wYear, local_st.wMonth, local_st.wDay,
        local_st.wHour, local_st.wMinute, local_st.wSecond);
    return buf;
}

bool is_iso_same_local_day_today(const std::string& iso) {
    SYSTEMTIME utc_st{}, local_st{}, now_local{};
    if (!parse_iso_to_utc_systemtime(iso, utc_st)) return false;
    if (!SystemTimeToTzSpecificLocalTime(nullptr, &utc_st, &local_st)) return false;
    GetLocalTime(&now_local);
    return local_st.wYear == now_local.wYear &&
           local_st.wMonth == now_local.wMonth &&
           local_st.wDay == now_local.wDay;
}

std::string format_bytes(uint64_t bytes) {
    if (bytes == 0) return "0 B";
    static const char* kUnits[] = {"B", "KB", "MB", "GB", "TB"};
    double val = static_cast<double>(bytes);
    int idx = 0;
    while (val >= 1024.0 && idx < 4) {
        val /= 1024.0;
        ++idx;
    }
    char buf[32];
    if (idx == 0) {
        std::snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
    } else {
        std::snprintf(buf, sizeof(buf), "%.1f %s", val, kUnits[idx]);
    }
    return buf;
}

std::string format_speed(uint64_t bytes_per_sec) {
    if (bytes_per_sec == 0) return "0 KB/s";
    return format_bytes(bytes_per_sec) + "/s";
}

std::string format_eta(uint64_t remaining_bytes, uint64_t speed) {
    if (speed == 0 || remaining_bytes == 0) return "--:--:--";
    uint64_t secs = (remaining_bytes + speed / 2) / speed;
    uint64_t h = secs / 3600;
    uint64_t m = (secs % 3600) / 60;
    uint64_t s = secs % 60;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02llu:%02llu:%02llu",
        static_cast<unsigned long long>(h),
        static_cast<unsigned long long>(m),
        static_cast<unsigned long long>(s));
    return buf;
}

std::string base64_encode(const std::string& input) {
    static constexpr char kTable[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((input.size() + 2) / 3) * 4);
    size_t i = 0;
    while (i + 2 < input.size()) {
        uint32_t v = (static_cast<uint8_t>(input[i]) << 16) |
                     (static_cast<uint8_t>(input[i + 1]) << 8) |
                     static_cast<uint8_t>(input[i + 2]);
        out.push_back(kTable[(v >> 18) & 0x3F]);
        out.push_back(kTable[(v >> 12) & 0x3F]);
        out.push_back(kTable[(v >> 6) & 0x3F]);
        out.push_back(kTable[v & 0x3F]);
        i += 3;
    }
    if (i + 1 == input.size()) {
        uint32_t v = static_cast<uint8_t>(input[i]) << 16;
        out.push_back(kTable[(v >> 18) & 0x3F]);
        out.push_back(kTable[(v >> 12) & 0x3F]);
        out.push_back('=');
        out.push_back('=');
    } else if (i + 2 == input.size()) {
        uint32_t v = (static_cast<uint8_t>(input[i]) << 16) | (static_cast<uint8_t>(input[i + 1]) << 8);
        out.push_back(kTable[(v >> 18) & 0x3F]);
        out.push_back(kTable[(v >> 12) & 0x3F]);
        out.push_back(kTable[(v >> 6) & 0x3F]);
        out.push_back('=');
    }
    return out;
}

} // namespace sdl
