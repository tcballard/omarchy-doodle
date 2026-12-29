#include "commands.hpp"
#include "json.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <mutex>
#include <regex>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace doodle {

namespace {

int py_round(double v) {
    return static_cast<int>(std::nearbyint(v));
}

using WordmarkPaths = std::vector<std::vector<std::pair<double, double>>>;

const WordmarkPaths& load_wordmark(const std::filesystem::path& assets_dir) {
    static std::mutex mu;
    static std::filesystem::path cached_path;
    static WordmarkPaths cached;

    std::filesystem::path file = assets_dir / "omarchy.json";
    std::lock_guard<std::mutex> lock(mu);
    if (!cached.empty() && cached_path == file) return cached;

    std::ifstream in(file, std::ios::binary);
    if (!in) throw CommandError("Missing assets/omarchy.json");
    std::ostringstream ss;
    ss << in.rdbuf();
    Json doc = Json::parse(ss.str());
    WordmarkPaths paths;
    for (const auto& path_j : doc.as_array()) {
        std::vector<std::pair<double, double>> pts;
        for (const auto& pt_j : path_j.as_array()) {
            const auto& arr = pt_j.as_array();
            pts.emplace_back(arr[0].as_number(), arr[1].as_number());
        }
        paths.push_back(std::move(pts));
    }
    cached_path = file;
    cached = std::move(paths);
    return cached;
}

std::string to_lower_ascii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char ch : s) {
        unsigned char c = static_cast<unsigned char>(ch);
        if (c >= 'A' && c <= 'Z') out.push_back(static_cast<char>(c - 'A' + 'a'));
        else out.push_back(static_cast<char>(c));
    }
    return out;
}

std::string trim_ws(std::string_view s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return std::string(s.substr(a, b - a));
}

std::vector<std::string> split_ws(std::string_view s) {
    std::vector<std::string> words;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
        size_t start = i;
        while (i < s.size() && !std::isspace(static_cast<unsigned char>(s[i]))) ++i;
        if (i > start) words.emplace_back(s.substr(start, i - start));
    }
    return words;
}

size_t utf8_codepoint_len(std::string_view s) {
    size_t n = 0;
    for (char ch : s) {
        if ((static_cast<unsigned char>(ch) & 0xC0) != 0x80) ++n;
    }
    return n;
}

}  // namespace

