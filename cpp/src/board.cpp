#include "board.hpp"
#include "assistant.hpp"
#include "crypto.hpp"

#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <unistd.h>

namespace doodle {

namespace {

void check_board(bool ok) {
    if (!ok) throw BoardReject("Invalid board operation");
}

bool is_hex24(std::string_view s) {
    if (s.size() != 24) return false;
    for (char c : s) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    return true;
}

bool is_valid_image_uri(std::string_view s) {
    if (s.empty()) return true;
    static constexpr std::string_view kPng = "data:image/png;base64,";
    static constexpr std::string_view kJpeg = "data:image/jpeg;base64,";
    std::string_view rest;
    if (s.starts_with(kPng)) rest = s.substr(kPng.size());
    else if (s.starts_with(kJpeg)) rest = s.substr(kJpeg.size());
    else return false;
    if (rest.empty()) return false;
    for (char c : rest) {
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '+' || c == '/' || c == '=';
        if (!ok) return false;
    }
    return true;
}

// Check UTF-8 printable string and return codepoint count (or -1 if invalid/non-printable).
int utf8_printable_len(std::string_view s) {
    int count = 0;
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            if (c < 0x20 || c == 0x7F) return -1;
            ++i;
            ++count;
        } else {
            uint32_t cp = 0;
            size_t extra = 0;
            if ((c & 0xE0) == 0xC0) { cp = c & 0x1Fu; extra = 1; }
            else if ((c & 0xF0) == 0xE0) { cp = c & 0x0Fu; extra = 2; }
            else if ((c & 0xF8) == 0xF0) { cp = c & 0x07u; extra = 3; }
            else return -1;
            if (i + extra >= s.size()) return -1;
            for (size_t k = 1; k <= extra; ++k) {
                unsigned char cc = static_cast<unsigned char>(s[i + k]);
                if ((cc & 0xC0) != 0x80) return -1;
                cp = (cp << 6) | (cc & 0x3Fu);
            }
            if (cp >= 0x80 && cp <= 0x9F) return -1;  // C1 controls
            i += 1 + extra;
            ++count;
        }
    }
    return count;
}

}  // namespace

void BoardDoc::append_json(std::string& out) const {
    out.append("{\"format\":");
    out.append(std::to_string(format));
    out.append(",\"name\":");
    Json::append_escaped_string(out, name);
    out.append(",\"paper\":");
    Json::append_escaped_string(out, paper);
    out.append(",\"image\":");
    Json::append_escaped_string(out, image);
    out.append(",\"items\":[");
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) out.push_back(',');
        items[i].append_json(out);
    }
    out.append("],\"index\":");
    out.append(std::to_string(index));
    out.push_back('}');
}

std::string BoardDoc::to_json_string() const {
    std::string out;
    out.reserve(256 + items.size() * 64);
    append_json(out);
    return out;
}

BoardDoc BoardDoc::from_json(const Json& j) {
    if (!j.is_object()) throw BoardReject("Board document must be object");
    BoardDoc d;
    d.format = static_cast<int>(j.at("format").as_int());
    d.name = j.at("name").as_string();
    d.paper = j.at("paper").as_string();
    d.image = j.at("image").as_string();
    const auto& arr = j.at("items").as_array();
    d.items.reserve(arr.size());
    for (const auto& item : arr) {
        d.items.push_back(Stroke::from_json(item));
    }
    int64_t idx = j.at("index").as_int();
    if (d.format != 1 || idx < 0 || static_cast<size_t>(idx) > d.items.size()) {
        throw BoardReject("Invalid board document");
    }
    d.index = static_cast<size_t>(idx);
    return d;
}

