#include "http_ws.hpp"
#include "crypto.hpp"
#include "theme.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <deque>
#include <fcntl.h>
#include <fstream>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sstream>
#include <stdexcept>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <unistd.h>

namespace doodle {

namespace {

constexpr const char* kCspBase =
    "default-src 'none'; worker-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; "
    "img-src data: blob:; connect-src 'self'; base-uri 'none'; frame-ancestors 'none'; form-action 'none'";

constexpr const char* kCspSpeech =
    "default-src 'none'; worker-src 'self'; script-src 'self' 'wasm-unsafe-eval'; style-src 'self' 'unsafe-inline'; "
    "img-src data: blob:; connect-src 'self'; base-uri 'none'; frame-ancestors 'none'; form-action 'none'";

constexpr const char* kWsGuid = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

std::string to_lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

std::string trim(std::string_view s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return std::string(s.substr(a, b - a));
}

bool set_nonblocking(int fd) {
    int flags = ::fcntl(fd, F_GETFL, 0);
    if (flags < 0) return false;
    return ::fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

std::optional<std::string> read_file_bytes(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return std::nullopt;
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

}  // namespace

std::vector<std::string> HttpRequest::get_all(std::string_view lower_name) const {
    std::vector<std::string> out;
    for (const auto& [k, v] : headers) {
        if (k == lower_name) out.push_back(v);
    }
    return out;
}

std::string HttpRequest::get_first(std::string_view lower_name) const {
    for (const auto& [k, v] : headers) {
        if (k == lower_name) return v;
    }
    return "";
}

HttpResponse HttpResponse::simple(int status, std::string reason, std::string body,
                                  std::string content_type) {
    HttpResponse r;
    r.status = status;
    r.reason = std::move(reason);
    r.headers.emplace_back("Content-Type", std::move(content_type));
    r.body = std::move(body);
    return r;
}

struct HttpWsServer::Conn {
    int fd = -1;
    uint64_t peer_id = 0;
    bool is_ws = false;
    bool closing = false;
    bool want_write = false;
    bool notified_open = false;

    std::string in_buf;
    std::deque<std::pair<std::string, bool>> out_q;  // {frame_bytes, counts_as_ws_msg}
    size_t out_offset = 0;
    size_t queued_ws_msgs = 0;
    size_t queued_bytes = 0;

    // WebSocket fragmented message state
    uint8_t frag_opcode = 0;
    std::string frag_buf;

    // Health timers
    std::chrono::steady_clock::time_point opened_at;
    std::chrono::steady_clock::time_point last_activity;
    std::chrono::steady_clock::time_point last_ping_sent;
    bool waiting_pong = false;
};

HttpWsServer::HttpWsServer(Config cfg) : cfg_(std::move(cfg)) {
    epoll_fd_ = ::epoll_create1(EPOLL_CLOEXEC);
    if (epoll_fd_ < 0) throw std::runtime_error("epoll_create1 failed");

    wake_fd_ = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (wake_fd_ < 0) throw std::runtime_error("eventfd failed");
    epoll_event ev{};
    ev.events = EPOLLIN;
    ev.data.fd = wake_fd_;
    if (::epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, wake_fd_, &ev) != 0) {
        throw std::runtime_error("epoll_ctl wake_fd failed");
    }

    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);
    sigaddset(&mask, SIGPIPE);
    ::pthread_sigmask(SIG_BLOCK, &mask, nullptr);

    sigset_t stop_mask;
    sigemptyset(&stop_mask);
    sigaddset(&stop_mask, SIGINT);
    sigaddset(&stop_mask, SIGTERM);
    sig_fd_ = ::signalfd(-1, &stop_mask, SFD_NONBLOCK | SFD_CLOEXEC);
    if (sig_fd_ >= 0) {
        epoll_event sev{};
        sev.events = EPOLLIN;
        sev.data.fd = sig_fd_;
        ::epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, sig_fd_, &sev);
    }
}

