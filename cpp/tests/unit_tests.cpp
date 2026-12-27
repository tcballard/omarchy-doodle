#include "board.hpp"
#include "commands.hpp"
#include "crypto.hpp"
#include "json.hpp"
#include "sketch.hpp"
#include "theme.hpp"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#define CHECK(cond)                                                                      \
    do {                                                                                 \
        if (!(cond)) {                                                                   \
            std::cerr << "CHECK FAILED at " << __FILE__ << ":" << __LINE__ << ": " #cond \
                      << "\n";                                                           \
            std::exit(1);                                                                \
        }                                                                                \
    } while (0)

namespace fs = std::filesystem;
using namespace doodle;

namespace {

void test_json() {
    auto j = Json::parse(R"({"a":1,"b":2.5,"c":[true,false,null,"hi\n\u201c"],"d":{"k":"v"}})");
    CHECK(j.at("a").is_int() && j.at("a").as_int() == 1);
    CHECK(j.at("b").is_double() && !j.at("b").is_int());
    CHECK(j.at("c").as_array()[0].as_bool() == true);
    CHECK(j.at("c").as_array()[2].is_null());
    CHECK(j.at("c").as_array()[3].as_string() == "hi\n\xe2\x80\x9c");

    // Depth limit check
    std::string deep(100, '[');
    deep.append(100, ']');
    bool threw = false;
    try {
        Json::parse(deep, 64);
    } catch (const JsonError&) {
        threw = true;
    }
    CHECK(threw);

    // NaN/Inf serialization rejected
    threw = false;
    try {
        Json(std::nan("")).dump();
    } catch (const JsonError&) {
        threw = true;
    }
    CHECK(threw);
    std::cout << "PASS json\n";
}

void test_crypto() {
    // RFC 6455 example WebSocket accept key
    std::string key = "dGhlIHNhbXBsZSBub25jZQ==258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    auto digest = sha1(key);
    CHECK(base64_encode(digest) == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=");

    CHECK(constant_time_equal("abc", "abc"));
    CHECK(!constant_time_equal("abc", "abd"));
    CHECK(!constant_time_equal("abc", "abcd"));

    auto tok = token_urlsafe(32);
    CHECK(tok.size() == 43);
    auto hex = token_hex(12);
    CHECK(hex.size() == 24);

    std::vector<uint8_t> dec;
    CHECK(base64_decode_strict("SGVsbG8=", dec));
    CHECK(std::string(dec.begin(), dec.end()) == "Hello");
    CHECK(!base64_decode_strict("SGVsbG8!", dec));
    std::cout << "PASS crypto\n";
}

void test_board_protocol_and_stress() {
    fs::path tmp = fs::temp_directory_path() / ("doodle-unit-" + token_hex(6));
    fs::create_directories(tmp);
    fs::path bpath = tmp / "board.json";

    Board board(bpath);
    std::vector<std::pair<uint64_t, std::string>> sent;
    uint16_t closed_code = 0;
    board.on_send = [&](uint64_t pid, std::string raw) { sent.emplace_back(pid, std::move(raw)); };
    board.on_close = [&](uint64_t, uint16_t code, std::string) { closed_code = code; };

    // Bad token -> denied with 4003
    board.peer_connected(1);
    board.handle_raw_message(1, R"({"op":"join","token":"wrong"})");
    CHECK(closed_code == 4003);
    board.peer_disconnected(1);

    // Valid host join
    board.peer_connected(2);
    board.handle_raw_message(2, std::string(R"({"op":"join","token":")") + board.master + R"("})");
    CHECK(!sent.empty());
    Json ready = Json::parse(sent.back().second);
    CHECK(ready.at("op").as_string() == "ready" && ready.at("role").as_string() == "host");

    // Reject float coordinates (type(n) is int contract!)
    sent.clear();
    board.handle_raw_message(
        2, R"({"op":"start","id":"0123456789abcdef01234567","tool":"pen","color":1,"width":6,"p":[10.0,20]})");
    CHECK(Json::parse(sent.back().second).at("op").as_string() == "error");

    // Stress: 2,000 strokes + undo/redo + atomic save + reload
    for (int i = 0; i < 2000; ++i) {
        char idbuf[32];
        std::snprintf(idbuf, sizeof(idbuf), "%024x", i + 1);
        std::string sid(idbuf);
        board.handle_raw_message(
            2, R"({"op":"start","id":")" + sid + R"(","tool":"pen","color":1,"width":6,"p":[10,20]})");
        board.handle_raw_message(
            2, R"({"op":"move","id":")" + sid + R"(","at":2,"p":[30,40,50,60]})");
        board.handle_raw_message(
            2, R"({"op":"end","id":")" + sid + R"(","at":6})");
    }
    CHECK(board.doc.items.size() == 2000 && board.doc.index == 2000);
    CHECK(board.total_points == 12000);

    board.handle_raw_message(2, R"({"op":"undo"})");
    CHECK(board.doc.index == 1999);
    board.handle_raw_message(2, R"({"op":"redo"})");
    CHECK(board.doc.index == 2000);

    CHECK(atomic_save_file(bpath, board.doc.to_json_string()));
    Board reloaded(bpath);
    CHECK(reloaded.doc.items.size() == 2000 && reloaded.doc.index == 2000);
    CHECK(reloaded.total_points == 12000);

    fs::remove_all(tmp);
    std::cout << "PASS board protocol & 2,000-stroke stress\n";
}

void test_commands_and_sketch() {
    auto cmds = interpret_commands("Draw a blue circle on the left and a green star on the right", "assets");
    CHECK(cmds.size() == 2);
    auto strokes = compile_lines(cmds);
    CHECK(strokes.size() == 2);
    CHECK(strokes[0].color == 1 && strokes[1].color == 5);

    auto evs = schedule_events(strokes, 5.0, 60);
    CHECK(!evs.empty());
    CHECK(evs.front().msg.at("op").as_string() == "start");
    CHECK(evs.back().msg.at("op").as_string() == "end");
    std::cout << "PASS commands & sketch\n";
}

}  // namespace

int main() {
    test_json();
    test_crypto();
    test_board_protocol_and_stress();
    test_commands_and_sketch();
    std::cout << "ALL C++ UNIT TESTS PASSED\n";
    return 0;
}