BoardDoc BoardDoc::parse_direct(std::string_view raw) {
    // Fast, low-memory streaming parser for board.json that avoids allocating
    // per-coordinate Json DOM variants (critical for 2GB ARM64 devices).
    size_t pos = 0;
    auto skip_ws = [&]() {
        while (pos < raw.size() && (raw[pos] == ' ' || raw[pos] == '\t' || raw[pos] == '\n' || raw[pos] == '\r')) {
            ++pos;
        }
    };
    auto expect = [&](char ch) {
        skip_ws();
        if (pos >= raw.size() || raw[pos] != ch) throw BoardReject("Malformed board JSON");
        ++pos;
    };
    auto parse_str = [&]() -> std::string {
        skip_ws();
        if (pos >= raw.size() || raw[pos] != '"') throw BoardReject("Expected string");
        size_t start = pos;
        ++pos;
        bool has_escape = false;
        while (pos < raw.size()) {
            char c = raw[pos++];
            if (c == '"') {
                if (!has_escape) return std::string(raw.substr(start + 1, pos - start - 2));
                return Json::parse(raw.substr(start, pos - start)).as_string();
            }
            if (c == '\\') {
                has_escape = true;
                if (pos >= raw.size()) throw BoardReject("Truncated string");
                ++pos;
            }
        }
        throw BoardReject("Unterminated string");
    };
    auto parse_int = [&]() -> int64_t {
        skip_ws();
        if (pos >= raw.size()) throw BoardReject("Expected int");
        bool neg = false;
        if (raw[pos] == '-') { neg = true; ++pos; }
        if (pos >= raw.size() || raw[pos] < '0' || raw[pos] > '9') throw BoardReject("Expected int");
        int64_t val = 0;
        while (pos < raw.size() && raw[pos] >= '0' && raw[pos] <= '9') {
            val = val * 10 + (raw[pos++] - '0');
        }
        return neg ? -val : val;
    };
    auto parse_bool = [&]() -> bool {
        skip_ws();
        if (raw.substr(pos, 4) == "true") { pos += 4; return true; }
        if (raw.substr(pos, 5) == "false") { pos += 5; return false; }
        throw BoardReject("Expected bool");
    };

    BoardDoc d;
    bool has_format = false, has_index = false, has_items = false;
    int64_t idx = -1;

    expect('{');
    skip_ws();
    if (pos < raw.size() && raw[pos] == '}') {
        ++pos;
    } else {
        while (true) {
            std::string key = parse_str();
            expect(':');
            if (key == "format") {
                d.format = static_cast<int>(parse_int());
                has_format = true;
            } else if (key == "name") {
                d.name = parse_str();
            } else if (key == "paper") {
                d.paper = parse_str();
            } else if (key == "image") {
                d.image = parse_str();
            } else if (key == "index") {
                idx = parse_int();
                has_index = true;
            } else if (key == "items") {
                has_items = true;
                expect('[');
                skip_ws();
                if (pos < raw.size() && raw[pos] == ']') {
                    ++pos;
                } else {
                    while (true) {
                        Stroke s;
                        expect('{');
                        skip_ws();
                        if (pos < raw.size() && raw[pos] == '}') {
                            ++pos;
                        } else {
                            while (true) {
                                std::string skey = parse_str();
                                expect(':');
                                if (skey == "id") {
                                    s.id = parse_str();
                                } else if (skey == "tool") {
                                    s.tool = parse_str();
                                } else if (skey == "color") {
                                    s.color = static_cast<int>(parse_int());
                                } else if (skey == "width") {
                                    s.width = static_cast<int>(parse_int());
                                } else if (skey == "agent") {
                                    s.agent = parse_bool();
                                } else if (skey == "offline") {
                                    s.offline = parse_bool();
                                } else if (skey == "p") {
                                    expect('[');
                                    skip_ws();
                                    if (pos < raw.size() && raw[pos] == ']') {
                                        ++pos;
                                    } else {
                                        while (true) {
                                            s.p.push_back(static_cast<int16_t>(parse_int()));
                                            skip_ws();
                                            if (pos < raw.size() && raw[pos] == ',') { ++pos; continue; }
                                            expect(']');
                                            break;
                                        }
                                    }
                                    s.p.shrink_to_fit();
                                } else {
                                    // Fallback to full DOM parser for unexpected keys
                                    return BoardDoc::from_json(Json::parse(raw));
                                }
                                skip_ws();
                                if (pos < raw.size() && raw[pos] == ',') { ++pos; continue; }
                                expect('}');
                                break;
                            }
                        }
                        d.items.push_back(std::move(s));
                        skip_ws();
                        if (pos < raw.size() && raw[pos] == ',') { ++pos; continue; }
                        expect(']');
                        break;
                    }
                }
            } else {
                return BoardDoc::from_json(Json::parse(raw));
            }
            skip_ws();
            if (pos < raw.size() && raw[pos] == ',') { ++pos; continue; }
            expect('}');
            break;
        }
    }
    skip_ws();
    if (pos != raw.size() || !has_format || !has_index || !has_items ||
        d.format != 1 || idx < 0 || static_cast<size_t>(idx) > d.items.size()) {
        throw BoardReject("Invalid board document");
    }
    d.index = static_cast<size_t>(idx);
    return d;
}

