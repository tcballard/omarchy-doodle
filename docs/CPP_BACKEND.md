# Doodle C++20 Backend & Native Qt Quick UI (`v0.2.0`)

This document summarises the native C++20 rewrite of the Doodle backend, benchmark results against the v0.1.0 Python implementation, architectural decisions for 2 GB ARM64 hardware (iPad mini 4 / Orchard Linux) and x86_64 Omarchy desktops, and the hardware verification handoff.

## Overview

All backend responsibilities have been reimplemented in zero-dependency modern C++20 built with CMake:

| Subsystem | Python v0.1.0 | C++20 v0.2.0 |
| --- | --- | --- |
| HTTP & WebSocket server | `whiteboard` + `vendor/websockets` | `cpp/src/http_ws.{hpp,cpp}` (`epoll`, `eventfd`, `signalfd`, RFC 6455) |
| Board state, undo/redo, atomic persistence | `whiteboard` (`Board`) | `cpp/src/board.{hpp,cpp}` (`int16_t` point storage, streaming `BoardDoc::parse_direct`, debounced atomic `.tmp` + `fsync` + `rename`) |
| Offline English drawing interpreter | `commands.py` | `cpp/src/commands.{hpp,cpp}` |
| Vector grammar compiler & animation scheduler | `sketch.py`, `draw` | `cpp/src/sketch.{hpp,cpp}` |
| Agent integration, model discovery & Whisper fallback | `sketch.py` (`Assistant`) | `cpp/src/assistant.{hpp,cpp}` (`setsid` + `killpg(SIGKILL)` timeout/cancel) |
| Stage drawing client | `draw` | `cpp/src/main_draw.cpp` + `cpp/src/ws_client.{hpp,cpp}` |
| Desktop launcher & lifecycle | `whiteboard` + `install-local` | `cpp/src/main_host.cpp` + POSIX `sh` `install-local` & `setup-voice` |
| Theme palette reader | `whiteboard` (`device_theme`) | `cpp/src/theme.{hpp,cpp}` (`--device-theme`) |

The existing frontend (`web/`), TinyASR WASM worker, wire protocols, `board.json` format, and loopback security boundaries are preserved unchanged. Python is no longer a runtime dependency; the original Python implementation is retained under `reference/python/` for differential verification.

## Runtime dependencies & binary footprint

Dynamic dependencies of the ARM64 (`aarch64-linux-gnu`) release binary (`readelf -d build-arm64/doodle-host`):
- `libstdc++.so.6`
- `libm.so.6`
- `libgcc_s.so.1`
- `libc.so.6`

Unstripped release sizes (GCC 16, `-O2`):
- `x86_64`: `doodle-host` 892 KB, `doodle-draw` 281 KB
- `aarch64`: `doodle-host` 706 KB, `doodle-draw` 221 KB

Use `-DDOODLE_STATIC_LIBSTDCPP=ON` if deploying to an older glibc/libstdc++ rootfs where the host `libstdc++` is newer than the target's.

## Before / after benchmarks

Measured on the same x86_64 Omarchy desktop with `bench/benchmark.py` running identical workloads against `python3 -S reference/python/whiteboard` (`bench/results-python.json`) and `./build/doodle-host` (`bench/results-cpp.json`).

| Metric | Python v0.1.0 | C++20 v0.2.0 | Change |
| --- | ---: | ---: | --- |
| Cold startup median (5 runs) | 84.26 ms | 1.43 ms | **58.9× faster** |
| First HTTP `GET /` median | 1.00 ms | 0.38 ms | **2.6× faster** |
| Idle memory (`VmRSS` / `Pss` / `Private_Dirty`) | 31.31 / 19.84 / 18.82 MB | 4.93 / 0.89 / 0.28 MB | **22.3× lower PSS** |
| Active memory after 1,200 strokes (`VmRSS` / `Pss`) | 32.88 / 21.30 MB | 5.92 / 1.62 MB | **13.2× lower PSS** |
| Empty-board `join` → `ready` RTT | 0.20 ms | 0.47 ms | **+0.27 ms slower** (first-client handshake/alloc variance; sub-millisecond) |
| Stroke `move` fanout latency (A → server → B) median | 0.082 ms | 0.034 ms | **2.4× faster** |
| Stroke `move` fanout latency p95 / p99 | 0.221 / 0.366 ms | 0.111 / 0.230 ms | **2.0× / 1.6× faster** |
| Sustained throughput (1,000 strokes / 7,000 msgs, 2 clients) | 4,821.6 strokes/s (33,752 msgs/s) | 7,425.7 strokes/s (51,980 msgs/s) | **1.54× higher** (client-limited) |
| Server CPU during throughput burst | 0.19 s | 0.04 s | **4.75× less CPU** |
| Large board (5,000 strokes / 500k ints, 2.42 MB JSON) load + startup | 113.65 ms | 9.74 ms | **11.7× faster** |
| Large board `ready` snapshot delivery | 17.75 ms | 8.12 ms | **2.2× faster** |
| Large board `undo` RTT median / p95 | 0.143 / 0.558 ms | 0.027 / 0.197 ms | **5.3× / 2.8× faster** |
| Large board save incl. 90 ms debounce | 98.32 ms | 95.41 ms | **1.03× faster** (dominated by 90 ms debounce + `fsync`) |
| Large board loaded memory (`VmRSS` / `Pss`) | 50.58 / 39.08 MB | 7.28 / 3.21 MB | **12.2× lower PSS** |
| Large board peak memory (`VmHWM`) | 57.58 MB | 14.57 MB | **3.95× lower peak** |

