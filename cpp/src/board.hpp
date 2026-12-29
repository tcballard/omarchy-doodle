#pragma once

#include "json.hpp"
#include "sketch.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace doodle {

constexpr int kBoardWidth = 1600;
constexpr int kBoardHeight = 1000;
constexpr uint64_t kAssistantPeerId = UINT64_MAX;

struct BoardReject : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct BoardDoc {
    int format = 1;
    std::string name = "Untitled";
    std::string paper = "night";
    std::string image;
    std::vector<Stroke> items;
    size_t index = 0;

    void append_json(std::string& out) const;
    std::string to_json_string() const;
    static BoardDoc from_json(const Json& j);
    static BoardDoc parse_direct(std::string_view raw);
};

struct PeerInfo {
    std::string role = "new";  // "new", "host", "draw", "denied"
    bool is_agent = false;
    std::vector<std::pair<std::string, std::string>> offered;
    std::unordered_map<std::string, std::vector<std::pair<std::string, std::string>>> model_lists;
    uint64_t discovery_gen = 0;
};

class Assistant;

// Atomic write-fsync-rename matching Python's save().
bool atomic_save_file(const std::filesystem::path& path, std::string_view raw);

class Board {
public:
    using SendFn = std::function<void(uint64_t peer_id, std::string raw_json)>;
    using CloseFn = std::function<void(uint64_t peer_id, uint16_t code, std::string reason)>;
    using DirtyFn = std::function<void()>;
    using ExitFn = std::function<void()>;

    explicit Board(std::filesystem::path board_path);

    // Wiring callbacks (all invoked on the main event loop thread).
    SendFn on_send;
    CloseFn on_close;
    DirtyFn on_dirty;
    ExitFn exit_app;

    std::filesystem::path path;
    BoardDoc doc;
    std::string master;
    std::optional<std::string> agent_key;
    std::optional<std::filesystem::path> voice_dir;
    Assistant* assistant = nullptr;
    bool assistant_offline = false;

    std::unordered_map<uint64_t, PeerInfo> peers;
    std::unordered_map<uint64_t, Stroke> active;
    std::unordered_set<std::string> ids;
    size_t total_points = 0;
    uint64_t serial = 0;
    bool failed = false;
    bool dirty = false;

    void peer_connected(uint64_t peer_id);
    void peer_disconnected(uint64_t peer_id);
    void handle_raw_message(uint64_t peer_id, std::string_view raw);

    void command(uint64_t peer_id, const Json& d);
    void send(uint64_t peer_id, const Json& data);
    void send_raw(uint64_t peer_id, std::string raw);
    void emit(const Json& data, bool hosts_only = false);
    void broadcast(const Json& data, bool hosts_only = false) { emit(data, hosts_only); }
    void emit_raw(const std::string& raw, bool hosts_only = false);
    void changed(Json event);
    void welcome(uint64_t peer_id, const std::string& role);
    void cancel(uint64_t peer_id);
    void deny(uint64_t peer_id);
    void commit(Stroke s);

    bool has_visible_ink() const;
    static bool validate_points(const Json& p, std::vector<int16_t>* out = nullptr);
};

}  // namespace doodle
