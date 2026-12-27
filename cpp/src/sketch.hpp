#pragma once

#include "json.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace doodle {

struct SketchError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct BackendError : public SketchError {
    using SketchError::SketchError;
};

struct Stroke {
    std::string id;
    std::string tool;  // "pen", "fine", "marker", "eraser", "clear"
    int color = 0;
    int width = 0;
    std::vector<int16_t> p;
    bool agent = false;
    bool offline = false;

    Json to_json() const;
    void append_json(std::string& out) const;
    static Stroke from_json(const Json& j);
};

struct TimedEvent {
    double stamp = 0.0;
    Json msg;
};

std::vector<Stroke> compile_lines(const std::vector<std::string>& lines);
std::vector<Stroke> validate_plan(const Json& rows);
std::vector<TimedEvent> schedule_events(const std::vector<Stroke>& rows,
                                        double seconds = 15.0,
                                        int fps = 60);

}  // namespace doodle
