#include "sketch.hpp"
#include "crypto.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <complex>
#include <cstdlib>
#include <unordered_map>

namespace doodle {

namespace {

int py_round(double v) {
    return static_cast<int>(std::nearbyint(v));
}

void require_sketch(bool ok, const char* msg = "Malformed drawing") {
    if (!ok) throw SketchError(msg);
}

bool is_valid_number_token(std::string_view tok) {
    // Matches r"-?\d{1,5}(?:\.\d{1,5})?"
    if (tok.empty()) return false;
    size_t i = 0;
    if (tok[i] == '-') {
        ++i;
        if (i >= tok.size()) return false;
    }
    size_t int_digits = 0;
    while (i < tok.size() && tok[i] >= '0' && tok[i] <= '9') {
        ++int_digits;
        ++i;
    }
    if (int_digits < 1 || int_digits > 5) return false;
    if (i == tok.size()) return true;
    if (tok[i] != '.') return false;
    ++i;
    size_t frac_digits = 0;
    while (i < tok.size() && tok[i] >= '0' && tok[i] <= '9') {
        ++frac_digits;
        ++i;
    }
    return frac_digits >= 1 && frac_digits <= 5 && i == tok.size();
}

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

const std::unordered_map<char, std::string_view>& block_font() {
    static const std::unordered_map<char, std::string_view> kFont = {
        {'A', "0a306a 1555"},
        {'B', "0a004061634505 4567694a0a"},
        {'C', "601002080a6a"},
        {'D', "000a4a68624000"},
        {'E', "60000a6a 0555"},
        {'F', "60000a 0555"},
        {'G', "601002081a6a6535"},
        {'H', "000a 606a 0565"},
        {'I', "0060 303a 0a6a"},
        {'J', "0060684a1a08"},
        {'K', "000a 60056a"},
        {'L', "000a6a"},
        {'M', "0a0035606a"},
        {'N', "0a006a60"},
        {'O', "105062685a1a080210"},
        {'P', "0a005061645505"},
        {'Q', "105062685a1a080210 376a"},
        {'R', "0a005061645505 356a"},
        {'S', "60100204155567694a0a"},
        {'T', "0060 303a"},
        {'U', "00081a5a6860"},
        {'V', "003a60"},
        {'W', "001a355a60"},
        {'X', "006a 600a"},
        {'Y', "003560 353a"},
        {'Z', "00600a6a"},
        {'0', "105062685a1a080210 0951"},
        {'1', "12303a 1a5a"},
        {'2', "02105062640a6a"},
        {'3', "0060355567694a0a"},
        {'4', "400666 404a"},
        {'5', "6000055567694a0a"},
        {'6', "601002081a5a68665505"},
        {'7', "00601a"},
        {'8', "105062645515040210 1506081a5a686655"},
        {'9', "0a5a6862501002142565"},
        {'-', "0565"},
        {'+', "0565 3238"},
        {'.', "393a"},
        {',', "392b"},
        {'!', "3036 393a"},
        {'?', "02105062643536 393a"},
        {'/', "0a60"},
        {':', "3233 3738"},
        {'(', "4022284a"},
        {')', "2042482a"},
        {'\'', "3032"},
        {'&', "6a0320504217093a66"},
        {'=', "0363 0767"},
        {'%', "0a60 1012 585a"},
    };
    return kFont;
}

}  // namespace

void Stroke::append_json(std::string& out) const {
    out.push_back('{');
    bool first = true;
    auto sep = [&]() {
        if (!first) out.push_back(',');
        first = false;
    };
    if (tool == "clear") {
        sep();
        out.append("\"tool\":\"clear\"");
        if (!id.empty()) {
            sep();
            out.append("\"id\":");
            Json::append_escaped_string(out, id);
        }
        out.push_back('}');
        return;
    }
    if (!id.empty()) {
        sep();
        out.append("\"id\":");
        Json::append_escaped_string(out, id);
    }
    sep();
    out.append("\"tool\":");
    Json::append_escaped_string(out, tool);
    sep();
    out.append("\"color\":");
    out.append(std::to_string(color));
    sep();
    out.append("\"width\":");
    out.append(std::to_string(width));
    sep();
    out.append("\"p\":[");
    char buf[16];
    for (size_t i = 0; i < p.size(); ++i) {
        if (i > 0) out.push_back(',');
        auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), p[i]);
        out.append(buf, static_cast<size_t>(ptr - buf));
    }
    out.push_back(']');
    if (agent) {
        out.append(",\"agent\":true");
    }
    if (offline) {
        out.append(",\"offline\":true");
    }
    out.push_back('}');
}

