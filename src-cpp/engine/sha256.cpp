#include "engine/sha256.hpp"
#include "core/utf8.hpp"
#include "win32/win32_file.hpp"

#include <cstdio>
#include <cstring>
#include <vector>

namespace sdl::engine {

namespace {
constexpr uint32_t kRoundConstants[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

inline uint32_t rotr(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (32 - n));
}
} // namespace

Sha256::Sha256() {
    state_[0] = 0x6a09e667u;
    state_[1] = 0xbb67ae85u;
    state_[2] = 0x3c6ef372u;
    state_[3] = 0xa54ff53au;
    state_[4] = 0x510e527fu;
    state_[5] = 0x9b05688cu;
    state_[6] = 0x1f83d9abu;
    state_[7] = 0x5be0cd19u;
}

void Sha256::transform(const uint8_t block[64]) {
    uint32_t w[64]{};
    for (int i = 0; i < 16; ++i) {
        w[i] = (static_cast<uint32_t>(block[i * 4]) << 24) |
               (static_cast<uint32_t>(block[i * 4 + 1]) << 16) |
               (static_cast<uint32_t>(block[i * 4 + 2]) << 8) |
               static_cast<uint32_t>(block[i * 4 + 3]);
    }
    for (int i = 16; i < 64; ++i) {
        uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    uint32_t a = state_[0];
    uint32_t b = state_[1];
    uint32_t c = state_[2];
    uint32_t d = state_[3];
    uint32_t e = state_[4];
    uint32_t f = state_[5];
    uint32_t g = state_[6];
    uint32_t h = state_[7];

    for (int i = 0; i < 64; ++i) {
        uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t temp1 = h + S1 + ch + kRoundConstants[i] + w[i];
        uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t temp2 = S0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 + temp2;
    }

    state_[0] += a;
    state_[1] += b;
    state_[2] += c;
    state_[3] += d;
    state_[4] += e;
    state_[5] += f;
    state_[6] += g;
    state_[7] += h;
}

void Sha256::update(const void* data, size_t len) {
    const auto* ptr = static_cast<const uint8_t*>(data);
    bit_count_ += static_cast<uint64_t>(len) * 8ULL;

    if (buffer_len_ > 0) {
        size_t space = 64 - buffer_len_;
        size_t copy = len < space ? len : space;
        std::memcpy(buffer_ + buffer_len_, ptr, copy);
        buffer_len_ += copy;
        ptr += copy;
        len -= copy;
        if (buffer_len_ == 64) {
            transform(buffer_);
            buffer_len_ = 0;
        }
    }
    while (len >= 64) {
        transform(ptr);
        ptr += 64;
        len -= 64;
    }
    if (len > 0) {
        std::memcpy(buffer_, ptr, len);
        buffer_len_ = len;
    }
}

std::array<uint8_t, 32> Sha256::finalize() {
    buffer_[buffer_len_++] = 0x80;
    if (buffer_len_ > 56) {
        std::memset(buffer_ + buffer_len_, 0, 64 - buffer_len_);
        transform(buffer_);
        buffer_len_ = 0;
    }
    std::memset(buffer_ + buffer_len_, 0, 56 - buffer_len_);
    for (int i = 0; i < 8; ++i) {
        buffer_[56 + i] = static_cast<uint8_t>((bit_count_ >> ((7 - i) * 8)) & 0xFF);
    }
    transform(buffer_);

    std::array<uint8_t, 32> digest{};
    for (int i = 0; i < 8; ++i) {
        digest[i * 4] = static_cast<uint8_t>((state_[i] >> 24) & 0xFF);
        digest[i * 4 + 1] = static_cast<uint8_t>((state_[i] >> 16) & 0xFF);
        digest[i * 4 + 2] = static_cast<uint8_t>((state_[i] >> 8) & 0xFF);
        digest[i * 4 + 3] = static_cast<uint8_t>(state_[i] & 0xFF);
    }
    return digest;
}

std::string Sha256::finalize_hex() {
    auto digest = finalize();
    std::string out;
    out.reserve(64);
    char hex[3];
    for (uint8_t b : digest) {
        std::snprintf(hex, sizeof(hex), "%02x", b);
        out += hex;
    }
    return out;
}

std::string sha256_hex(const void* data, size_t len) {
    Sha256 hasher;
    hasher.update(data, len);
    return hasher.finalize_hex();
}

std::string sha256_hex(const std::string& text) {
    return sha256_hex(text.data(), text.size());
}

std::optional<std::string> sha256_file(const std::wstring& path, std::string* err) {
    win32::Win32File file;
    if (!file.open(path, win32::Win32File::OpenMode::ReadExisting, false, err)) {
        return std::nullopt;
    }
    Sha256 hasher;
    std::vector<uint8_t> buf(256 * 1024);
    while (true) {
        size_t got = 0;
        if (!file.read_seq(buf.data(), buf.size(), got, err)) {
            return std::nullopt;
        }
        if (got == 0) break;
        hasher.update(buf.data(), got);
    }
    return hasher.finalize_hex();
}

std::optional<std::string> normalize_sha256(const std::string& input, std::string* err) {
    std::string v = to_lower_ascii(trim_ascii(input));
    if (v.empty()) return std::string{};
    if (v.size() != 64) {
        if (err) *err = "The expected SHA-256 value must be 64 hexadecimal characters";
        return std::nullopt;
    }
    for (char c : v) {
        bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        if (!ok) {
            if (err) *err = "The expected SHA-256 value must be 64 hexadecimal characters";
            return std::nullopt;
        }
    }
    return v;
}

} // namespace sdl::engine
