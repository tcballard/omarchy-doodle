#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace doodle {

std::vector<uint8_t> random_bytes(size_t count);
std::string token_urlsafe(size_t nbytes = 32);
std::string token_hex(size_t nbytes = 12);
bool constant_time_equal(std::string_view a, std::string_view b) noexcept;

std::array<uint8_t, 20> sha1(std::string_view data) noexcept;
std::string base64_encode(std::span<const uint8_t> data);
bool base64_decode_strict(std::string_view input, std::vector<uint8_t>& out);

}  // namespace doodle
