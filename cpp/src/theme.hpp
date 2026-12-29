#pragma once

#include <filesystem>
#include <string>

namespace doodle {

std::filesystem::path user_home();
std::string device_theme();
std::string device_theme_for_home(const std::filesystem::path& home);

}  // namespace doodle
