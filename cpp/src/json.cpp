#include "json.hpp"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace doodle {

namespace {

void append_utf8(std::string& out, uint32_t cp) {
    if (cp <= 0x7F) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        throw JsonError("Invalid Unicode codepoint");
    }
}

class Parser {
public:
    Parser(std::string_view s, int max_depth) : s_(s), max_depth_(max_depth) {}

    Json parse() {
        skip_ws();
        Json v = parse_value(0);
        skip_ws();
        if (pos_ != s_.size()) throw JsonError("Trailing characters");
        return v;
    }

private:
    std::string_view s_;
    size_t pos_ = 0;
    int max_depth_;

    void skip_ws() noexcept {
        while (pos_ < s_.size()) {
            char c = s_[pos_];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    char peek() const {
        if (pos_ >= s_.size()) throw JsonError("Unexpected end of JSON");
        return s_[pos_];
    }

    char get() {
        if (pos_ >= s_.size()) throw JsonError("Unexpected end of JSON");
        return s_[pos_++];
    }

    uint16_t parse_hex4() {
        if (pos_ + 4 > s_.size()) throw JsonError("Truncated \\u escape");
        uint16_t val = 0;
        for (int i = 0; i < 4; ++i) {
            char c = s_[pos_++];
            val <<= 4;
            if (c >= '0' && c <= '9') val |= static_cast<uint16_t>(c - '0');
            else if (c >= 'a' && c <= 'f') val |= static_cast<uint16_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') val |= static_cast<uint16_t>(c - 'A' + 10);
            else throw JsonError("Invalid hex digit in \\u escape");
        }
        return val;
    }

    std::string parse_string() {
        if (get() != '"') throw JsonError("Expected '\"'");
        std::string out;
        while (pos_ < s_.size()) {
            unsigned char c = static_cast<unsigned char>(s_[pos_++]);
            if (c == '"') return out;
            if (c < 0x20) throw JsonError("Unescaped control character in string");
            if (c != '\\') {
                out.push_back(static_cast<char>(c));
                continue;
            }
            if (pos_ >= s_.size()) throw JsonError("Unterminated escape");
            char esc = s_[pos_++];
            switch (esc) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    uint16_t u1 = parse_hex4();
                    if (u1 >= 0xD800 && u1 <= 0xDBFF) {
                        if (pos_ + 2 > s_.size() || s_[pos_] != '\\' || s_[pos_ + 1] != 'u') {
                            throw JsonError("Missing low surrogate");
                        }
                        pos_ += 2;
                        uint16_t u2 = parse_hex4();
                        if (u2 < 0xDC00 || u2 > 0xDFFF) {
                            throw JsonError("Invalid low surrogate");
                        }
                        uint32_t cp = 0x10000 + ((static_cast<uint32_t>(u1 - 0xD800) << 10) |
                                                 static_cast<uint32_t>(u2 - 0xDC00));
                        append_utf8(out, cp);
                    } else if (u1 >= 0xDC00 && u1 <= 0xDFFF) {
                        throw JsonError("Unexpected low surrogate");
                    } else {
                        append_utf8(out, u1);
                    }
                    break;
                }
                default:
                    throw JsonError("Invalid escape character");
            }
        }
        throw JsonError("Unterminated string");
    }