bool atomic_save_file(const std::filesystem::path& path, std::string_view raw) {
    std::filesystem::path tmp = path;
    tmp.replace_extension(".tmp");
    int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0) return false;
    size_t written = 0;
    while (written < raw.size()) {
        ssize_t n = ::write(fd, raw.data() + written, raw.size() - written);
        if (n > 0) {
            written += static_cast<size_t>(n);
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else {
            ::close(fd);
            return false;
        }
    }
    if (::fsync(fd) != 0) {
        ::close(fd);
        return false;
    }
    if (::close(fd) != 0) return false;
    if (::rename(tmp.c_str(), path.c_str()) != 0) return false;
    return true;
}

Board::Board(std::filesystem::path board_path)
    : path(std::move(board_path)), master(token_urlsafe(32)) {
    if (std::filesystem::exists(path)) {
        std::ifstream in(path, std::ios::binary);
        if (!in) throw std::runtime_error("Cannot open board file");
        std::ostringstream ss;
        ss << in.rdbuf();
        doc = BoardDoc::parse_direct(ss.str());
    }
    for (const auto& s : doc.items) {
        ids.insert(s.id);
        total_points += s.p.size();
    }
}

bool Board::validate_points(const Json& p, std::vector<int16_t>* out) {
    if (!p.is_array()) return false;
    const auto& arr = p.as_array();
    if (arr.empty() || arr.size() > 256 || (arr.size() % 2) != 0) return false;
    if (out) out->reserve(out->size() + arr.size());
    for (size_t i = 0; i < arr.size(); ++i) {
        if (!arr[i].is_int()) return false;
        int64_t n = arr[i].as_int();
        int64_t lim = (i % 2 == 0) ? kBoardWidth : kBoardHeight;
        if (n < 0 || n > lim) return false;
        if (out) out->push_back(static_cast<int16_t>(n));
    }
    return true;
}

void Board::peer_connected(uint64_t peer_id) {
    peers[peer_id] = PeerInfo{};
}

void Board::peer_disconnected(uint64_t peer_id) {
    if (assistant) {
        assistant->on_peer_disconnected(peer_id);
    }
    peers.erase(peer_id);
    cancel(peer_id);
}

void Board::send_raw(uint64_t peer_id, std::string raw) {
    if (peer_id == kAssistantPeerId) return;
    if (!peers.count(peer_id)) return;
    if (on_send) on_send(peer_id, std::move(raw));
}

void Board::send(uint64_t peer_id, const Json& data) {
    if (peer_id == kAssistantPeerId) return;
    if (!peers.count(peer_id)) return;
    if (on_send) on_send(peer_id, data.dump());
}

void Board::emit_raw(const std::string& raw, bool hosts_only) {
    for (const auto& [pid, info] : peers) {
        if (pid == kAssistantPeerId) continue;
        if (info.role == "host" || (!hosts_only && info.role == "draw")) {
            if (on_send) on_send(pid, raw);
        }
    }
}

void Board::emit(const Json& data, bool hosts_only) {
    emit_raw(data.dump(), hosts_only);
}

void Board::changed(Json event) {
    ++serial;
    dirty = true;
    if (on_dirty) on_dirty();
    event.set("rev", static_cast<int64_t>(serial));
    emit(event);
}

void Board::welcome(uint64_t peer_id, const std::string& role) {
    peers[peer_id].role = role;
    bool is_host = (role == "host");
    bool has_app = is_host && static_cast<bool>(exit_app);
    bool has_assistant = is_host && (assistant != nullptr);
    bool has_voice = voice_dir.has_value();
    bool has_mic = is_host && (has_voice || (assistant && assistant->has_whisper_mic()));
    bool has_tiny = is_host && has_voice;
    bool has_agents = is_host && (assistant && assistant->agents_enabled());

    std::string out;
    out.reserve(512 + doc.items.size() * 64);
    out.append("{\"op\":\"ready\",\"role\":");
    Json::append_escaped_string(out, role);
    out.append(",\"app\":");
    out.append(has_app ? "true" : "false");
    out.append(",\"assistant\":");
    out.append(has_assistant ? "true" : "false");
    out.append(",\"mic\":");
    out.append(has_mic ? "true" : "false");
    out.append(",\"tiny\":");
    out.append(has_tiny ? "true" : "false");
    out.append(",\"agents\":");
    out.append(has_agents ? "true" : "false");
    out.append(",\"doc\":");
    doc.append_json(out);
    out.append(",\"rev\":");
    out.append(std::to_string(serial));
    out.append(",\"active\":[");
    bool first = true;
    for (const auto& [_, s] : active) {
        if (!first) out.push_back(',');
        first = false;
        s.append_json(out);
    }
    out.append("],\"failed\":");
    out.append(failed ? "true" : "false");
    out.push_back('}');

    send_raw(peer_id, std::move(out));
}