HttpWsServer::~HttpWsServer() {
    for (auto& [fd, _] : conns_by_fd_) {
        ::close(fd);
    }
    conns_by_fd_.clear();
    if (listen_fd_ >= 0) ::close(listen_fd_);
    if (sig_fd_ >= 0) ::close(sig_fd_);
    if (wake_fd_ >= 0) ::close(wake_fd_);
    if (epoll_fd_ >= 0) ::close(epoll_fd_);
}

void HttpWsServer::start_listening() {
    listen_fd_ = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (listen_fd_ < 0) throw std::runtime_error("socket() failed");

    int one = 1;
    ::setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(cfg_.port);
    if (::inet_pton(AF_INET, cfg_.bind_host.c_str(), &addr.sin_addr) != 1) {
        throw std::runtime_error("Invalid bind address: " + cfg_.bind_host);
    }
    if (::bind(listen_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        throw std::runtime_error("bind() failed on " + cfg_.bind_host + ":" +
                                 std::to_string(cfg_.port) + ": " + std::strerror(errno));
    }
    if (::listen(listen_fd_, 128) != 0) {
        throw std::runtime_error("listen() failed");
    }

    sockaddr_in actual{};
    socklen_t len = sizeof(actual);
    if (::getsockname(listen_fd_, reinterpret_cast<sockaddr*>(&actual), &len) == 0) {
        bound_port_ = ntohs(actual.sin_port);
    } else {
        bound_port_ = cfg_.port;
    }

    epoll_event ev{};
    ev.events = EPOLLIN;
    ev.data.fd = listen_fd_;
    if (::epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, listen_fd_, &ev) != 0) {
        throw std::runtime_error("epoll_ctl listen_fd failed");
    }
}

void HttpWsServer::post(std::function<void()> fn) {
    {
        std::lock_guard<std::mutex> lock(post_mu_);
        posted_.push_back(std::move(fn));
    }
    uint64_t one = 1;
    ssize_t r = ::write(wake_fd_, &one, sizeof(one));
    (void)r;
}

void HttpWsServer::request_stop() {
    post([this]() { stop_requested_ = true; });
}

uint64_t HttpWsServer::add_timer(std::chrono::milliseconds delay, std::function<void()> fn) {
    uint64_t id = next_timer_id_++;
    timers_.push_back({std::chrono::steady_clock::now() + delay, id, std::move(fn)});
    return id;
}

void HttpWsServer::cancel_timer(uint64_t timer_id) {
    timers_.erase(
        std::remove_if(timers_.begin(), timers_.end(),
                       [timer_id](const Timer& t) { return t.id == timer_id; }),
        timers_.end());
}

void HttpWsServer::drain_posted() {
    uint64_t val = 0;
    while (::read(wake_fd_, &val, sizeof(val)) > 0) {}
    std::vector<std::function<void()>> batch;
    {
        std::lock_guard<std::mutex> lock(post_mu_);
        batch.swap(posted_);
    }
    for (auto& fn : batch) {
        fn();
    }
}

void HttpWsServer::run_due_timers() {
    auto now = std::chrono::steady_clock::now();
    std::vector<std::function<void()>> ready;
    auto it = timers_.begin();
    while (it != timers_.end()) {
        if (it->due <= now) {
            ready.push_back(std::move(it->fn));
            it = timers_.erase(it);
        } else {
            ++it;
        }
    }
    for (auto& fn : ready) {
        fn();
    }
}

void HttpWsServer::check_ws_health() {
    auto now = std::chrono::steady_clock::now();
    std::vector<int> to_abort;
    for (auto& [fd, cp] : conns_by_fd_) {
        Conn& c = *cp;
        if (!c.is_ws) {
            if (now - c.opened_at > std::chrono::seconds(5)) {
                to_abort.push_back(fd);
            }
            continue;
        }
        if (c.waiting_pong) {
            if (now - c.last_ping_sent > std::chrono::seconds(10)) {
                to_abort.push_back(fd);
            }
        } else if (now - c.last_activity >= std::chrono::seconds(5) &&
                   now - c.last_ping_sent >= std::chrono::seconds(5)) {
            c.waiting_pong = true;
            c.last_ping_sent = now;
            queue_raw_write(c, make_ws_frame(0x9, ""), false);
        }
    }
    for (int fd : to_abort) {
        close_conn(fd, true);
    }
}