### Native Qt Quick UI vs Chromium (`doodle-ui` vs `doodle-host` + Chromium)

`build/doodle-ui` embeds `doodle_core` (board, HTTP/WS loopback stage server, and streaming assistant) directly inside a native Qt Quick (`QQuickPaintedItem`) window, eliminating Chromium completely:

| Metric | `doodle-host` + Chromium | Native Qt Quick `doodle-ui` | Change |
| --- | ---: | ---: | --- |
| Process count | 14 (1 host + 13 Chromium) | **1** | **14× fewer processes** |
| Total PSS memory | 350.2 MB | **71.7 MB** | **4.9× lower PSS (-278.5 MB)** |
| Total Private Dirty RAM | 166.5 MB | **31.3 MB** | **5.3× lower private RAM** |
| Cold window startup (offscreen) | ~500–1500+ ms | **~294 ms** | **Fast single-process launch** |

### Incremental Agent Stroke Streaming

In `cpp/src/assistant.cpp`, `StreamingCommandParser` reads agent `stdout` incrementally as tokens arrive (`agy`, `opencode`/`deepseek`/`fluence`, `claude`, `pi`, `grok`, custom adapters), compiles each completed command string as soon as its closing quote arrives, and feeds strokes directly into the live board animation queue while the model is still generating. Verified in `tests/differential.py` with a simulated 2.6 s streaming CLI: **time-to-first-stroke = 25 ms** (vs waiting 2,619 ms for process exit). Batch-only CLIs (`codex -o drawing.json`) continue to work transparently.

> **Honest notes on regressions and bottlenecks:**
> - Empty-board `join` → `ready` measured 0.47 ms on C++ vs 0.20 ms on Python (a 0.27 ms difference, well below a single display frame).
> - Large-board persistence (95.4 ms vs 98.3 ms) is intentionally dominated by the 90 ms debounce window and synchronous `fsync()` durability contract.
> - Sustained throughput is partly capped by the Python WebSocket benchmark driver; the **4.75× lower server CPU** reflects the real server-side efficiency gain.

## Rust launcher assessment

`src/main.rs` (21 lines) only `exec()`s `./whiteboard --app` (or `--help` on `--smoke-test`). With `doodle-host` compiled directly to a native binary that already handles `--smoke-test` and `--app`, the Rust launcher is **functionally redundant** and adds an unnecessary Rust/Cargo build dependency.

`src/main.rs` and `Cargo.toml` are kept intact in this branch only because the Omarchy App Starter policy script (`scripts/check.mjs`) asserts their presence for `kind: "app"`. Once the starter template check supports CMake/C++ apps, `src/main.rs`, `Cargo.toml`, `Cargo.lock`, and `rust-toolchain.toml` can be removed cleanly.

## Accounting for forthcoming v0.2.0 work

Without enabling any retired v0.1.0 network flags (`--share` and `--simulate` remain rejected with exit code 2), the C++20 backend provides clean extension seams for v0.2.0:
- `HttpWsServer::Config::bind_host` and `allowed_hosts` allow Orchard secondary/LAN listeners without rewriting socket setup.
- `HttpWsServer::extra_http_handler` allows registering pairing, Taildrop upload/download, and wireless-sharing HTTP routes cleanly alongside existing static and voice routes.
- `Board::peers` role dispatch cleanly accommodates additional capability roles (e.g. paired tablet peers) without altering core stroke serialisation.

## Remaining limitations

- **Playwright Python suites** (`tests/verify.py`, `tests/ask.py`, `tests/picker.py`, `tests/standalone.py`, `tests/launcher.py`, `tests/theme.py`) were not run in this environment because Python `playwright` is not installed; equivalent end-to-end browser verification was executed against real headless Chromium via `tests/browser_e2e.mjs` plus full protocol/agent/voice/CLI differential verification via `tests/differential.py`.
- **ARM64 binaries** were cross-compiled and ELF-verified on x86_64, not executed on physical Apple A8 / Orchard Linux hardware.
- **Real microphone & live LLM provider CLIs** were tested with deterministic substitutes; real mic + live agent acceptance requires manual desktop/iPad verification.

## Hardware testing handoff (iPad mini 4 & x86_64 desktop)

1. **Build for ARM64** (optionally with `-DDOODLE_STATIC_LIBSTDCPP=ON` for older target glibc/libstdc++):
   ```sh
   make build-arm64
   ```
2. **Copy to iPad mini 4 (Orchard Linux)** along with `web/`, `assets/`, and optional `voice/`:
   ```sh
   ./doodle-host --data ~/.local/share/omarchy-whiteboard --port 8770
   ```
3. **Verify on device**:
   - Check `/proc/$(pidof doodle-host)/smaps_rollup` (`Pss`) while idle and with a 5,000-stroke board loaded.
   - Open in Chromium on Orchard Linux, draw continuous finger strokes, test pinch-zoom, undo/redo, PNG/SVG export, and offline "Draw the Omarchy logo".
   - If using `install-local` on an x86_64 Omarchy desktop, run `./install-local` (or `./install-local --agent`), launch Doodle from the menu, draw, close via `… → Close Doodle`, and confirm the board reloads cleanly.
