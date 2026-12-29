#include "commands.hpp"
#include "json.hpp"
#include "sketch.hpp"
#include "theme.hpp"

#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: doodle-diff-cli <commands|compile|theme|plan> [arg]\n";
        return 2;
    }
    std::string mode = argv[1];
    std::ostringstream ss;
    ss << std::cin.rdbuf();
    std::string input = ss.str();

    try {
        if (mode == "commands") {
            fs::path assets = (argc >= 3) ? fs::path(argv[2]) : fs::path("assets");
            doodle::Json req = doodle::Json::parse(input);
            auto cmds = doodle::interpret_commands(req.as_string(), assets);
            doodle::Json out = doodle::Json::array();
            for (const auto& c : cmds) out.push_back(c);
            std::cout << out.dump() << "\n";
        } else if (mode == "compile") {
            doodle::Json arr = doodle::Json::parse(input);
            std::vector<std::string> lines;
            for (const auto& x : arr.as_array()) lines.push_back(x.as_string());
            auto strokes = doodle::compile_lines(lines);
            doodle::Json out = doodle::Json::array();
            for (const auto& s : strokes) out.push_back(s.to_json());
            std::cout << out.dump() << "\n";
        } else if (mode == "plan") {
            auto strokes = doodle::validate_plan(doodle::Json::parse(input));
            doodle::Json out = doodle::Json::array();
            for (const auto& s : strokes) out.push_back(s.to_json());
            std::cout << out.dump() << "\n";
        } else if (mode == "theme") {
            fs::path home = (argc >= 3) ? fs::path(argv[2]) : doodle::user_home();
            std::cout << doodle::device_theme_for_home(home) << "\n";
        } else {
            std::cerr << "Unknown mode: " << mode << "\n";
            return 2;
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