Json Stroke::to_json() const {
    Json o = Json::object();
    if (tool == "clear") {
        o.set("tool", "clear");
        if (!id.empty()) o.set("id", id);
        return o;
    }
    if (!id.empty()) o.set("id", id);
    o.set("tool", tool);
    o.set("color", color);
    o.set("width", width);
    Json::Array pts;
    pts.reserve(p.size());
    for (int16_t v : p) pts.emplace_back(static_cast<int64_t>(v));
    o.set("p", std::move(pts));
    if (agent) o.set("agent", true);
    if (offline) o.set("offline", true);
    return o;
}

Stroke Stroke::from_json(const Json& j) {
    if (!j.is_object()) throw SketchError("Stroke must be object");
    Stroke s;
    if (const Json* id = j.find("id")) s.id = id->as_string();
    s.tool = j.at("tool").as_string();
    if (s.tool == "clear") return s;
    s.color = static_cast<int>(j.at("color").as_int());
    s.width = static_cast<int>(j.at("width").as_int());
    const auto& arr = j.at("p").as_array();
    s.p.reserve(arr.size());
    for (const auto& v : arr) {
        s.p.push_back(static_cast<int16_t>(v.as_int()));
    }
    if (const Json* ag = j.find("agent"); ag && ag->is_bool()) s.agent = ag->as_bool();
    if (const Json* of = j.find("offline"); of && of->is_bool()) s.offline = of->as_bool();
    return s;
}

