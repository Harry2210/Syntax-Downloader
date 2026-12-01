#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace sdl {

std::wstring utf8_to_wide(const std::string& utf8);
std::string wide_to_utf8(const std::wstring& wide);

std::string to_lower_ascii(std::string s);
std::string to_upper_ascii(std::string s);
bool iequals_ascii(const std::string& a, const std::string& b);
std::string trim_ascii(const std::string& s);

std::string percent_decode(const std::string& value);
std::string basename_utf8(const std::string& path);
std::string sanitize_filename(const std::string& filename);

std::string new_uuid_v4();
std::string now_iso_utc();
std::optional<int64_t> parse_iso_utc_epoch_ms(const std::string& iso);
std::string format_local_datetime(const std::string& iso);
bool is_iso_same_local_day_today(const std::string& iso);

std::string format_bytes(uint64_t bytes);
std::string format_speed(uint64_t bytes_per_sec);
std::string format_eta(uint64_t remaining_bytes, uint64_t speed);
std::string base64_encode(const std::string& input);

} // namespace sdl
