#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace sdl::engine {

class Sha256 {
public:
    Sha256();
    void update(const void* data, size_t len);
    std::array<uint8_t, 32> finalize();
    std::string finalize_hex();

private:
    uint32_t state_[8]{};
    uint64_t bit_count_ = 0;
    uint8_t buffer_[64]{};
    size_t buffer_len_ = 0;

    void transform(const uint8_t block[64]);
};

std::string sha256_hex(const void* data, size_t len);
std::string sha256_hex(const std::string& text);
std::optional<std::string> sha256_file(const std::wstring& path, std::string* err = nullptr);
std::optional<std::string> normalize_sha256(const std::string& input, std::string* err = nullptr);

} // namespace sdl::engine