std::vector<Stroke> compile_lines(const std::vector<std::string>& lines) {
    require_sketch(lines.size() >= 1 && lines.size() <= 200,
                   "Expected 1 to 200 drawing commands");

    static const std::unordered_map<std::string, int> kColorIndex = {
        {"ink", 0},   {"white", 0},  {"black", 0}, {"blue", 1},  {"violet", 2},
        {"purple", 2}, {"rose", 3},  {"pink", 3},  {"amber", 4}, {"orange", 4},
        {"yellow", 4}, {"green", 5},
    };

    std::vector<Stroke> result;
    size_t total = 0;

    for (const std::string& line : lines) {
        require_sketch(line.size() <= 4096);
        std::vector<std::string> parts;
        {
            std::string cur;
            for (char ch : line) {
                if (ch == ',' || std::isspace(static_cast<unsigned char>(ch))) {
                    if (!cur.empty()) {
                        parts.push_back(std::move(cur));
                        cur.clear();
                    }
                } else {
                    cur.push_back(ch);
                }
            }
            if (!cur.empty()) parts.push_back(std::move(cur));
        }
        require_sketch(parts.size() >= 4);
        size_t pos = 0;

        std::string color_str = parts[pos++];
        for (char& ch : color_str) {
            if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
        }
        auto cit = kColorIndex.find(color_str);
        require_sketch(cit != kColorIndex.end(), "Unknown colour");
        int color_idx = cit->second;

        auto number = [&]() -> double {
            require_sketch(pos < parts.size() && is_valid_number_token(parts[pos]),
                           "Expected a coordinate");
            double v = std::strtod(parts[pos++].c_str(), nullptr);
            require_sketch(std::abs(v) <= 3200.0);
            return v;
        };

        auto pair = [&]() -> std::complex<double> {
            double x = number();
            double y = number();
            return {x, y};
        };

        int width = py_round(number());
        require_sketch(width >= 1 && width <= 40, "Invalid width");

        auto emit = [&](const std::vector<std::complex<double>>& pts) {
            require_sketch(!pts.empty() && pts.size() < 19000);
            std::vector<int16_t> coords;
            coords.reserve(pts.size() * 2);
            for (const auto& z : pts) {
                int x = py_round(z.real());
                int y = py_round(z.imag());
                require_sketch(x >= -10 && x <= 1610 && y >= -10 && y <= 1010,
                               "Outside whiteboard bounds");
                int16_t cx = static_cast<int16_t>(std::max(0, std::min(1600, x)));
                int16_t cy = static_cast<int16_t>(std::max(0, std::min(1000, y)));
                if (coords.size() < 2 || coords[coords.size() - 2] != cx ||
                    coords[coords.size() - 1] != cy) {
                    coords.push_back(cx);
                    coords.push_back(cy);
                }
            }
            total += coords.size();
            require_sketch(total < 300000 && result.size() < 1200, "Too many pen samples");
            Stroke s;
            s.tool = (width < 4) ? "fine" : "pen";
            s.width = width;
            s.color = color_idx;
            s.p = std::move(coords);
            result.push_back(std::move(s));
        };

        auto segment1 = [&](std::vector<std::complex<double>>& pts, std::complex<double> p1) {
            auto a = pts.back();
            int n = std::max(1, static_cast<int>(std::ceil(std::abs(p1 - a) / 4.0)));
            require_sketch(static_cast<size_t>(n) + pts.size() < 19000);
            for (int i = 1; i <= n; ++i) {
                double u = static_cast<double>(i) / static_cast<double>(n);
                double v = 1.0 - u;
                pts.push_back(a * v + p1 * u);
            }
        };

        auto segment2 = [&](std::vector<std::complex<double>>& pts,
                            std::complex<double> p1, std::complex<double> p2) {
            auto a = pts.back();
            double len = std::abs(p1 - a) + std::abs(p2 - p1);
            int n = std::max(1, static_cast<int>(std::ceil(len / 4.0)));
            require_sketch(static_cast<size_t>(n) + pts.size() < 19000);
            for (int i = 1; i <= n; ++i) {
                double u = static_cast<double>(i) / static_cast<double>(n);
                double v = 1.0 - u;
                pts.push_back(a * (v * v) + p1 * (2.0 * v * u) + p2 * (u * u));
            }
        };

        auto segment3 = [&](std::vector<std::complex<double>>& pts,
                            std::complex<double> p1, std::complex<double> p2,
                            std::complex<double> p3) {
            auto a = pts.back();
            double len = std::abs(p1 - a) + std::abs(p2 - p1) + std::abs(p3 - p2);
            int n = std::max(1, static_cast<int>(std::ceil(len / 4.0)));
            require_sketch(static_cast<size_t>(n) + pts.size() < 19000);
            for (int i = 1; i <= n; ++i) {
                double u = static_cast<double>(i) / static_cast<double>(n);
                double v = 1.0 - u;
                pts.push_back(a * (v * v * v) + p1 * (3.0 * v * v * u) +
                              p2 * (3.0 * v * u * u) + p3 * (u * u * u));
            }
        };

        auto poly = [&](const std::vector<std::complex<double>>& verts) {
            std::vector<std::complex<double>> p = {verts[0]};
            for (size_t i = 1; i < verts.size(); ++i) segment1(p, verts[i]);
            emit(p);
        };

        std::string op = parts[pos++];
        for (char& ch : op) {
            if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
        }

        if (op == "M") {
            std::vector<std::complex<double>> pts = {pair()};
            std::string cmd = "L";
            while (pos < parts.size()) {
                bool all_alpha = !parts[pos].empty();
                for (char ch : parts[pos]) {
                    if (!std::isalpha(static_cast<unsigned char>(ch))) {
                        all_alpha = false;
                        break;
                    }
                }
                if (all_alpha) {
                    cmd = parts[pos++];
                    for (char& ch : cmd) {
                        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
                    }
                }
                if (cmd == "Z") {
                    segment1(pts, pts[0]);
                    cmd = "L";
                } else if (cmd == "M") {
                    emit(pts);
                    pts = {pair()};
                    cmd = "L";
                } else if (cmd == "L") {
                    segment1(pts, pair());
                } else if (cmd == "Q") {
                    auto p1 = pair();
                    auto p2 = pair();
                    segment2(pts, p1, p2);
                } else if (cmd == "C") {
                    auto p1 = pair();
                    auto p2 = pair();
                    auto p3 = pair();
                    segment3(pts, p1, p2, p3);
                } else {
                    throw SketchError("Unknown path segment");
                }
            }
            emit(pts);
        } else if (op == "E") {
            auto c = pair();
            double rx = number();
            double ry = number();
            require_sketch(rx > 0.0 && ry > 0.0);
            constexpr double kTau = 2.0 * 3.14159265358979323846;
            int n = std::max(16, static_cast<int>(std::ceil(kTau * std::max(rx, ry) / 4.0)));
            std::vector<std::complex<double>> pts;
            pts.reserve(static_cast<size_t>(n) + 1);
            for (int i = 0; i <= n; ++i) {
                double ang = static_cast<double>(i) * kTau / static_cast<double>(n);
                pts.push_back(c + std::complex<double>(rx * std::cos(ang), ry * std::sin(ang)));
            }
            emit(pts);
        } else if (op == "R") {
            auto a = pair();
            double w = number();
            double h = number();
            require_sketch(w > 0.0 && h > 0.0);
            double r = std::min({18.0, w / 3.0, h / 3.0});
            auto b = a + std::complex<double>(w, 0.0);
            auto c = b + std::complex<double>(0.0, h);
            auto d = a + std::complex<double>(0.0, h);
            std::vector<std::complex<double>> p = {a + std::complex<double>(r, 0.0)};
            segment1(p, b - std::complex<double>(r, 0.0));
            segment2(p, b, b + std::complex<double>(0.0, r));
            segment1(p, c - std::complex<double>(0.0, r));
            segment2(p, c, c - std::complex<double>(r, 0.0));
            segment1(p, d + std::complex<double>(r, 0.0));
            segment2(p, d, d - std::complex<double>(0.0, r));
            segment1(p, a + std::complex<double>(0.0, r));
            segment2(p, a, a + std::complex<double>(r, 0.0));
            emit(p);
        } else if (op == "A") {
            auto a = pair();
            auto b = pair();
            double dist = std::abs(b - a);
            require_sketch(dist > 1.0);
            auto u = (b - a) / dist * std::min(32.0, dist * 0.3);
            poly({a, b});
            poly({b - u * std::complex<double>(1.0, 0.48), b,
                  b - u * std::complex<double>(1.0, -0.48)});
        } else if (op == "T") {
            auto c = pair();
            double height = number();
            require_sketch(height >= 8.0 && height <= 190.0);
            std::string label;
            for (size_t i = pos; i < parts.size(); ++i) {
                if (i > pos) label.push_back(' ');
                label += parts[i];
            }
            pos = parts.size();
            while (!label.empty() && label.front() == '"') label.erase(label.begin());
            while (!label.empty() && label.back() == '"') label.pop_back();
            for (char& ch : label) {
                if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
            }
            const auto& font = block_font();
            bool ok_label = !label.empty() && label.size() <= 80;
            for (char ch : label) {
                if (ch != ' ' && !font.count(ch)) {
                    ok_label = false;
                    break;
                }
            }
            require_sketch(ok_label, "Unsupported lettering");
            double max_w = std::max(8.0, std::min(c.real(), 1600.0 - c.real()) * 2.0 - 12.0);
            double size =
                std::min(height, max_w / (0.78 * static_cast<double>(label.size()))) / 10.0;
            require_sketch(size >= 1.0);
            auto origin =
                c - std::complex<double>(
                        (static_cast<double>(label.size()) * 7.8 - 1.8) * size / 2.0,
                        5.0 * size);
            for (size_t i = 0; i < label.size(); ++i) {
                auto fit = font.find(label[i]);
                if (fit == font.end()) continue;
                std::string_view glyph = fit->second;
                size_t gpos = 0;
                while (gpos < glyph.size()) {
                    while (gpos < glyph.size() && glyph[gpos] == ' ') ++gpos;
                    size_t start = gpos;
                    while (gpos < glyph.size() && glyph[gpos] != ' ') ++gpos;
                    std::string_view st = glyph.substr(start, gpos - start);
                    if (st.empty()) continue;
                    std::vector<std::complex<double>> verts;
                    for (size_t j = 0; j + 1 < st.size(); j += 2) {
                        int gx = hex_digit(st[j]);
                        int gy = hex_digit(st[j + 1]);
                        verts.push_back(
                            origin +
                            size * std::complex<double>(
                                       static_cast<double>(i) * 7.8 + static_cast<double>(gx),
                                       static_cast<double>(gy)));
                    }
                    poly(verts);
                }
            }
        } else {
            throw SketchError("Unknown shape");
        }
        require_sketch(pos == parts.size(), "Unexpected trailing data");
    }

    require_sketch(!result.empty(), "Empty drawing");
    return result;
}