void HttpWsServer::run() {
    running_ = true;
    stop_requested_ = false;
    auto last_health = std::chrono::steady_clock::now();
    epoll_event events[64];

    while (!stop_requested_) {
        run_due_timers();
        if (stop_requested_) break;

        auto now = std::chrono::steady_clock::now();
        if (now - last_health >= std::chrono::seconds(1)) {
            check_ws_health();
            last_health = now;
        }

        int timeout_ms = 500;
        for (const auto& t : timers_) {
            auto diff = std::chrono::duration_cast<std::chrono::milliseconds>(t.due - now).count();
            if (diff <= 0) {
                timeout_ms = 0;
                break;
            }
            if (diff < timeout_ms) timeout_ms = static_cast<int>(diff);
        }

        int n = ::epoll_wait(epoll_fd_, events, 64, timeout_ms);
        if (n < 0) {
            if (errno == EINTR) continue;
            break;
        }
        for (int i = 0; i < n; ++i) {
            int fd = events[i].data.fd;
            uint32_t ev = events[i].events;
            if (fd == listen_fd_) {
                accept_ready();
            } else if (fd == wake_fd_) {
                drain_posted();
            } else if (fd == sig_fd_) {
                signalfd_siginfo info{};
                ssize_t r = ::read(sig_fd_, &info, sizeof(info));
                (void)r;
                stop_requested_ = true;
            } else {
                auto it = conns_by_fd_.find(fd);
                if (it == conns_by_fd_.end()) continue;
                if (ev & (EPOLLERR | EPOLLHUP)) {
                    close_conn(fd, true);
                    continue;
                }
                if (ev & EPOLLIN) {
                    handle_readable(*it->second);
                    it = conns_by_fd_.find(fd);
                    if (it == conns_by_fd_.end()) continue;
                }
                if (ev & EPOLLOUT) {
                    handle_writable(*it->second);
                }
            }
        }
    }
    running_ = false;
}

void HttpWsServer::accept_ready() {
    while (true) {
        sockaddr_in addr{};
        socklen_t len = sizeof(addr);
        int cfd = ::accept4(listen_fd_, reinterpret_cast<sockaddr*>(&addr), &len,
                            SOCK_NONBLOCK | SOCK_CLOEXEC);
        if (cfd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            if (errno == EINTR) continue;
            break;
        }
        int one = 1;
        ::setsockopt(cfd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
        set_nonblocking(cfd);

        auto c = std::make_unique<Conn>();
        c->fd = cfd;
        c->opened_at = std::chrono::steady_clock::now();
        c->last_activity = c->opened_at;
        c->last_ping_sent = c->opened_at;

        epoll_event ev{};
        ev.events = EPOLLIN;
        ev.data.fd = cfd;
        if (::epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, cfd, &ev) != 0) {
            ::close(cfd);
            continue;
        }
        conns_by_fd_[cfd] = std::move(c);
    }
}

void HttpWsServer::update_epoll(Conn& c) {
    bool need_write = !c.out_q.empty();
    if (need_write == c.want_write) return;
    c.want_write = need_write;
    epoll_event ev{};
    ev.events = EPOLLIN | (need_write ? EPOLLOUT : 0u);
    ev.data.fd = c.fd;
    ::epoll_ctl(epoll_fd_, EPOLL_CTL_MOD, c.fd, &ev);
}

void HttpWsServer::queue_raw_write(Conn& c, std::string data, bool count_as_ws_msg) {
    if (count_as_ws_msg) {
        if (c.queued_ws_msgs >= cfg_.max_out_queue ||
            c.queued_bytes + data.size() > cfg_.max_out_bytes) {
            int fd = c.fd;
            close_conn(fd, true);
            return;
        }
        ++c.queued_ws_msgs;
    }
    c.queued_bytes += data.size();
    c.out_q.emplace_back(std::move(data), count_as_ws_msg);
    handle_writable(c);
}