void Board::cancel(uint64_t peer_id) {
    auto it = active.find(peer_id);
    if (it != active.end()) {
        std::string sid = std::move(it->second.id);
        active.erase(it);
        Json msg = Json::object();
        msg.set("op", "cancel");
        msg.set("id", std::move(sid));
        emit(msg);
    }
}

void Board::deny(uint64_t peer_id) {
    cancel(peer_id);
    peers[peer_id].role = "denied";
    if (on_close) on_close(peer_id, 4003, "Access ended");
}

void Board::commit(Stroke s) {
    for (size_t i = doc.index; i < doc.items.size(); ++i) {
        total_points -= doc.items[i].p.size();
    }
    doc.items.resize(doc.index);
    total_points += s.p.size();
    ids.insert(s.id);
    std::string op_name = (s.tool != "clear") ? "end" : "clear";
    std::string sid = s.id;
    doc.items.push_back(std::move(s));
    ++doc.index;
    Json ev = Json::object();
    ev.set("op", std::move(op_name));
    ev.set("id", std::move(sid));
    changed(std::move(ev));
}

bool Board::has_visible_ink() const {
    return doc.index > 0 && doc.items[doc.index - 1].tool != "clear";
}

void Board::handle_raw_message(uint64_t peer_id, std::string_view raw) {
    try {
        Json d = Json::parse(raw);
        command(peer_id, d);
    } catch (const std::exception&) {
        auto it = peers.find(peer_id);
        if (it == peers.end()) return;
        if (it->second.role == "new") {
            deny(peer_id);
            return;
        }
        cancel(peer_id);
        Json err = Json::object();
        err.set("op", "error");
        err.set("message", "Change rejected. Check the board.");
        send(peer_id, err);
    }
}

