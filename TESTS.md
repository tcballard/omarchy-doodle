# Whiteboard v0.0.2 verification

Tested on x86-64 Linux with Chromium 143 at 1024 × 768 touch resolution, Python 3.12 and Playwright. No physical iPad, live provider credentials or Tailscale account were used. The optional Rust shortcut was not compiled. The Python host, WebAssembly recogniser and Chromium UI are the runtime included in the offline kit.

| Test | Result |
| --- | --- |
| Launcher | Installed into a temporary home. The Chromium launcher was intercepted, then the actual host was driven in headless Chromium. The session started private, accepted touch ink and saved it on touchscreen exit. |
| Voice | A synthetic English voice from FFmpeg Flite entered the browser through the test microphone. The AudioWorklet and real TinyASR worker transcribed “Draw the Omarchy logo.” The board stayed empty until confirmation. The result matched the expected wordmark strokes point for point. |
| Scale | One recorded worker pass took 406 ms. A separate run while recording the screen took 870 ms. Neither includes pause detection or model load. The WebAssembly heap reached about 90 MiB in a separate worker probe. Browser, host and temporary allocations add more. These figures cannot predict A8 latency or RAM. |
| Accuracy | Short synthetic commands sometimes produced no words or incorrect words. Omarchy context bias improved the demo. The exact regression phrase is a smoke test, not an accuracy study. Transcript review remains the default. |
| Local commands | All 117 tested size, shape and placement combinations produced bounded points. Unsupported requests and clear cancellation preserved the drawing. |
| Taildrop | Test CLI supplied an online XPS and an offline peer. Explicit approval produced the same bytes as local PNG export. Offline, stale and changed destinations, missing CLI and temporary file cleanup were exercised. No real machine received a file. |
| Sharing | TLS over loopback, permission checks, rejection, revocation, reconnect, identical ink, rotation, export, restart and 114-stroke stage playback passed. Mock network enumeration tested the live switch separately. |
| Agent | Existing adapter tests used replacement CLIs. The paired tablet was denied all eight host actions exercised, including Taildrop and voice. |

Run the portable suite with `./tests/run`. For browser checks use Playwright with Chromium, Pillow, certutil, OpenSSL and FFmpeg with flite. Set BROWSER to the Chromium executable if needed. Run the following sequentially with ports 8770, 8771 and 8887 free.

```sh
python3 tests/launcher.py
make test-standalone
make test-ask
make test
python3 tests/agent.py
```

See [the Orchard handoff](XPS-HANDOFF.md) for real microphone accuracy, latency, RAM, hardware and transfer checks.

---

# v0.0.1 verification • 27 December 2026

## Simulated results

Passed on x86-64 Linux with Python 3.12.16, Chromium 143.0.7499.0, Playwright 1.62.0 and Pillow 13.0.0. The test host uses Python -S and the included WebSocket library. Separate browser contexts model the XPS, tablet and viewer. The tablet connects to 127.0.0.2 over HTTPS/WSS using the app's isolated NSS certificate import. The host listens on 127.0.0.1. No certificate-error overrides. Input uses Chromium touch events. Device sizes are CSS pixels. This does not emulate an A8 processor or Orchard's graphics stack.

| Check | Observed result |
| --- | --- |
| Pairing and permissions | TLS 1.3 check passed. Declined fingerprint and invalid code failed. The host approved separate draw and view grants. Direct viewer commands for clear, undo and invite failed. A drawing grant could neither change the image nor stop sharing. |
| Live input | The XPS canvas already had the expected pixel with the tablet finger held down and the history count still zero. |
| Geometry | Touch at 25%, 50% and 75% across a 1024 × 768 tablet mapped to x = 400, 800 and 1200 at y = 500 on the 1600 × 900 XPS. The exported six-unit line had PNG bounds [397,497,1203,503) and the expected SVG path. Both opened in Chromium. |
| Layout and gestures | 1024 × 768 → 768 × 1024 → 390 × 844 → 1024 × 768 retained ink, aspect and visible controls. A two-finger pinch changed pan and scale without adding a dot. |
| Tools | Switched pen, fineliner and highlighter by touch, including a 38-unit highlight. Verified laser expiry, its absence from export, erasing in PNG and masking in SVG. |
| History | Twelve rapid undos and eleven redos, history branching and reversible clear converged across all three contexts. |
| Drop and rejoin | Closed the tablet socket during an active stroke. Unfinished marks disappeared. While disconnected, the XPS committed a new stroke. After rejoin all three documents were identical with 12 unique IDs. |
| Annotation | The XPS loaded a PNG background, the tablet added ink on light paper, and exports included the image and ink. |
| Revocation | Revoking removed the tablet document in the connected browser. Its old grant could not rejoin. Stop sharing disconnected the viewer. |
| Persistence | Checked the saved JSON before shutdown. Restarted on loopback alone, without the tablet listener. The document matched, including image and history. |
| Demo | 115 touch strokes including the rose circle. The host showed the correction, then the tablet undid it. The presenter showed the remaining 114 strokes. PNG and SVG reopened. |

## Timing

The standalone run measured a median of **38.2 ms**, nearest-rank p95 **58.1 ms**, maximum **59.9 ms** over 30 strokes after three warm-ups. A separate run during concurrent tests measured 36.7 ms median, 118.8 ms p95 and 148.6 ms maximum. The spread matters when testing the older tablet.

Each sample starts at the tablet's first pointermove event handler and ends at a host animation-frame callback that reads an opaque pixel on the new line before finger lift. Both contexts use the same machine clock. The probe includes browser scheduling and readback. It excludes physical touch sensing, actual Wi-Fi and display scanout. It gives no hardware latency guarantee.

## Repeat

Only the test suite needs the additional Python packages. On a Linux development host with Chromium, OpenSSL and certutil available, use a temporary test environment. The following pip step may require network access. The board itself needs no pip step.

```sh
python3 -m venv /tmp/whiteboard-test-env
. /tmp/whiteboard-test-env/bin/activate
python3 -m pip install playwright==1.62.0 Pillow==13.0.0
export BROWSER="$(command -v chromium)"
make test
make timing
make captures
```

Run each command separately with ports 8770 and 8771 free. Tests create private temporary documents and profiles. The capture script produces four actual browser screenshots and two exports in results/. All sketch coordinates enter through touch events. The code does not insert drawing state, prefill a background or composite a screenshot. The tests use a scripted socket close to simulate interruption. They do not model a silent radio outage.

## Physical acceptance still required

1. Confirm the current Orchard system can launch Chromium and enter the pairing code with the on-screen keyboard. Verify time, memory headroom, touch calibration and local storage. Keep the existing boot and power arrangement.
2. Verify the source IP is on Wi-Fi with the cable left in place. Compare the complete certificate fingerprint and request ID. Pair, draw slowly and rapidly and check that both displays follow before lift.
3. Rotate both ways, pinch and pan, then write for ten minutes. Check memory pressure with `free -h` and process usage with `ps -C chromium -o rss,comm`. Look for missed samples, thermal slowdown and redraw lag.
4. Film both screens together at high frame rate for actual finger-to-display latency. Check awake and resumed sessions. Try a connection interruption that leaves Orchard storage and boot untouched. Confirm there is no stuck ink or duplicate stroke.
5. Annotate a non-sensitive screenshot, export both formats, reopen them, revoke the tablet and stop sharing. Restart locally to verify persistence.