void HttpWsServer::handle_writable(Conn& c) {
    int fd = c.fd;
    while (!c.out_q.empty()) {
        auto& [buf, is_msg] = c.out_q.front();
        ssize_t n = ::send(fd, buf.data() + c.out_offset, buf.size() - c.out_offset, MSG_NOSIGNAL);
        if (n > 0) {
            c.out_offset += static_cast<size_t>(n);
            c.queued_bytes -= static_cast<size_t>(n);
            if (c.out_offset == buf.size()) {
                if (is_msg && c.queued_ws_msgs > 0) --c.queued_ws_msgs;
                c.out_q.pop_front();
                c.out_offset = 0;
            }
        } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            break;
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else {
            close_conn(fd, true);
            return;
        }
    }
    if (c.out_q.empty() && c.closing) {
        close_conn(fd, true);
        return;
    }
    update_epoll(c);
}

void HttpWsServer::close_conn(int fd, bool notify) {
    auto it = conns_by_fd_.find(fd);
    if (it == conns_by_fd_.end()) return;
    uint64_t pid = it->second->peer_id;
    bool was_open = it->second->notified_open;
    ::epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, fd, nullptr);
    ::close(fd);
    if (pid != 0) fd_by_peer_.erase(pid);
    conns_by_fd_.erase(it);
    if (notify && was_open && on_ws_close) {
        on_ws_close(pid);
    }
}

void HttpWsServer::handle_readable(Conn& c) {
    char buf[16384];
    int fd = c.fd;
    while (true) {
        ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
        if (n > 0) {
            c.in_buf.append(buf, static_cast<size_t>(n));
            c.last_activity = std::chrono::steady_clock::now();
            if (!c.is_ws && c.in_buf.size() > 65536) {
                close_conn(fd, false);
                return;
            }
            if (c.is_ws && c.in_buf.size() > cfg_.max_ws_message + 65536) {
                close_conn(fd, true);
                return;
            }
        } else if (n == 0) {
            close_conn(fd, true);
            return;
        } else if (errno == EAGAIN || errno == EWOULDBLOCK) {
            break;
        } else if (errno == EINTR) {
            continue;
        } else {
            close_conn(fd, true);
            return;
        }
    }

    if (!c.is_ws) {
        handle_http(c);
    } else {
        handle_ws_frames(c);
    }
}