void Board::command(uint64_t peer_id, const Json& d) {
    check_board(d.is_object());
    const std::string& op = d.at("op").as_string();
    auto pit = peers.find(peer_id);
    check_board(pit != peers.end());
    PeerInfo& peer = pit->second;
    const std::string role = peer.role;
    bool host = (role == "host");

    if (role == "new") {
        check_board(op == "join");
        std::string token;
        if (const Json* t = d.find("token")) {
            check_board(t->is_string());
            token = t->as_string();
        }
        if (agent_key && constant_time_equal(token, *agent_key)) {
            for (const auto& [other_id, other] : peers) {
                if (other_id != peer_id && other.is_agent) {
                    throw BoardReject("Another agent is already connected");
                }
            }
            peer.is_agent = true;
            welcome(peer_id, "draw");
        } else {
            check_board(constant_time_equal(token, master));
            welcome(peer_id, "host");
        }
        return;
    }

    check_board(role == "host" || role == "draw");

    if (op == "close_app") {
        check_board(host && static_cast<bool>(exit_app));
        if (failed || !active.empty()) {
            Json err = Json::object();
            err.set("op", "error");
            err.set("message", "Check the board and wait for pending work before closing.");
            send(peer_id, err);
        } else {
            exit_app();
        }
        return;
    }

    if (op == "models") {
        check_board(host && assistant && assistant->agents_enabled());
        assistant->request_models(peer_id, d);
        return;
    }

    if (op == "ask" || op == "dictate" || op == "interrupt" || op == "identify") {
        check_board(host && assistant);
        assistant->handle(peer_id, d);
        return;
    }

    if (peer.is_agent) {
        check_board(op == "start" || op == "move" || op == "end" || op == "cancel" ||
                    op == "clear");
        if (op == "clear") {
            const Json* rev = d.find("rev");
            check_board(active.empty() && rev && rev->is_int() &&
                        static_cast<uint64_t>(rev->as_int()) == serial);
        }
    }

    if (op == "paper" || op == "image" || op == "name") {
        const Json& val_j = d.at("value");
        check_board(val_j.is_string());
        const std::string& value = val_j.as_string();
        if (op == "paper") {
            check_board(value == "night" || value == "day");
            doc.paper = value;
        } else if (op == "name") {
            int n = utf8_printable_len(value);
            check_board(host && n > 0 && n <= 40);
            doc.name = value;
        } else {
            check_board(host && is_valid_image_uri(value));
            doc.image = value;
        }
        Json ev = Json::object();
        ev.set("op", op);
        ev.set("value", value);
        changed(std::move(ev));
    } else if (op == "laser") {
        const Json& p = d.at("p");
        check_board(validate_points(p) && p.as_array().size() == 2);
        Json ev = Json::object();
        ev.set("op", "laser");
        ev.set("p", p);
        emit(ev);
    } else if (op == "start") {
        const std::string& sid = d.at("id").as_string();
        check_board(is_hex24(sid) && !ids.count(sid) && !active.count(peer_id));
        for (const auto& [_, st] : active) {
            check_board(st.id != sid);
        }
        const std::string& tool = d.at("tool").as_string();
        check_board(tool == "pen" || tool == "marker" || tool == "fine" || tool == "eraser");
        const Json& col_j = d.at("color");
        const Json& wid_j = d.at("width");
        check_board(col_j.is_int() && col_j.as_int() >= 0 && col_j.as_int() < 6);
        check_board(wid_j.is_int() && wid_j.as_int() >= 1 && wid_j.as_int() <= 96);
        std::vector<int16_t> pts;
        check_board(validate_points(d.at("p"), &pts));

        if (total_points >= 2000000 || ids.size() >= 15000) {
            Json err = Json::object();
            err.set("op", "error");
            err.set("message", "Board full. Export and start a new document.");
            send(peer_id, err);
            return;
        }

        Stroke s;
        s.id = sid;
        s.tool = tool;
        s.color = static_cast<int>(col_j.as_int());
        s.width = static_cast<int>(wid_j.as_int());
        s.p = std::move(pts);
        if (peer.is_agent) {
            s.agent = true;
            if (peer_id == kAssistantPeerId && assistant_offline) {
                s.offline = true;
            }
        }
        std::string raw;
        raw.reserve(128 + s.p.size() * 6);
        raw.append("{\"op\":\"start\",\"s\":");
        s.append_json(raw);
        raw.push_back('}');
        active.emplace(peer_id, std::move(s));
        emit_raw(raw);
    } else if (op == "move" || op == "end" || op == "cancel") {
        auto ait = active.find(peer_id);
        check_board(ait != active.end());
        Stroke& s = ait->second;
        const Json& at_j = d.at("at");
        check_board(d.at("id").as_string() == s.id && at_j.is_int() &&
                    at_j.as_int() == static_cast<int64_t>(s.p.size()));
        if (op == "cancel") {
            cancel(peer_id);
        } else if (op == "move") {
            check_board(s.p.size() < 40000);
            std::vector<int16_t> pts;
            check_board(validate_points(d.at("p"), &pts));
            std::string raw;
            raw.reserve(64 + pts.size() * 6);
            raw.append("{\"op\":\"move\",\"id\":");
            Json::append_escaped_string(raw, s.id);
            raw.append(",\"p\":[");
            for (size_t i = 0; i < pts.size(); ++i) {
                if (i > 0) raw.push_back(',');
                raw.append(std::to_string(pts[i]));
            }
            raw.append("]}");
            s.p.insert(s.p.end(), pts.begin(), pts.end());
            emit_raw(raw);
        } else {
            Stroke done = std::move(s);
            active.erase(ait);
            commit(std::move(done));
        }
    } else if (op == "undo" || op == "redo") {
        int64_t n = static_cast<int64_t>(doc.index) + (op == "undo" ? -1 : 1);
        if (n >= 0 && static_cast<size_t>(n) <= doc.items.size()) {
            doc.index = static_cast<size_t>(n);
            Json ev = Json::object();
            ev.set("op", "index");
            ev.set("value", n);
            changed(std::move(ev));
        }
    } else if (op == "clear") {
        check_board(ids.size() < 15000);
        Stroke clr;
        clr.tool = "clear";
        clr.id = token_hex(12);
        commit(std::move(clr));
    } else {
        throw BoardReject("Unknown op");
    }
}

}  // namespace doodle
