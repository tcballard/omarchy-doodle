#include "assistant.hpp"
#include "board.hpp"
#include "crypto.hpp"
#include "http_ws.hpp"
#include "json.hpp"
#include "theme.hpp"

#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

namespace {

constexpr const char* kHost = "127.0.0.1";
constexpr const char* kAppHost = "doodle.localhost";

fs::path find_root() {
    if (const char* env = std::getenv("DOODLE_ROOT"); env && *env) {
        fs::path p(env);
        if (fs::is_regular_file(p / "web/index.html")) return p;
    }
    char buf[4096];
    ssize_t n = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        fs::path dir = fs::path(buf).parent_path();
        for (int i = 0; i < 4; ++i) {
            if (fs::is_regular_file(dir / "web/index.html")) return dir;
            if (!dir.has_parent_path() || dir == dir.parent_path()) break;
            dir = dir.parent_path();
        }
    }
    fs::path cwd = fs::current_path();
    if (fs::is_regular_file(cwd / "web/index.html")) return cwd;
    return cwd;
}

void print_help() {
    std::cout
        << "usage: doodle-host [-h] [--data DATA] [--port PORT] [--open] [--app]\n"
        << "                   [--windowed] [--voice-dir VOICE_DIR] [--stage]\n"
        << "                   [--stage-from BOARD_JSON] [--agent]\n"
        << "                   [--whisper-model WHISPER_MODEL]\n\n"
        << "Doodle 0.2.0 (native C++20). Desktop drawing on this computer.\n";
}

pid_t spawn_detached_or_child(const std::vector<std::string>& args) {
    auto exe = doodle::which_executable(args[0]);
    if (!exe) return -1;
    std::vector<char*> argv;
    argv.reserve(args.size() + 1);
    for (const auto& a : args) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);

    pid_t pid = ::fork();
    if (pid == 0) {
        sigset_t empty;
        sigemptyset(&empty);
        ::pthread_sigmask(SIG_SETMASK, &empty, nullptr);
        ::execv(exe->c_str(), argv.data());
        _exit(127);
    }
    return pid;
}

}  // namespace