void HttpWsServer::handle_http(Conn& c) {
    size_t hdr_end = c.in_buf.find("\r\n\r\n");
    if (hdr_end == std::string::npos) return;

    std::string_view head(c.in_buf.data(), hdr_end);
    size_t line_end = head.find("\r\n");
    std::string_view req_line = (line_end == std::string_view::npos) ? head : head.substr(0, line_end);

    size_t sp1 = req_line.find(' ');
    size_t sp2 = (sp1 == std::string_view::npos) ? std::string_view::npos : req_line.find(' ', sp1 + 1);
    if (sp1 == std::string_view::npos || sp2 == std::string_view::npos) {
        c.closing = true;
        queue_raw_write(c, format_http_response(HttpResponse::simple(400, "Bad Request", "Bad Request")), false);
        return;
    }

    HttpRequest req;
    req.method = std::string(req_line.substr(0, sp1));
    req.path = std::string(req_line.substr(sp1 + 1, sp2 - sp1 - 1));
    // Strip query string if present? Keep exact path matching Python's r.path.

    if (line_end != std::string_view::npos) {
        size_t pos = line_end + 2;
        while (pos < head.size()) {
            size_t next = head.find("\r\n", pos);
            std::string_view line = (next == std::string_view::npos) ? head.substr(pos) : head.substr(pos, next - pos);
            size_t colon = line.find(':');
            if (colon != std::string_view::npos) {
                req.headers.emplace_back(to_lower(trim(line.substr(0, colon))),
                                         trim(line.substr(colon + 1)));
            }
            if (next == std::string_view::npos) break;
            pos = next + 2;
        }
    }

    c.in_buf.erase(0, hdr_end + 4);

    // Check Host header strictly: exactly 1 Host header in allowed_hosts.
    auto hosts = req.get_all("host");
    if (hosts.size() != 1 || !cfg_.allowed_hosts.count(hosts[0])) {
        c.closing = true;
        queue_raw_write(c, format_http_response(HttpResponse::simple(403, "Forbidden", "Forbidden")), false);
        return;
    }

    std::string expected_origin = "http://" + hosts[0];
    if (req.path == "/sync") {
        auto origins = req.get_all("origin");
        std::string upgrade = to_lower(req.get_first("upgrade"));
        std::string ws_key = req.get_first("sec-websocket-key");
        if (origins.size() != 1 || origins[0] != expected_origin) {
            c.closing = true;
            queue_raw_write(c, format_http_response(HttpResponse::simple(404, "Not found", "Not found")), false);
            return;
        }
        if (upgrade != "websocket" || ws_key.empty()) {
            c.closing = true;
            queue_raw_write(c, format_http_response(HttpResponse::simple(426, "Upgrade Required", "Upgrade Required")), false);
            return;
        }
        auto digest = sha1(ws_key + kWsGuid);
        std::string accept = base64_encode(digest);
        std::string resp =
            "HTTP/1.1 101 Switching Protocols\r\n"
            "Upgrade: websocket\r\n"
            "Connection: Upgrade\r\n"
            "Sec-WebSocket-Accept: " + accept + "\r\n\r\n";

        c.is_ws = true;
        c.peer_id = next_peer_id_++;
        c.notified_open = true;
        fd_by_peer_[c.peer_id] = c.fd;
        int fd = c.fd;
        queue_raw_write(c, std::move(resp), false);
        if (!conns_by_fd_.count(fd)) return;

        if (on_ws_open) on_ws_open(c.peer_id);
        if (!conns_by_fd_.count(fd)) return;
        if (!c.in_buf.empty()) handle_ws_frames(*conns_by_fd_[fd]);
        return;
    }

    HttpResponse res = route_http(req);
    c.closing = true;
    queue_raw_write(c, format_http_response(res), false);
}

HttpResponse HttpWsServer::route_http(const HttpRequest& req) {
    if (req.path == "/device-theme") {
        if (req.get_first("sec-fetch-site") != "same-origin") {
            return HttpResponse::simple(403, "Forbidden", "Forbidden");
        }
        HttpResponse r = HttpResponse::simple(200, "OK", device_theme());
        r.headers.emplace_back("Cache-Control", "no-store");
        return r;
    }

    if (cfg_.voice_dir) {
        static const std::unordered_map<std::string, std::string> kVoice = {
            {"/voice/tinyasr.wasm", "tinyasr.wasm"},
            {"/voice/silero_vad.onnx.gz", "silero_vad.onnx.gz"},
            {"/voice/en-ru-uk.tzf.gz", "en-ru-uk.tzf.gz"},
        };
        auto vit = kVoice.find(req.path);
        if (vit != kVoice.end()) {
            if (req.get_first("sec-fetch-site") != "same-origin") {
                return HttpResponse::simple(403, "Forbidden", "Forbidden");
            }
            auto body = read_file_bytes(*cfg_.voice_dir / vit->second);
            if (!body) return HttpResponse::simple(404, "Not found", "Not found");
            HttpResponse r;
            r.status = 200;
            r.reason = "OK";
            r.headers.emplace_back(
                "Content-Type",
                req.path.ends_with("wasm") ? "application/wasm" : "application/octet-stream");
            if (req.path.ends_with(".gz")) {
                r.headers.emplace_back("Content-Encoding", "gzip");
            }
            r.headers.emplace_back("Cache-Control", "no-store");
            r.body = std::move(*body);
            return r;
        }
    }

    if (extra_http_handler) {
        if (auto extra = extra_http_handler(req)) return std::move(*extra);
    }

    static const std::unordered_map<std::string, std::pair<std::string, std::string>> kAssets = {
        {"/", {"index.html", "text/html"}},
        {"/ink.js", {"ink.js", "text/javascript"}},
        {"/ask.js", {"ask.js", "text/javascript"}},
        {"/speech.js", {"speech.js", "text/javascript"}},
        {"/mic.js", {"mic.js", "text/javascript"}},
        {"/app.js", {"app.js", "text/javascript"}},
        {"/app.css", {"app.css", "text/css"}},
    };

    auto ait = kAssets.find(req.path);
    if (ait == kAssets.end()) {
        return HttpResponse::simple(404, "Not found", "Not found");
    }
    auto body = read_file_bytes(cfg_.web_dir / ait->second.first);
    if (!body) return HttpResponse::simple(404, "Not found", "Not found");

    HttpResponse r;
    r.status = 200;
    r.reason = "OK";
    r.headers.emplace_back("Content-Type", ait->second.second + "; charset=utf-8");
    r.headers.emplace_back("Cache-Control", "no-store");
    r.headers.emplace_back("Content-Security-Policy",
                           req.path == "/speech.js" ? kCspSpeech : kCspBase);
    r.headers.emplace_back("Referrer-Policy", "no-referrer");
    r.headers.emplace_back("X-Content-Type-Options", "nosniff");
    r.body = std::move(*body);
    return r;
}

