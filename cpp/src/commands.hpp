#pragma once

#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace doodle {

struct CommandError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

constexpr std::string_view kCommandHint =
    "Try \xe2\x80\x9c" "Draw a blue circle on the left\xe2\x80\x9d, "
    "\xe2\x80\x9c" "Add a green arrow\xe2\x80\x9d or "
    "\xe2\x80\x9c" "Draw the Omarchy logo\xe2\x80\x9d.";

std::vector<std::string> interpret_commands(std::string_view request,
                                            const std::filesystem::path& assets_dir);

}  // namespace doodle