    Json parse_number() {
        size_t start = pos_;
        if (pos_ < s_.size() && s_[pos_] == '-') ++pos_;
        if (pos_ >= s_.size()) throw JsonError("Invalid number");
        if (s_[pos_] == '0') {
            ++pos_;
        } else if (s_[pos_] >= '1' && s_[pos_] <= '9') {
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
        } else {
            throw JsonError("Invalid number");
        }
        bool is_float = false;
        if (pos_ < s_.size() && s_[pos_] == '.') {
            is_float = true;
            ++pos_;
            if (pos_ >= s_.size() || s_[pos_] < '0' || s_[pos_] > '9') {
                throw JsonError("Invalid fractional number");
            }
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
        }
        if (pos_ < s_.size() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
            is_float = true;
            ++pos_;
            if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) ++pos_;
            if (pos_ >= s_.size() || s_[pos_] < '0' || s_[pos_] > '9') {
                throw JsonError("Invalid exponent");
            }
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
        }
        std::string_view tok = s_.substr(start, pos_ - start);
        if (!is_float) {
            int64_t val = 0;
            auto [ptr, ec] = std::from_chars(tok.data(), tok.data() + tok.size(), val);
            if (ec == std::errc{} && ptr == tok.data() + tok.size()) {
                return Json(val);
            }
        }
        std::string tmp(tok);
        char* end = nullptr;
        double d = std::strtod(tmp.c_str(), &end);
        if (end != tmp.c_str() + tmp.size() || !std::isfinite(d)) {
            throw JsonError("Number out of range");
        }
        return Json(d);
    }

    Json parse_value(int depth) {
        if (depth > max_depth_) throw JsonError("Maximum JSON depth exceeded");
        skip_ws();
        char c = peek();
        if (c == '"') return Json(parse_string());
        if (c == '{') {
            ++pos_;
            Json::Object obj;
            skip_ws();
            if (peek() == '}') {
                ++pos_;
                return Json(std::move(obj));
            }
            while (true) {
                skip_ws();
                if (peek() != '"') throw JsonError("Expected string key");
                std::string key = parse_string();
                skip_ws();
                if (get() != ':') throw JsonError("Expected ':'");
                Json val = parse_value(depth + 1);
                bool replaced = false;
                for (auto& [k, v] : obj) {
                    if (k == key) {
                        v = std::move(val);
                        replaced = true;
                        break;
                    }
                }
                if (!replaced) obj.emplace_back(std::move(key), std::move(val));
                skip_ws();
                char next = get();
                if (next == '}') break;
                if (next != ',') throw JsonError("Expected ',' or '}'");
            }
            return Json(std::move(obj));
        }
        if (c == '[') {
            ++pos_;
            Json::Array arr;
            skip_ws();
            if (peek() == ']') {
                ++pos_;
                return Json(std::move(arr));
            }
            while (true) {
                arr.push_back(parse_value(depth + 1));
                skip_ws();
                char next = get();
                if (next == ']') break;
                if (next != ',') throw JsonError("Expected ',' or ']'");
            }
            return Json(std::move(arr));
        }
        if (c == 't') {
            if (s_.substr(pos_, 4) != "true") throw JsonError("Invalid token");
            pos_ += 4;
            return Json(true);
        }
        if (c == 'f') {
            if (s_.substr(pos_, 5) != "false") throw JsonError("Invalid token");
            pos_ += 5;
            return Json(false);
        }
        if (c == 'n') {
            if (s_.substr(pos_, 4) != "null") throw JsonError("Invalid token");
            pos_ += 4;
            return Json(nullptr);
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            return parse_number();
        }
        throw JsonError("Unexpected character in JSON");
    }
};

}  // namespace

Json Json::parse(std::string_view input, int max_depth) {
    Parser p(input, max_depth);
    return p.parse();
}

void Json::append_escaped_string(std::string& out, std::string_view s) {
    out.push_back('"');
    for (char ch : s) {
        unsigned char c = static_cast<unsigned char>(ch);
        switch (c) {
            case '"': out.append("\\\""); break;
            case '\\': out.append("\\\\"); break;
            case '\b': out.append("\\b"); break;
            case '\f': out.append("\\f"); break;
            case '\n': out.append("\\n"); break;
            case '\r': out.append("\\r"); break;
            case '\t': out.append("\\t"); break;
            default:
                if (c < 0x20) {
                    char buf[7];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out.append(buf, 6);
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out.push_back('"');
}

void Json::dump_to(std::string& out) const {
    switch (type()) {
        case Type::Null:
            out.append("null");
            break;
        case Type::Bool:
            out.append(std::get<bool>(data_) ? "true" : "false");
            break;
        case Type::Int: {
            char buf[32];
            auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), std::get<int64_t>(data_));
            out.append(buf, static_cast<size_t>(ptr - buf));
            break;
        }
        case Type::Double: {
            double d = std::get<double>(data_);
            if (!std::isfinite(d)) throw JsonError("Out of range float values are not JSON compliant");
            char buf[64];
            auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), d);
            out.append(buf, static_cast<size_t>(ptr - buf));
            break;
        }
        case Type::String:
            append_escaped_string(out, std::get<std::string>(data_));
            break;
        case Type::Array: {
            const auto& arr = std::get<Array>(data_);
            out.push_back('[');
            for (size_t i = 0; i < arr.size(); ++i) {
                if (i > 0) out.push_back(',');
                arr[i].dump_to(out);
            }
            out.push_back(']');
            break;
        }
        case Type::Object: {
            const auto& obj = std::get<Object>(data_);
            out.push_back('{');
            for (size_t i = 0; i < obj.size(); ++i) {
                if (i > 0) out.push_back(',');
                append_escaped_string(out, obj[i].first);
                out.push_back(':');
                obj[i].second.dump_to(out);
            }
            out.push_back('}');
            break;
        }
    }
}

std::string Json::dump() const {
    std::string out;
    out.reserve(128);
    dump_to(out);
    return out;
}

}  // namespace doodle