std::vector<Stroke> validate_plan(const Json& rows) {
    if (!rows.is_array() || rows.as_array().empty() || rows.as_array().size() > 3000) {
        throw SketchError("Expected 1\xe2\x80\x93" "3000 strokes");
    }
    std::vector<Stroke> out;
    out.reserve(rows.as_array().size());
    size_t total = 0;
    for (const auto& s : rows.as_array()) {
        if (!s.is_object() || s.as_object().size() != 4) throw SketchError("Invalid stroke");
        const Json* tool = s.find("tool");
        const Json* color = s.find("color");
        const Json* width = s.find("width");
        const Json* p = s.find("p");
        if (!tool || !color || !width || !p) throw SketchError("Invalid stroke");
        if (!tool->is_string() || !color->is_int() || !width->is_int() || !p->is_array()) {
            throw SketchError("Invalid stroke");
        }
        const std::string& t = tool->as_string();
        if (t != "pen" && t != "fine" && t != "marker" && t != "eraser") {
            throw SketchError("Invalid stroke");
        }
        int64_t col = color->as_int();
        int64_t wid = width->as_int();
        if (col < 0 || col > 5 || wid < 1 || wid > 96) throw SketchError("Invalid stroke");
        const auto& parr = p->as_array();
        if (parr.size() < 2 || parr.size() >= 40000 || (parr.size() % 2) != 0) {
            throw SketchError("Invalid stroke");
        }
        Stroke st;
        st.tool = t;
        st.color = static_cast<int>(col);
        st.width = static_cast<int>(wid);
        st.p.reserve(parr.size());
        for (size_t i = 0; i < parr.size(); ++i) {
            if (!parr[i].is_int()) throw SketchError("Invalid stroke");
            int64_t v = parr[i].as_int();
            int64_t lim = (i % 2 == 0) ? 1600 : 1000;
            if (v < 0 || v > lim) throw SketchError("Invalid stroke");
            st.p.push_back(static_cast<int16_t>(v));
        }
        total += st.p.size();
        out.push_back(std::move(st));
    }
    if (total > 500000) throw SketchError("Drawing too large");
    return out;
}