std::vector<std::string> interpret_commands(std::string_view request,
                                            const std::filesystem::path& assets_dir) {
    size_t cp_len = utf8_codepoint_len(request);
    if (cp_len < 1 || cp_len > 400) {
        throw CommandError(std::string(kCommandHint));
    }

    static const std::unordered_map<std::string, std::string> kColours = {
        {"red", "rose"},     {"pink", "rose"},     {"orange", "amber"},
        {"yellow", "amber"}, {"purple", "violet"}, {"blue", "blue"},
        {"green", "green"},  {"white", "ink"},     {"black", "ink"},
        {"ink", "ink"},      {"rose", "rose"},     {"amber", "amber"},
        {"violet", "violet"},
    };
    static const std::unordered_set<std::string> kShapes = {
        "circle", "oval", "square", "rectangle", "triangle", "line",
        "arrow",  "star", "heart",  "rocket",    "wordmark", "diamond",
        "sun",
    };
    static const std::unordered_set<std::string> kFillers = {
        "please", "draw", "sketch", "make", "add", "put",   "me",
        "a",      "an",   "the",    "on",   "in",  "at",    "of",
        "to",     "side", "board",  "corner", "canvas",
    };

    static const std::regex kPunct(R"([.,!?]+)");
    static const std::regex kWordmark(
        R"(\b(?:o[ -]?marchy|o[ -]?mar[ -]?key|oh marky|emerchie|oh marcy|omarky|o monarchy|monarchy) (?:logoa?|wordmark)\b)");
    static const std::regex kCenter(R"(\b(?:centred|centered|centre|middle)\b)");
    static const std::regex kChunkSplit(R"(\s+(?:and then|and|then)\s+)");

    std::string phrase = trim_ws(std::regex_replace(to_lower_ascii(request), kPunct, " "));
    phrase = std::regex_replace(phrase, kWordmark, "wordmark");
    phrase = std::regex_replace(phrase, kCenter, "center");

    std::vector<std::string> chunks;
    {
        std::sregex_token_iterator it(phrase.begin(), phrase.end(), kChunkSplit, -1);
        std::sregex_token_iterator end;
        for (; it != end; ++it) {
            chunks.push_back(*it);
        }
    }
    if (chunks.empty() || chunks.size() > 3) {
        throw CommandError(std::string(kCommandHint));
    }

    std::vector<std::string> result;
    const double n_chunks = static_cast<double>(chunks.size());

    for (size_t n = 0; n < chunks.size(); ++n) {
        std::vector<std::string> words = split_ws(chunks[n]);

        auto pick_set = [&](const std::unordered_set<std::string>& options,
                            const std::string& def) -> std::string {
            std::string hit;
            int count = 0;
            for (const auto& w : words) {
                if (options.count(w)) {
                    hit = w;
                    ++count;
                }
            }
            if (count > 1) throw CommandError(std::string(kCommandHint));
            if (count == 1) {
                auto it = std::find(words.begin(), words.end(), hit);
                if (it != words.end()) words.erase(it);
                return hit;
            }
            return def;
        };

        auto pick_map = [&](const std::unordered_map<std::string, std::string>& options,
                            const std::string& def) -> std::string {
            std::string hit;
            int count = 0;
            for (const auto& w : words) {
                if (options.count(w)) {
                    hit = w;
                    ++count;
                }
            }
            if (count > 1) throw CommandError(std::string(kCommandHint));
            if (count == 1) {
                auto it = std::find(words.begin(), words.end(), hit);
                if (it != words.end()) words.erase(it);
                return hit;
            }
            return def;
        };

        std::string shape = pick_set(kShapes, "");
        std::string colour = kColours.at(pick_map(kColours, "blue"));
        static const std::unordered_set<std::string> kSizes = {"small", "large", "big", "tiny"};
        std::string size = pick_set(kSizes, "");
        std::string direction = "right";

        if (auto it = std::find(words.begin(), words.end(), "pointing"); it != words.end()) {
            if (shape != "arrow") throw CommandError(std::string(kCommandHint));
            words.erase(it);
            static const std::unordered_set<std::string> kDirs = {"left", "right", "up", "down"};
            direction = pick_set(kDirs, "");
            if (direction.empty()) throw CommandError(std::string(kCommandHint));
        }

        static const std::unordered_set<std::string> kSides = {"left", "right", "center"};
        static const std::unordered_set<std::string> kVerts = {"top", "bottom"};
        std::string side = pick_set(kSides, "");
        std::string vertical = pick_set(kVerts, "");

        if (shape.empty()) throw CommandError(std::string(kCommandHint));
        for (const auto& w : words) {
            if (!kFillers.count(w)) throw CommandError(std::string(kCommandHint));
        }

        double x = 0.0;
        if (side == "left") x = 325.0;
        else if (side == "center") x = 800.0;
        else if (side == "right") x = 1275.0;
        else x = static_cast<double>(py_round(1600.0 * (static_cast<double>(n) + 0.5) / n_chunks));

        double y = 500.0;
        if (vertical == "top") y = 235.0;
        else if (vertical == "bottom") y = 765.0;

        double r = 230.0;
        if (size == "small") r = 115.0;
        else if (size == "tiny") r = 70.0;
        else if (size == "big" || size == "large") r = 375.0;

        double ar = (shape == "wordmark") ? 2.14 : 1.0;
        double bound = std::min({x, 1600.0 - x, 800.0 / n_chunks}) - 28.0;
        if (shape == "wordmark" && size.empty()) r = 310.0;
        r = std::min({r, bound / ar, y - 24.0, 976.0 - y});
        int w = (shape == "wordmark")
                    ? py_round(std::max(2.0, std::min(9.0, r * 0.024)))
                    : 7;

        auto emit = [&](const std::string& code, const std::string& ink, int width) {
            result.push_back(ink + " " + std::to_string(width) + " " + code);
        };

        auto xy = [&](double u, double v) -> std::string {
            return std::to_string(py_round(x + u * r)) + " " + std::to_string(py_round(y + v * r));
        };

        auto line = [&](const std::vector<std::pair<double, double>>& pts,
                        bool close = false, const std::string& ink = "") {
            const std::string& use_ink = ink.empty() ? colour : ink;
            std::string s = "M ";
            for (size_t i = 0; i < pts.size(); ++i) {
                if (i > 0) s += " L ";
                s += xy(pts[i].first, pts[i].second);
            }
            if (close) s += " Z";
            emit(s, use_ink, w);
        };

        auto ellipse = [&](double u, double v, double a, double b, const std::string& ink = "") {
            const std::string& use_ink = ink.empty() ? colour : ink;
            emit("E " + xy(u, v) + " " + std::to_string(py_round(a * r)) + " " +
                     std::to_string(py_round(b * r)),
                 use_ink, w);
        };

        constexpr double kPi = 3.14159265358979323846;
        constexpr double kTau = 2.0 * kPi;

        if (shape == "wordmark") {
            const auto& wm = load_wordmark(assets_dir);
            for (const auto& path : wm) {
                std::vector<std::pair<double, double>> pts;
                pts.reserve(path.size());
                for (const auto& [u, v] : path) {
                    pts.emplace_back((u - 607.5) / 285.0, (v - 142.5) / 285.0);
                }
                line(pts, true);
            }
        } else if (shape == "circle" || shape == "oval" || shape == "sun") {
            double a = (shape == "sun") ? 0.62 : 1.0;
            double b = (shape == "oval") ? 0.62 : a;
            ellipse(0.0, 0.0, a, b);
            if (shape == "sun") {
                for (int i = 0; i < 12; ++i) {
                    double t = i * kPi / 6.0;
                    line({{std::cos(t) * 0.79, std::sin(t) * 0.79},
                          {std::cos(t) * 1.0, std::sin(t) * 1.0}});
                }
            }
        } else if (shape == "square" || shape == "rectangle") {
            double h = (shape == "square") ? 1.0 : 0.59;
            emit("R " + xy(-1.0, -h) + " " + std::to_string(py_round(r * 2.0)) + " " +
                     std::to_string(py_round(r * 2.0 * h)),
                 colour, w);
        } else if (shape == "line") {
            line({{-1.0, 0.0}, {1.0, 0.0}});
        } else if (shape == "arrow") {
            double u = 1.0, v = 0.0;
            if (direction == "left") { u = -1.0; v = 0.0; }
            else if (direction == "right") { u = 1.0; v = 0.0; }
            else if (direction == "up") { u = 0.0; v = -1.0; }
            else if (direction == "down") { u = 0.0; v = 1.0; }
            emit("A " + xy(-u, -v) + " " + xy(u, v), colour, w);
        } else if (shape == "triangle" || shape == "diamond" || shape == "star") {
            int k = (shape == "triangle") ? 3 : (shape == "diamond") ? 4 : 10;
            std::vector<std::pair<double, double>> pts;
            pts.reserve(static_cast<size_t>(k));
            for (int i = 0; i < k; ++i) {
                double a = kTau * static_cast<double>(i) / static_cast<double>(k);
                double len = (shape == "star" && (i % 2 != 0)) ? 0.43 : 1.0;
                pts.emplace_back(len * std::sin(a), -len * std::cos(a));
            }
            line(pts, true);
        } else if (shape == "heart") {
            std::vector<std::pair<double, double>> pts;
            pts.reserve(96);
            for (int i = 0; i < 96; ++i) {
                double t = kTau * static_cast<double>(i) / 96.0;
                double st = std::sin(t);
                double hx = st * st * st;
                double hy = -(13.0 * std::cos(t) - 5.0 * std::cos(2.0 * t) -
                              2.0 * std::cos(3.0 * t) - std::cos(4.0 * t)) /
                            18.0;
                pts.emplace_back(hx, hy);
            }
            line(pts, true);
        } else if (shape == "rocket") {
            emit("M " + xy(0.0, -1.0) + " Q " + xy(-0.52, -0.54) + " " + xy(-0.26, 0.45) +
                     " L " + xy(0.26, 0.45) + " Q " + xy(0.52, -0.54) + " " + xy(0.0, -1.0),
                 colour, w);
            ellipse(0.0, -0.28, 0.17, 0.17, "ink");
            ellipse(0.0, -0.28, 0.13, 0.13);
            for (double s : {-1.0, 1.0}) {
                line({{0.32 * s, 0.02}, {0.54 * s, 0.28}, {0.55 * s, 0.63}, {0.26 * s, 0.41}});
                line({{0.74 * s, 0.38}, {0.74 * s, 0.85}}, false, "violet");
            }
            line({{-0.19, 0.52}, {0.0, 1.0}, {0.19, 0.52}}, false, "amber");
            line({{-0.08, 0.54}, {0.0, 0.76}, {0.08, 0.54}}, false, "rose");
        }
    }
    return result;
}

}  // namespace doodle
