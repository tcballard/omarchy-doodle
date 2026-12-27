#include "json.hpp"
#include "sketch.hpp"
#include "theme.hpp"
#include "ws_client.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <unistd.h>
#include <unordered_set>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::atomic<bool> g_interrupted{false};

void handle_sigint(int) {
    g_interrupted.store(true);
}

fs::path find_root() {
    if (const char* env = std::getenv("DOODLE_ROOT"); env && *env) {
        fs::path p(env);
        if (fs::is_regular_file(p / "examples/moonshot.json")) return p;
    }
    char buf[4096];
    ssize_t n = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        fs::path dir = fs::path(buf).parent_path();
        for (int i = 0; i < 4; ++i) {
            if (fs::is_regular_file(dir / "examples/moonshot.json")) return dir;
            if (!dir.has_parent_path() || dir == dir.parent_path()) break;
            dir = dir.parent_path();
        }
    }
    return fs::current_path();
}

void print_help() {
    std::cout
        << "usage: doodle-draw [-h] [--data DATA] [--ink INK] [--seconds SECONDS]\n"
        << "                   [--delay DELAY] [--again] [file]\n\n"
        << "Local whiteboard drawing client. Limited to drawing on a temporary stage.\n";
}

std::string trim(std::string_view s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return std::string(s.substr(a, b - a));
}

}  // namespace