int main(int argc, char** argv) {
    fs::path root = find_root();
    fs::path data_dir = doodle::user_home() / ".local/share/omarchy-whiteboard";
    int port = 8770;
    bool do_open = false;
    bool app_mode = false;
    bool windowed = false;
    bool stage_mode = false;
    bool agent_mode = false;
    std::optional<fs::path> stage_from;
    fs::path voice_dir =
        (std::getenv("WHITEBOARD_VOICE_DIR") && *std::getenv("WHITEBOARD_VOICE_DIR"))
            ? fs::path(std::getenv("WHITEBOARD_VOICE_DIR"))
            : (root / "voice");
    std::optional<fs::path> whisper_model;
    if (const char* wm = std::getenv("WHITEBOARD_WHISPER_MODEL"); wm && *wm) {
        whisper_model = fs::path(wm);
    }

    auto arg_error = [](const std::string& msg) -> int {
        std::cerr << "doodle-host: error: " << msg << "\n";
        return 2;
    };

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "-h" || a == "--help" || a == "--smoke-test") {
            print_help();
            return 0;
        } else if (a == "--device-theme") {
            std::cout << doodle::device_theme() << "\n";
            return 0;
        } else if (a == "--data") {
            if (++i >= argc) return arg_error("argument --data: expected one argument");
            data_dir = argv[i];
        } else if (a == "--port") {
            if (++i >= argc) return arg_error("argument --port: expected one argument");
            try {
                size_t pos = 0;
                std::string s(argv[i]);
                port = std::stoi(s, &pos);
                if (pos != s.size()) return arg_error("Invalid host port");
            } catch (...) {
                return arg_error("Invalid host port");
            }
        } else if (a == "--open") {
            do_open = true;
        } else if (a == "--app") {
            app_mode = true;
        } else if (a == "--windowed") {
            windowed = true;
        } else if (a == "--voice-dir") {
            if (++i >= argc) return arg_error("argument --voice-dir: expected one argument");
            voice_dir = argv[i];
        } else if (a == "--stage") {
            stage_mode = true;
        } else if (a == "--stage-from") {
            if (++i >= argc) return arg_error("argument --stage-from: expected one argument");
            stage_from = fs::path(argv[i]);
        } else if (a == "--agent") {
            agent_mode = true;
        } else if (a == "--whisper-model") {
            if (++i >= argc) return arg_error("argument --whisper-model: expected one argument");
            whisper_model = fs::path(argv[i]);
        } else {
            return arg_error("unrecognized arguments: " + a);
        }
    }

    if (windowed && !app_mode) return arg_error("--windowed requires --app");
    if (stage_from && !stage_mode) return arg_error("--stage-from requires --stage");
    if (port < 1 || port > 65535) return arg_error("Invalid host port");

    ::umask(0077);
    std::error_code ec;
    fs::create_directories(data_dir, ec);
    ::chmod(data_dir.c_str(), 0700);

    int lock_fd = ::open((data_dir / "lock").c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
    if (lock_fd < 0 || ::flock(lock_fd, LOCK_EX | LOCK_NB) != 0) {
        std::cerr << "Another Doodle instance is already using " << data_dir << "\n";
        if (lock_fd >= 0) ::close(lock_fd);
        return 1;
    }

    fs::path stage_dir;
    fs::path board_path = data_dir / "board.json";
    if (stage_mode) {
        std::string tmpl = (data_dir / "stage-XXXXXX").string();
        std::vector<char> buf(tmpl.begin(), tmpl.end());
        buf.push_back('\0');
        char* res = ::mkdtemp(buf.data());
        if (!res) {
            std::cerr << "Failed to create temporary stage directory\n";
            ::close(lock_fd);
            return 1;
        }
        stage_dir = res;
        board_path = stage_dir / "board.json";
        if (stage_from) {
            fs::copy_file(*stage_from, board_path, fs::copy_options::overwrite_existing);
        }
    }

    try {
        doodle::Board board(board_path);
        fs::path keyfile = data_dir / "stage-session.json";
        if (stage_mode) {
            board.agent_key = doodle::token_urlsafe(32);
            if (!stage_from) {
                board.doc.name = agent_mode ? "Untitled" : "Flight plan";
            }
        }

        bool has_voice =
            fs::is_regular_file(voice_dir / "tinyasr.wasm") &&
            fs::is_regular_file(voice_dir / "silero_vad.onnx.gz") &&
            fs::is_regular_file(voice_dir / "en-ru-uk.tzf.gz");
        if (has_voice) board.voice_dir = voice_dir;

        doodle::HttpWsServer::Config cfg;
        cfg.bind_host = kHost;
        cfg.port = static_cast<uint16_t>(port);
        cfg.allowed_hosts.insert(std::string(kHost) + ":" + std::to_string(port));
        if (app_mode) {
            cfg.allowed_hosts.insert(std::string(kAppHost) + ":" + std::to_string(port));
        }
        cfg.web_dir = root / "web";
        cfg.voice_dir = board.voice_dir;

        doodle::HttpWsServer server(std::move(cfg));
        doodle::Assistant assistant(board, server, root / "assets", whisper_model, agent_mode);
        board.assistant = &assistant;

        board.on_send = [&server](uint64_t pid, std::string raw) {
            server.ws_send_text(pid, std::move(raw));
        };
        board.on_close = [&server](uint64_t pid, uint16_t code, std::string reason) {
            server.ws_close(pid, code, std::move(reason));
        };
        if (app_mode) {
            board.exit_app = [&server]() { server.request_stop(); };
        }

        // Background debounced atomic persistence
        bool save_scheduled = false;
        bool save_in_flight = false;
        std::thread save_thread;

        std::function<void()> trigger_save;
        trigger_save = [&]() {
            if (!board.dirty || save_in_flight) return;
            save_scheduled = false;
            board.dirty = false;
            save_in_flight = true;
            uint64_t rev = board.serial;
            std::string snapshot = board.doc.to_json_string();
            fs::path target = board.path;
            if (save_thread.joinable()) save_thread.join();
            save_thread = std::thread([&server, &board, &save_in_flight, &save_scheduled,
                                       &trigger_save, rev, target, snapshot = std::move(snapshot)]() {
                bool ok = doodle::atomic_save_file(target, snapshot);
                server.post([&server, &board, &save_in_flight, &save_scheduled, &trigger_save,
                             rev, ok]() {
                    save_in_flight = false;
                    if (!ok) {
                        board.failed = true;
                        doodle::Json err = doodle::Json::object();
                        err.set("op", "error");
                        err.set("message", "Could not save. Export a copy now.");
                        board.emit(err);
                        board.dirty = true;
                        if (!save_scheduled) {
                            save_scheduled = true;
                            server.add_timer(std::chrono::milliseconds(2000), trigger_save);
                        }
                    } else {
                        board.failed = false;
                        doodle::Json saved = doodle::Json::object();
                        saved.set("op", "saved");
                        saved.set("rev", static_cast<int64_t>(rev));
                        board.emit(saved);
                        if (board.dirty && !save_scheduled) {
                            save_scheduled = true;
                            server.add_timer(std::chrono::milliseconds(90), trigger_save);
                        }
                    }
                });
            });
        };

        board.on_dirty = [&]() {
            if (!save_scheduled && !save_in_flight) {
                save_scheduled = true;
                server.add_timer(std::chrono::milliseconds(90), trigger_save);
            }
        };

        server.on_ws_open = [&board, &server](uint64_t pid) {
            board.peer_connected(pid);
            server.add_timer(std::chrono::seconds(10), [&board, &server, pid]() {
                auto it = board.peers.find(pid);
                if (it != board.peers.end() && it->second.role == "new") {
                    server.ws_close(pid, 1000, "");
                }
            });
        };
        server.on_ws_message = [&board](uint64_t pid, std::string_view raw) {
            board.handle_raw_message(pid, raw);
        };
        server.on_ws_close = [&board](uint64_t pid) {
            board.peer_disconnected(pid);
        };

        std::cout << "On-device drawing enabled. "
                  << (has_voice ? "TinyASR installed." : "Run ./setup-voice for local speech.")
                  << "\n";
        if (agent_mode) {
            std::cout << "Agent enabled. Whisper fallback "
                      << (assistant.has_whisper_mic() ? "ready" : "off") << "\n";
        }

        server.start_listening();

        std::string url = std::string("http://") + (app_mode ? kAppHost : kHost) + ":" +
                          std::to_string(port) + "/#" + board.master;
        if (stage_mode) {
            doodle::Json kf = doodle::Json::object();
            kf.set("port", port);
            kf.set("key", *board.agent_key);
            doodle::atomic_save_file(keyfile, kf.dump());
            std::cout << "Rehearsal only. Run ./draw in a second terminal. Export before stopping.\n";
        }
        if (!app_mode) {
            std::cout << "Private host " << url << std::endl;
        }

        pid_t browser_pid = -1;
        std::thread browser_waiter;
        if (app_mode) {
            std::vector<std::string> bargs = {
                "chromium",
                "--user-data-dir=" + fs::weakly_canonical(data_dir / "browser").string(),
                "--no-first-run",
                "--no-default-browser-check",
                "--disable-background-networking",
                "--no-proxy-server",
                "--disable-background-mode",
            };
            if (!windowed) bargs.push_back("--start-fullscreen");
            bargs.push_back("--app=" + url);
            browser_pid = spawn_detached_or_child(bargs);
            if (browser_pid > 0) {
                browser_waiter = std::thread([browser_pid, &server]() {
                    int st = 0;
                    while (::waitpid(browser_pid, &st, 0) < 0 && errno == EINTR) {}
                    server.request_stop();
                });
            }
        } else if (do_open) {
            spawn_detached_or_child({"xdg-open", url});
        }

        server.run();

        // Clean shutdown
        assistant.shutdown();
        if (browser_pid > 0) {
            ::kill(browser_pid, SIGTERM);
            if (browser_waiter.joinable()) browser_waiter.join();
        }
        if (stage_mode) {
            fs::remove(keyfile, ec);
        }
        if (save_thread.joinable()) save_thread.join();
        if (stage_mode) {
            fs::remove_all(stage_dir, ec);
        } else {
            doodle::atomic_save_file(board.path, board.doc.to_json_string());
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        if (!stage_dir.empty()) fs::remove_all(stage_dir, ec);
        ::close(lock_fd);
        return 1;
    }

    ::close(lock_fd);
    return 0;
}