std::string HttpWsServer::format_http_response(const HttpResponse& res) {
    std::string out;
    out.reserve(256 + res.body.size());
    out.append("HTTP/1.1 ");
    out.append(std::to_string(res.status));
    out.push_back(' ');
    out.append(res.reason);
    out.append("\r\n");
    for (const auto& [k, v] : res.headers) {
        out.append(k);
        out.append(": ");
        out.append(v);
        out.append("\r\n");
    }
    out.append("Content-Length: ");
    out.append(std::to_string(res.body.size()));
    out.append("\r\nConnection: close\r\n\r\n");
    out.append(res.body);
    return out;
}

std::string HttpWsServer::make_ws_frame(uint8_t opcode, std::string_view payload) {
    std::string frame;
    frame.reserve(payload.size() + 10);
    frame.push_back(static_cast<char>(0x80u | (opcode & 0x0Fu)));
    if (payload.size() < 126) {
        frame.push_back(static_cast<char>(payload.size()));
    } else if (payload.size() <= 0xFFFFu) {
        frame.push_back(static_cast<char>(126));
        frame.push_back(static_cast<char>((payload.size() >> 8) & 0xFFu));
        frame.push_back(static_cast<char>(payload.size() & 0xFFu));
    } else {
        frame.push_back(static_cast<char>(127));
        uint64_t len = static_cast<uint64_t>(payload.size());
        for (int i = 7; i >= 0; --i) {
            frame.push_back(static_cast<char>((len >> (i * 8)) & 0xFFu));
        }
    }
    frame.append(payload);
    return frame;
}

void HttpWsServer::ws_send_text(uint64_t peer_id, std::string payload) {
    auto it = fd_by_peer_.find(peer_id);
    if (it == fd_by_peer_.end()) return;
    auto cit = conns_by_fd_.find(it->second);
    if (cit == conns_by_fd_.end()) return;
    queue_raw_write(*cit->second, make_ws_frame(0x1, payload), true);
}

void HttpWsServer::ws_close(uint64_t peer_id, uint16_t code, std::string reason) {
    auto it = fd_by_peer_.find(peer_id);
    if (it == fd_by_peer_.end()) return;
    auto cit = conns_by_fd_.find(it->second);
    if (cit == conns_by_fd_.end()) return;
    Conn& c = *cit->second;
    std::string payload;
    payload.push_back(static_cast<char>((code >> 8) & 0xFFu));
    payload.push_back(static_cast<char>(code & 0xFFu));
    payload.append(reason);
    c.closing = true;
    queue_raw_write(c, make_ws_frame(0x8, payload), false);
}

