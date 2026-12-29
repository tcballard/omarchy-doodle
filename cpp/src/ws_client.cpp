#include "ws_client.hpp"
#include "crypto.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

namespace doodle {

WsClient::~WsClient() {
    close();
}

void WsClient::close() {
    if (fd_ >= 0) {
        try {
            send_frame(0x8, "");
        } catch (...) {}
        ::close(fd_);
        fd_ = -1;
    }
}

void WsClient::write_all(const char* data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = ::send(fd_, data + sent, len - sent, MSG_NOSIGNAL);
        if (n > 0) {
            sent += static_cast<size_t>(n);
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else {
            throw std::runtime_error("WebSocket send failed");
        }
    }
}

void WsClient::connect(const std::string& host, uint16_t port, const std::string& path,
                       const std::string& origin) {
    fd_ = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd_ < 0) throw std::runtime_error("socket failed");

    int one = 1;
    ::setsockopt(fd_, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (::inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
        ::close(fd_);
        fd_ = -1;
        throw std::runtime_error("Invalid host IP");
    }
    if (::connect(fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        ::close(fd_);
        fd_ = -1;
        throw std::runtime_error("Could not connect to Doodle stage");
    }

    auto key_bytes = random_bytes(16);
    std::string key = base64_encode(key_bytes);
    std::string req =
        "GET " + path + " HTTP/1.1\r\n"
        "Host: " + host + ":" + std::to_string(port) + "\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Origin: " + origin + "\r\n"
        "Sec-WebSocket-Key: " + key + "\r\n"
        "Sec-WebSocket-Version: 13\r\n\r\n";
    write_all(req.data(), req.size());

    char buf[4096];
    while (in_buf_.find("\r\n\r\n") == std::string::npos) {
        pollfd pfd{fd_, POLLIN, 0};
        if (::poll(&pfd, 1, 5000) <= 0) throw std::runtime_error("Handshake timeout");
        ssize_t n = ::recv(fd_, buf, sizeof(buf), 0);
        if (n <= 0) throw std::runtime_error("Handshake closed");
        in_buf_.append(buf, static_cast<size_t>(n));
        if (in_buf_.size() > 65536) throw std::runtime_error("Handshake too large");
    }
    size_t hdr_end = in_buf_.find("\r\n\r\n");
    std::string hdr = in_buf_.substr(0, hdr_end);
    in_buf_.erase(0, hdr_end + 4);
    if (!hdr.starts_with("HTTP/1.1 101")) {
        throw std::runtime_error("WebSocket upgrade rejected");
    }
}

void WsClient::send_frame(uint8_t opcode, std::string_view payload) {
    if (fd_ < 0) throw std::runtime_error("Not connected");
    auto mask = random_bytes(4);
    std::string frame;
    frame.reserve(payload.size() + 14);
    frame.push_back(static_cast<char>(0x80u | (opcode & 0x0Fu)));
    if (payload.size() < 126) {
        frame.push_back(static_cast<char>(0x80u | payload.size()));
    } else if (payload.size() <= 0xFFFFu) {
        frame.push_back(static_cast<char>(0x80u | 126u));
        frame.push_back(static_cast<char>((payload.size() >> 8) & 0xFFu));
        frame.push_back(static_cast<char>(payload.size() & 0xFFu));
    } else {
        frame.push_back(static_cast<char>(0x80u | 127u));
        uint64_t len = static_cast<uint64_t>(payload.size());
        for (int i = 7; i >= 0; --i) {
            frame.push_back(static_cast<char>((len >> (i * 8)) & 0xFFu));
        }
    }
    for (int i = 0; i < 4; ++i) frame.push_back(static_cast<char>(mask[static_cast<size_t>(i)]));
    for (size_t i = 0; i < payload.size(); ++i) {
        frame.push_back(static_cast<char>(static_cast<uint8_t>(payload[i]) ^ mask[i & 3u]));
    }
    write_all(frame.data(), frame.size());
}

void WsClient::send_text(std::string_view payload) {
    send_frame(0x1, payload);
}

std::optional<std::string> WsClient::recv_text(int timeout_ms) {
    if (fd_ < 0) throw std::runtime_error("Connection interrupted");
    std::string frag_buf;
    bool in_frag = false;

    while (true) {
        while (in_buf_.size() >= 2) {
            uint8_t b0 = static_cast<uint8_t>(in_buf_[0]);
            uint8_t b1 = static_cast<uint8_t>(in_buf_[1]);
            bool fin = (b0 & 0x80u) != 0;
            uint8_t opcode = b0 & 0x0Fu;
            bool masked = (b1 & 0x80u) != 0;
            uint64_t len = b1 & 0x7Fu;
            size_t pos = 2;

            if (len == 126) {
                if (in_buf_.size() < pos + 2) break;
                len = (static_cast<uint64_t>(static_cast<uint8_t>(in_buf_[pos])) << 8) |
                      static_cast<uint64_t>(static_cast<uint8_t>(in_buf_[pos + 1]));
                pos += 2;
            } else if (len == 127) {
                if (in_buf_.size() < pos + 8) break;
                len = 0;
                for (int i = 0; i < 8; ++i) {
                    len = (len << 8) | static_cast<uint64_t>(static_cast<uint8_t>(in_buf_[pos + static_cast<size_t>(i)]));
                }
                pos += 8;
            }
            if (len > max_size_) throw std::runtime_error("Message too large");
            size_t need = pos + (masked ? 4 : 0) + static_cast<size_t>(len);
            if (in_buf_.size() < need) break;

            uint8_t mask[4] = {0, 0, 0, 0};
            if (masked) {
                std::memcpy(mask, in_buf_.data() + pos, 4);
                pos += 4;
            }
            std::string payload(in_buf_.data() + pos, static_cast<size_t>(len));
            if (masked) {
                for (size_t i = 0; i < payload.size(); ++i) {
                    payload[i] = static_cast<char>(static_cast<uint8_t>(payload[i]) ^ mask[i & 3u]);
                }
            }
            in_buf_.erase(0, need);

            if (opcode == 0x8) {
                throw std::runtime_error("Connection interrupted");
            } else if (opcode == 0x9) {
                send_frame(0xA, payload);
                continue;
            } else if (opcode == 0xA) {
                continue;
            } else if (opcode == 0x1) {
                if (fin) return payload;
                in_frag = true;
                frag_buf = std::move(payload);
            } else if (opcode == 0x0 && in_frag) {
                frag_buf.append(payload);
                if (fin) return frag_buf;
            }
        }

        pollfd pfd{fd_, POLLIN, 0};
        int rc = ::poll(&pfd, 1, timeout_ms);
        if (rc == 0) return std::nullopt;
        if (rc < 0) {
            if (errno == EINTR) continue;
            throw std::runtime_error("Connection interrupted");
        }
        char buf[16384];
        ssize_t n = ::recv(fd_, buf, sizeof(buf), 0);
        if (n <= 0) throw std::runtime_error("Connection interrupted");
        in_buf_.append(buf, static_cast<size_t>(n));
    }
}

}  // namespace doodle
