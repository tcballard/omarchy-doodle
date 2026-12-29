#include "crypto.hpp"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <stdexcept>
#include <sys/random.h>
#include <unistd.h>

namespace doodle {

std::vector<uint8_t> random_bytes(size_t count) {
    std::vector<uint8_t> out(count);
    size_t got = 0;
    while (got < count) {
        ssize_t n = ::getrandom(out.data() + got, count - got, 0);
        if (n > 0) {
            got += static_cast<size_t>(n);
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else {
            int fd = ::open("/dev/urandom", O_RDONLY | O_CLOEXEC);
            if (fd < 0) throw std::runtime_error("Cannot obtain cryptographic randomness");
            while (got < count) {
                ssize_t r = ::read(fd, out.data() + got, count - got);
                if (r > 0) {
                    got += static_cast<size_t>(r);
                } else if (r < 0 && errno == EINTR) {
                    continue;
                } else {
                    ::close(fd);
                    throw std::runtime_error("Failed reading /dev/urandom");
                }
            }
            ::close(fd);
        }
    }
    return out;
}

std::string token_hex(size_t nbytes) {
    static constexpr char kHex[] = "0123456789abcdef";
    auto bytes = random_bytes(nbytes);
    std::string out;
    out.reserve(nbytes * 2);
    for (uint8_t b : bytes) {
        out.push_back(kHex[b >> 4]);
        out.push_back(kHex[b & 0x0F]);
    }
    return out;
}

std::string token_urlsafe(size_t nbytes) {
    static constexpr char kUrl[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    auto bytes = random_bytes(nbytes);
    std::string out;
    out.reserve((nbytes * 4 + 2) / 3);
    size_t i = 0;
    while (i + 3 <= bytes.size()) {
        uint32_t v = (static_cast<uint32_t>(bytes[i]) << 16) |
                     (static_cast<uint32_t>(bytes[i + 1]) << 8) |
                     static_cast<uint32_t>(bytes[i + 2]);
        out.push_back(kUrl[(v >> 18) & 63]);
        out.push_back(kUrl[(v >> 12) & 63]);
        out.push_back(kUrl[(v >> 6) & 63]);
        out.push_back(kUrl[v & 63]);
        i += 3;
    }
    if (i < bytes.size()) {
        uint32_t v = static_cast<uint32_t>(bytes[i]) << 16;
        if (i + 1 < bytes.size()) v |= static_cast<uint32_t>(bytes[i + 1]) << 8;
        out.push_back(kUrl[(v >> 18) & 63]);
        out.push_back(kUrl[(v >> 12) & 63]);
        if (i + 1 < bytes.size()) out.push_back(kUrl[(v >> 6) & 63]);
    }
    return out;
}

bool constant_time_equal(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) return false;
    volatile uint8_t diff = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        diff = static_cast<uint8_t>(diff | (static_cast<uint8_t>(a[i]) ^ static_cast<uint8_t>(b[i])));
    }
    return diff == 0;
}

std::array<uint8_t, 20> sha1(std::string_view data) noexcept {
    auto rotl = [](uint32_t x, uint32_t n) noexcept -> uint32_t {
        return (x << n) | (x >> (32 - n));
    };

    uint32_t h0 = 0x67452301u;
    uint32_t h1 = 0xEFCDAB89u;
    uint32_t h2 = 0x98BADCFEu;
    uint32_t h3 = 0x10325476u;
    uint32_t h4 = 0xC3D2E1F0u;

    uint64_t bit_len = static_cast<uint64_t>(data.size()) * 8u;
    size_t padded_len = ((data.size() + 9 + 63) / 64) * 64;
    std::vector<uint8_t> msg(padded_len, 0);
    if (!data.empty()) std::memcpy(msg.data(), data.data(), data.size());
    msg[data.size()] = 0x80;
    for (int i = 0; i < 8; ++i) {
        msg[padded_len - 1 - static_cast<size_t>(i)] = static_cast<uint8_t>((bit_len >> (i * 8)) & 0xFFu);
    }

    uint32_t w[80];
    for (size_t offset = 0; offset < padded_len; offset += 64) {
        for (int i = 0; i < 16; ++i) {
            size_t j = offset + static_cast<size_t>(i) * 4;
            w[i] = (static_cast<uint32_t>(msg[j]) << 24) |
                   (static_cast<uint32_t>(msg[j + 1]) << 16) |
                   (static_cast<uint32_t>(msg[j + 2]) << 8) |
                   static_cast<uint32_t>(msg[j + 3]);
        }
        for (int i = 16; i < 80; ++i) {
            w[i] = rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        }
        uint32_t a = h0, b = h1, c = h2, d = h3, e = h4;
        for (int i = 0; i < 80; ++i) {
            uint32_t f = 0, k = 0;
            if (i < 20) {
                f = (b & c) | ((~b) & d);
                k = 0x5A827999u;
            } else if (i < 40) {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1u;
            } else if (i < 60) {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDCu;
            } else {
                f = b ^ c ^ d;
                k = 0xCA62C1D6u;
            }
            uint32_t temp = rotl(a, 5) + f + e + k + w[i];
            e = d;
            d = c;
            c = rotl(b, 30);
            b = a;
            a = temp;
        }
        h0 += a;
        h1 += b;
        h2 += c;
        h3 += d;
        h4 += e;
    }

    std::array<uint8_t, 20> digest{};
    uint32_t hs[5] = {h0, h1, h2, h3, h4};
    for (int i = 0; i < 5; ++i) {
        digest[static_cast<size_t>(i) * 4] = static_cast<uint8_t>((hs[i] >> 24) & 0xFFu);
        digest[static_cast<size_t>(i) * 4 + 1] = static_cast<uint8_t>((hs[i] >> 16) & 0xFFu);
        digest[static_cast<size_t>(i) * 4 + 2] = static_cast<uint8_t>((hs[i] >> 8) & 0xFFu);
        digest[static_cast<size_t>(i) * 4 + 3] = static_cast<uint8_t>(hs[i] & 0xFFu);
    }
    return digest;
}

std::string base64_encode(std::span<const uint8_t> data) {
    static constexpr char kB64[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((data.size() + 2) / 3) * 4);
    size_t i = 0;
    while (i + 3 <= data.size()) {
        uint32_t v = (static_cast<uint32_t>(data[i]) << 16) |
                     (static_cast<uint32_t>(data[i + 1]) << 8) |
                     static_cast<uint32_t>(data[i + 2]);
        out.push_back(kB64[(v >> 18) & 63]);
        out.push_back(kB64[(v >> 12) & 63]);
        out.push_back(kB64[(v >> 6) & 63]);
        out.push_back(kB64[v & 63]);
        i += 3;
    }
    if (i < data.size()) {
        uint32_t v = static_cast<uint32_t>(data[i]) << 16;
        if (i + 1 < data.size()) v |= static_cast<uint32_t>(data[i + 1]) << 8;
        out.push_back(kB64[(v >> 18) & 63]);
        out.push_back(kB64[(v >> 12) & 63]);
        out.push_back(i + 1 < data.size() ? kB64[(v >> 6) & 63] : '=');
        out.push_back('=');
    }
    return out;
}

bool base64_decode_strict(std::string_view input, std::vector<uint8_t>& out) {
    out.clear();
    if (input.size() % 4 != 0) return false;
    auto val = [](char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+') return 62;
        if (c == '/') return 63;
        return -1;
    };
    out.reserve((input.size() / 4) * 3);
    for (size_t i = 0; i < input.size(); i += 4) {
        int a = val(input[i]);
        int b = val(input[i + 1]);
        if (a < 0 || b < 0) return false;
        char c2 = input[i + 2];
        char c3 = input[i + 3];
        if (c2 == '=' && c3 == '=') {
            if (i + 4 != input.size()) return false;
            out.push_back(static_cast<uint8_t>((a << 2) | (b >> 4)));
        } else if (c3 == '=') {
            if (i + 4 != input.size()) return false;
            int c = val(c2);
            if (c < 0) return false;
            out.push_back(static_cast<uint8_t>((a << 2) | (b >> 4)));
            out.push_back(static_cast<uint8_t>(((b & 0x0F) << 4) | (c >> 2)));
        } else {
            int c = val(c2);
            int d = val(c3);
            if (c < 0 || d < 0) return false;
            out.push_back(static_cast<uint8_t>((a << 2) | (b >> 4)));
            out.push_back(static_cast<uint8_t>(((b & 0x0F) << 4) | (c >> 2)));
            out.push_back(static_cast<uint8_t>(((c & 0x03) << 6) | d));
        }
    }
    return true;
}

}  // namespace doodle
