#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace doodle {

struct HttpRequest {
    std::string method;
    std::string path;
    std::vector<std::pair<std::string, std::string>> headers;  // lowercased header names

    std::vector<std::string> get_all(std::string_view lower_name) const;
    std::string get_first(std::string_view lower_name) const;
};

struct HttpResponse {
    int status = 200;
    std::string reason = "OK";
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;

    static HttpResponse simple(int status, std::string reason, std::string body,
                               std::string content_type = "text/plain; charset=utf-8");
};

// Extension seam for future v0.2.0 routes (pairing, Taildrop, etc.).
using ExtraHttpHandler = std::function<std::optional<HttpResponse>(const HttpRequest&)>;

class HttpWsServer {
public:
    using WsOpenFn = std::function<void(uint64_t peer_id)>;
    using WsMsgFn = std::function<void(uint64_t peer_id, std::string_view payload)>;
    using WsCloseFn = std::function<void(uint64_t peer_id)>;

    struct Config {
        std::string bind_host = "127.0.0.1";
        uint16_t port = 8770;
        std::unordered_set<std::string> allowed_hosts;
        std::filesystem::path web_dir;
        std::optional<std::filesystem::path> voice_dir;
        size_t max_ws_message = 9000000;
        size_t max_out_queue = 512;
        size_t max_out_bytes = 32000000;
    };

    explicit HttpWsServer(Config cfg);
    ~HttpWsServer();

    HttpWsServer(const HttpWsServer&) = delete;
    HttpWsServer& operator=(const HttpWsServer&) = delete;

    WsOpenFn on_ws_open;
    WsMsgFn on_ws_message;
    WsCloseFn on_ws_close;
    ExtraHttpHandler extra_http_handler;

    void start_listening();
    uint16_t bound_port() const noexcept { return bound_port_; }

    // Runs epoll event loop until request_stop() is called (or SIGINT/SIGTERM).
    void run();
    void request_stop();

    // Thread-safe wakeup to run a task on the event loop thread.
    void post(std::function<void()> fn);

    // Must be called on the event loop thread:
    uint64_t add_timer(std::chrono::milliseconds delay, std::function<void()> fn);
    void cancel_timer(uint64_t timer_id);

    void ws_send_text(uint64_t peer_id, std::string payload);
    void ws_close(uint64_t peer_id, uint16_t code, std::string reason);

private:
    struct Conn;

    Config cfg_;
    int epoll_fd_ = -1;
    int listen_fd_ = -1;
    int wake_fd_ = -1;
    int sig_fd_ = -1;
    uint16_t bound_port_ = 0;
    bool running_ = false;
    bool stop_requested_ = false;
    uint64_t next_peer_id_ = 1;
    uint64_t next_timer_id_ = 1;

    std::unordered_map<int, std::unique_ptr<Conn>> conns_by_fd_;
    std::unordered_map<uint64_t, int> fd_by_peer_;

    std::mutex post_mu_;
    std::vector<std::function<void()>> posted_;

    struct Timer {
        std::chrono::steady_clock::time_point due;
        uint64_t id;
        std::function<void()> fn;
    };
    std::vector<Timer> timers_;

    void accept_ready();
    void handle_readable(Conn& c);
    void handle_writable(Conn& c);
    void handle_http(Conn& c);
    void handle_ws_frames(Conn& c);
    void queue_raw_write(Conn& c, std::string data, bool count_as_ws_msg);
    void close_conn(int fd, bool notify);
    void update_epoll(Conn& c);
    void drain_posted();
    void run_due_timers();
    void check_ws_health();
    HttpResponse route_http(const HttpRequest& req);
    static std::string make_ws_frame(uint8_t opcode, std::string_view payload);
    static std::string format_http_response(const HttpResponse& res);
};

}  // namespace doodle