void HttpWsServer::handle_ws_frames(Conn& c) {
    int fd = c.fd;
    while (true) {
        if (!conns_by_fd_.count(fd)) return;
        if (c.in_buf.size() < 2) return;

        uint8_t b0 = static_cast<uint8_t>(c.in_buf[0]);
        uint8_t b1 = static_cast<uint8_t>(c.in_buf[1]);
        bool fin = (b0 & 0x80u) != 0;
        uint8_t opcode = b0 & 0x0Fu;
        bool masked = (b1 & 0x80u) != 0;
        uint64_t payload_len = b1 & 0x7Fu;
        size_t pos = 2;

        if (!masked) {
            close_conn(fd, true);
            return;
        }
        if (payload_len == 126) {
            if (c.in_buf.size() < pos + 2) return;
            payload_len = (static_cast<uint64_t>(static_cast<uint8_t>(c.in_buf[pos])) << 8) |
                          static_cast<uint64_t>(static_cast<uint8_t>(c.in_buf[pos + 1]));
            pos += 2;
        } else if (payload_len == 127) {
            if (c.in_buf.size() < pos + 8) return;
            payload_len = 0;
            for (int i = 0; i < 8; ++i) {
                payload_len = (payload_len << 8) |
                              static_cast<uint64_t>(static_cast<uint8_t>(c.in_buf[pos + static_cast<size_t>(i)]));
            }
            pos += 8;
        }

        if (payload_len > cfg_.max_ws_message) {
            ws_close(c.peer_id, 1009, "Message too big");
            return;
        }
        if (c.in_buf.size() < pos + 4 + payload_len) return;

        uint8_t mask[4];
        std::memcpy(mask, c.in_buf.data() + pos, 4);
        pos += 4;

        std::string payload(c.in_buf.data() + pos, static_cast<size_t>(payload_len));
        for (size_t i = 0; i < payload.size(); ++i) {
            payload[i] = static_cast<char>(static_cast<uint8_t>(payload[i]) ^ mask[i & 3u]);
        }
        c.in_buf.erase(0, pos + static_cast<size_t>(payload_len));

        if (opcode == 0x8) {
            // Close frame
            c.closing = true;
            queue_raw_write(c, make_ws_frame(0x8, payload.substr(0, std::min<size_t>(payload.size(), 125))), false);
            return;
        } else if (opcode == 0x9) {
            // Ping -> Pong
            queue_raw_write(c, make_ws_frame(0xA, payload), false);
            continue;
        } else if (opcode == 0xA) {
            // Pong
            c.waiting_pong = false;
            continue;
        } else if (opcode == 0x1 || opcode == 0x2) {
            if (!fin) {
                c.frag_opcode = opcode;
                c.frag_buf = std::move(payload);
                continue;
            }
            if (opcode == 0x2) {
                // Binary frames rejected (matches Python check(isinstance(raw, str)))
                if (on_ws_message) on_ws_message(c.peer_id, "\x00");
                continue;
            }
            if (on_ws_message) on_ws_message(c.peer_id, payload);
        } else if (opcode == 0x0) {
            if (c.frag_opcode == 0) {
                close_conn(fd, true);
                return;
            }
            if (c.frag_buf.size() + payload.size() > cfg_.max_ws_message) {
                ws_close(c.peer_id, 1009, "Message too big");
                return;
            }
            c.frag_buf.append(payload);
            if (fin) {
                uint8_t orig = c.frag_opcode;
                std::string full = std::move(c.frag_buf);
                c.frag_opcode = 0;
                c.frag_buf.clear();
                if (orig == 0x1 && on_ws_message) {
                    on_ws_message(c.peer_id, full);
                } else if (orig == 0x2 && on_ws_message) {
                    on_ws_message(c.peer_id, "\x00");
                }
            }
        } else {
            close_conn(fd, true);
            return;
        }
    }
}

}  // namespace doodle
