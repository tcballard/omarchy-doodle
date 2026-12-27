#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace doodle {

// Minimal synchronous RFC 6455 WebSocket client for loopback connections (used by doodle-draw).
class WsClient {
public:
    WsClient() = default;
    ~WsClient();

    WsClient(const WsClient&) = delete;
    WsClient& operator=(const WsClient&) = delete;

    void connect(const std::string& host, uint16_t port, const std::string& path,
                 const std::string& origin);
    void send_text(std::string_view payload);
    // Returns nullopt on timeout; throws on EOF/protocol error.
    std::optional<std::string> recv_text(int timeout_ms = -1);
    void close();
    int fd() const noexcept { return fd_; }

private:
    int fd_ = -1;
    std::string in_buf_;
    size_t max_size_ = 32000000;

    void send_frame(uint8_t opcode, std::string_view payload);
    void write_all(const char* data, size_t len);
};

}  // namespace doodle
