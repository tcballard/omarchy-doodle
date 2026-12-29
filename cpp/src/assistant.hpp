#pragma once

#include "board.hpp"
#include "http_ws.hpp"
#include "json.hpp"
#include "sketch.hpp"

#include <atomic>
#include <chrono>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace doodle {

struct SubprocessTimeout : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct SubprocessCancelled : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Standalone helper functions (also used by unit & differential tests)
std::optional<std::filesystem::path> which_executable(std::string_view name);
std::vector<std::pair<std::string, std::string>> panel_agents();
std::pair<std::vector<std::pair<std::string, std::string>>, std::string>
model_choices(const std::string& name, std::atomic<bool>& cancel);
std::string selected_agent(std::atomic<bool>& cancel);
std::vector<Stroke> compose_agent(const std::string& name,
                                  const std::string& request,
                                  const std::optional<std::string>& context,
                                  const std::string& model,
                                  std::atomic<bool>& cancel);
std::string transcribe_whisper(const std::string& audio_b64,
                               const std::filesystem::path& model_path,
                               std::atomic<bool>& cancel);

class Assistant {
public:
    Assistant(Board& board,
              HttpWsServer& server,
              std::filesystem::path assets_dir,
              std::optional<std::filesystem::path> whisper_model,
              bool agents_enabled);
    ~Assistant();

    bool agents_enabled() const noexcept { return agents_enabled_; }
    bool has_whisper_mic() const;

    void handle(uint64_t peer_id, const Json& d);
    void request_models(uint64_t peer_id, const Json& d);
    void on_peer_disconnected(uint64_t peer_id);
    void shutdown();

private:
    Board& board_;
    HttpWsServer& server_;
    std::filesystem::path assets_dir_;
    std::optional<std::filesystem::path> whisper_model_;
    bool agents_enabled_ = false;

    uint64_t active_job_gen_ = 0;
    uint64_t owner_peer_ = 0;
    bool job_active_ = false;
    std::shared_ptr<std::atomic<bool>> job_cancel_;
    uint64_t anim_timer_id_ = 0;

    // Live incremental streaming state (main thread only)
    struct StreamState {
        bool started = false;
        bool producer_done = false;
        bool failed = false;
        std::string fail_msg;
        uint64_t expected_rev = 0;
        std::string mode;
        double target_seconds = 10.0;
        size_t total_strokes = 0;
        size_t total_points = 0;
        std::deque<TimedEvent> queue;
        std::chrono::steady_clock::time_point cursor_time;
    };
    std::optional<StreamState> stream_;

    std::unordered_map<uint64_t, std::shared_ptr<std::atomic<bool>>> discovery_cancels_;

    void report(uint64_t peer_id, const std::string& state, Json extra = Json::object());
    void cancel_active_job(bool notify_stopped);
    void finish_job_cleanup();
    void run_animation(uint64_t job_gen,
                       uint64_t peer_id,
                       std::shared_ptr<std::vector<TimedEvent>> events,
                       size_t idx,
                       std::chrono::steady_clock::time_point start_time,
                       size_t stroke_count);
    void enqueue_streamed_strokes(uint64_t job_gen, uint64_t peer_id, std::vector<Stroke> strokes);
    void pump_stream_animation(uint64_t job_gen, uint64_t peer_id);
};

}  // namespace doodle