std::vector<TimedEvent> schedule_events(const std::vector<Stroke>& rows,
                                        double seconds,
                                        int fps) {
    std::vector<double> weights;
    weights.reserve(rows.size());
    double weight_sum = 0.0;
    for (const auto& s : rows) {
        double length = 0.0;
        for (size_t i = 2; i < s.p.size(); i += 2) {
            double dx = static_cast<double>(s.p[i] - s.p[i - 2]);
            double dy = static_cast<double>(s.p[i + 1] - s.p[i - 1]);
            length += std::hypot(dx, dy);
        }
        double w = 32.0 + length;
        weights.push_back(w);
        weight_sum += w;
    }
    double scale = seconds / weight_sum;
    double t = 0.0;
    std::vector<TimedEvent> out;

    for (size_t idx = 0; idx < rows.size(); ++idx) {
        const auto& s = rows[idx];
        double w = weights[idx];
        std::string key = token_hex(12);

        Json start = Json::object();
        start.set("tool", s.tool);
        start.set("color", s.color);
        start.set("width", s.width);
        Json::Array p0;
        if (s.p.size() >= 2) {
            p0.emplace_back(static_cast<int64_t>(s.p[0]));
            p0.emplace_back(static_cast<int64_t>(s.p[1]));
        }
        start.set("p", std::move(p0));
        start.set("op", "start");
        start.set("id", key);
        out.push_back({t, std::move(start)});

        double duration = (w - 20.0) * scale;
        int frames = std::max(1, static_cast<int>(std::ceil(duration * static_cast<double>(fps))));
        size_t at = 2;
        size_t num_pts = s.p.size() / 2;
        for (int f = 1; f <= frames; ++f) {
            size_t n = 2 + 2 * static_cast<size_t>(py_round(
                                   static_cast<double>(num_pts > 0 ? num_pts - 1 : 0) *
                                   static_cast<double>(f) / static_cast<double>(frames)));
            while (at < n) {
                size_t end = std::min(at + 256, n);
                Json::Array sub;
                sub.reserve(end - at);
                for (size_t k = at; k < end; ++k) {
                    sub.emplace_back(static_cast<int64_t>(s.p[k]));
                }
                Json mv = Json::object();
                mv.set("op", "move");
                mv.set("id", key);
                mv.set("at", static_cast<int64_t>(at));
                mv.set("p", std::move(sub));
                out.push_back({t + duration * static_cast<double>(f) / static_cast<double>(frames),
                               std::move(mv)});
                at = end;
            }
        }
        Json end_msg = Json::object();
        end_msg.set("op", "end");
        end_msg.set("id", key);
        end_msg.set("at", static_cast<int64_t>(at));
        out.push_back({t + duration, std::move(end_msg)});
        t += scale * w;
    }
    return out;
}

}  // namespace doodle
