#include "theme.hpp"

#include <cstdlib>
#include <fstream>
#include <pwd.h>
#include <string_view>
#include <unistd.h>
#include <unordered_map>

namespace doodle {

std::filesystem::path user_home() {
    if (const char* h = std::getenv("HOME"); h && *h) {
        return std::filesystem::path(h);
    }
    if (struct passwd* pw = ::getpwuid(::getuid()); pw && pw->pw_dir) {
        return std::filesystem::path(pw->pw_dir);
    }
    return std::filesystem::path("/");
}

namespace {

bool is_hex6(std::string_view s) {
    if (s.size() != 7 || s[0] != '#') return false;
    for (size_t i = 1; i < 7; ++i) {
        char c = s[i];
        bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        if (!ok) return false;
    }
    return true;
}

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) {
        s.remove_suffix(1);
    }
    return s;
}

bool parse_simple_toml(const std::filesystem::path& path,
                       std::unordered_map<std::string, std::string>& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::string line;
    bool in_root = true;
    while (std::getline(in, line)) {
        std::string_view sv = trim(line);
        if (sv.empty() || sv.front() == '#') continue;
        if (sv.front() == '[') {
            in_root = false;
            continue;
        }
        if (!in_root) continue;
        size_t eq = sv.find('=');
        if (eq == std::string_view::npos) return false;
        std::string_view key = trim(sv.substr(0, eq));
        std::string_view val = trim(sv.substr(eq + 1));
        if (key.empty() || val.size() < 2) continue;
        char q = val.front();
        if (q != '"' && q != '\'') continue;
        size_t close = val.find(q, 1);
        if (close == std::string_view::npos) return false;
        std::string_view rest = trim(val.substr(close + 1));
        if (!rest.empty() && rest.front() != '#') return false;
        out[std::string(key)] = std::string(val.substr(1, close - 1));
    }
    return true;
}

}  // namespace

std::string device_theme_for_home(const std::filesystem::path& home) {
    const std::filesystem::path roots[2] = {home / ".local/state", home / ".config"};
    static constexpr const char* kKeys[5] = {"background", "foreground", "accent", "green", "red"};
    for (const auto& root : roots) {
        std::unordered_map<std::string, std::string> kv;
        if (!parse_simple_toml(root / "omarchy/current/theme/colors.toml", kv)) continue;
        auto fg_it = kv.find("foreground");
        if (fg_it == kv.end()) continue;
        std::string result;
        result.reserve(30);
        bool valid = true;
        for (const char* k : kKeys) {
            auto it = kv.find(k);
            const std::string& col = (it != kv.end()) ? it->second : fg_it->second;
            if (!is_hex6(col)) {
                valid = false;
                break;
            }
            result.append(col.data() + 1, 6);
        }
        if (valid) return result;
    }
    return "";
}

std::string device_theme() {
    return device_theme_for_home(user_home());
}

}  // namespace doodle