int main(int argc, char** argv) {
    std::signal(SIGINT, handle_sigint);
    std::signal(SIGTERM, handle_sigint);

    fs::path root = find_root();
    fs::path file = root / "examples/moonshot.json";
    fs::path data_dir = doodle::user_home() / ".local/share/omarchy-whiteboard";
    std::optional<std::string> ink_arg;
    double seconds = 15.0;
    double delay = 3.0;
    bool again = false;
    bool positional_set = false;

    auto arg_error = [](const std::string& msg) -> int {
        std::cerr << "doodle-draw: error: " << msg << "\n";
        return 2;
    };

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            print_help();
            return 0;
        } else if (a == "--data") {
            if (++i >= argc) return arg_error("argument --data: expected one argument");
            data_dir = argv[i];
        } else if (a == "--ink") {
            if (++i >= argc) return arg_error("argument --ink: expected one argument");
            ink_arg = argv[i];
        } else if (a == "--seconds") {
            if (++i >= argc) return arg_error("argument --seconds: expected one argument");
            try { seconds = std::stod(argv[i]); } catch (...) { return arg_error("Invalid --seconds"); }
        } else if (a == "--delay") {
            if (++i >= argc) return arg_error("argument --delay: expected one argument");
            try { delay = std::stod(argv[i]); } catch (...) { return arg_error("Invalid --delay"); }
        } else if (a == "--again") {
            again = true;
        } else if (!a.empty() && a[0] != '-' && !positional_set) {
            file = a;
            positional_set = true;
        } else {
            return arg_error("unrecognized arguments: " + a);
        }
    }

    if (!(seconds >= 1.0 && seconds <= 600.0) || !(delay >= 0.0 && delay <= 300.0)) {
        return arg_error("Duration 1\xe2\x80\x93" "600 s, delay 0\xe2\x80\x93" "300 s");
    }

    try {
        std::vector<doodle::Stroke> rows;
        if (ink_arg) {
            std::string raw;
            if (*ink_arg == "-") {
                raw.resize(160001);
                std::cin.read(raw.data(), 160001);
                raw.resize(static_cast<size_t>(std::cin.gcount()));
            } else {
                std::ifstream in(*ink_arg);
                if (!in) {
                    std::cerr << "Check the sketch path and start ./whiteboard --stage first.\n";
                    return 1;
                }
                std::ostringstream ss;
                ss << in.rdbuf();
                raw = ss.str();
            }
            std::vector<std::string> lines;
            std::istringstream iss(raw);
            std::string line;
            while (std::getline(iss, line)) {
                std::string t = trim(line);
                if (!t.empty()) lines.push_back(std::move(t));
            }
            rows = doodle::compile_lines(lines);
        } else {
            std::ifstream in(file);
            if (!in) {
                std::cerr << "Check the sketch path and start ./whiteboard --stage first.\n";
                return 1;
            }
            std::ostringstream ss;
            ss << in.rdbuf();
            rows = doodle::validate_plan(doodle::Json::parse(ss.str()));
        }

        fs::path key_path = data_dir / "stage-session.json";
        std::ifstream kin(key_path);
        if (!kin) {
            std::cerr << "Check the sketch path and start ./whiteboard --stage first.\n";
            return 1;
        }
        std::ostringstream kss;
        kss << kin.rdbuf();
        doodle::Json key_j = doodle::Json::parse(kss.str());
        uint16_t port = static_cast<uint16_t>(key_j.at("port").as_int());
        std::string token = key_j.at("key").as_string();

        doodle::WsClient ws;
        ws.connect("127.0.0.1", port, "/sync", "http://127.0.0.1:" + std::to_string(port));

        doodle::Json join = doodle::Json::object();
        join.set("op", "join");
        join.set("token", token);
        ws.send_text(join.dump());

        auto hello_raw = ws.recv_text(5000);
        if (!hello_raw) throw std::runtime_error("No active stage");
        doodle::Json hello = doodle::Json::parse(*hello_raw);
        const doodle::Json* role_j = hello.find("role");
        if (!role_j || !role_j->is_string() || role_j->as_string() != "draw") {
            throw std::runtime_error("No active stage");
        }

        const doodle::Json& doc = hello.at("doc");
        if (!hello.at("active").as_array().empty()) {
            throw std::runtime_error("A pen is down. Wait for it to lift.");
        }
        const auto& items = doc.at("items").as_array();
        if (!items.empty()) {
            if (!again) {
                throw std::runtime_error(
                    "Stage has work on it. Use --again for a new take or restart the stage.");
            }
            bool manual_or_undo = static_cast<size_t>(doc.at("index").as_int()) != items.size();
            if (!manual_or_undo) {
                for (const auto& item : items) {
                    const doodle::Json* ag = item.find("agent");
                    bool is_agent = ag && ag->is_bool() && ag->as_bool();
                    if (!is_agent && item.at("tool").as_string() != "clear") {
                        manual_or_undo = true;
                        break;
                    }
                }
            }
            if (manual_or_undo) {
                throw std::runtime_error(
                    "Stage includes manual edits or undo history. Export, then restart the stage.");
            }
            doodle::Json clr = doodle::Json::object();
            clr.set("op", "clear");
            clr.set("rev", hello.at("rev").as_int());
            ws.send_text(clr.dump());
            auto resp_raw = ws.recv_text(5000);
            if (!resp_raw || doodle::Json::parse(*resp_raw).at("op").as_string() != "clear") {
                throw std::runtime_error("Board changed. Stopped.");
            }
        }

        std::printf("%zu strokes. Starting in %g s.\n", rows.size(), delay);
        std::fflush(stdout);
        if (delay > 0.0) {
            auto end_delay = std::chrono::steady_clock::now() +
                             std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                                 std::chrono::duration<double>(delay));
            while (std::chrono::steady_clock::now() < end_delay) {
                if (g_interrupted.load()) {
                    std::cerr << "Stopped.\n";
                    return 1;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        }

        auto events = doodle::schedule_events(rows, seconds, 60);
        std::unordered_set<std::string> our_ids;
        size_t confirmed = 0;

        auto drain_incoming = [&](int timeout_ms) {
            while (true) {
                auto raw = ws.recv_text(timeout_ms);
                if (!raw) break;
                timeout_ms = 0;
                doodle::Json msg = doodle::Json::parse(*raw);
                const std::string& op = msg.at("op").as_string();
                if (op == "error") {
                    throw std::runtime_error(msg.at("message").as_string());
                }
                if (op == "end" && our_ids.count(msg.at("id").as_string())) {
                    ++confirmed;
                }
            }
        };

        auto start = std::chrono::steady_clock::now();
        for (const auto& ev : events) {
            if (g_interrupted.load()) {
                std::cerr << "Stopped.\n";
                return 1;
            }
            auto due = start + std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                                   std::chrono::duration<double>(ev.stamp));
            while (true) {
                auto now = std::chrono::steady_clock::now();
                if (now >= due) break;
                auto wait_ms = std::chrono::duration_cast<std::chrono::milliseconds>(due - now).count();
                drain_incoming(static_cast<int>(std::min<int64_t>(wait_ms, 50)));
                if (g_interrupted.load()) {
                    std::cerr << "Stopped.\n";
                    return 1;
                }
            }
            if (ev.msg.at("op").as_string() == "start") {
                our_ids.insert(ev.msg.at("id").as_string());
            }
            ws.send_text(ev.msg.dump());
            drain_incoming(0);
        }

        auto confirm_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (confirmed < rows.size()) {
            auto now = std::chrono::steady_clock::now();
            if (now >= confirm_deadline) {
                throw std::runtime_error("Timed out waiting for stroke confirmation");
            }
            auto rem = std::chrono::duration_cast<std::chrono::milliseconds>(confirm_deadline - now).count();
            drain_incoming(static_cast<int>(std::min<int64_t>(rem, 100)));
        }

        double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::printf("%zu strokes confirmed in %.2fs. Your turn.\n", confirmed, elapsed);
        ws.close();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
