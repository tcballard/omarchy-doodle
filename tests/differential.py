#!/usr/bin/env python3
"""Differential, protocol, agent, voice, and stress test suite: Python vs C++20."""

import asyncio
import base64
import json
import math
import os
import struct
import subprocess
import sys
import tempfile
import time
import wave
from http.client import HTTPConnection
from pathlib import Path
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "reference/python"))
sys.path.insert(0, str(ROOT / "vendor"))

from commands import commands as py_commands, SHAPES
from sketch import compile_lines as py_compile_lines, Invalid
from websockets.asyncio.client import connect


def run_diff_cli(binary: Path, mode: str, payload: str, *extra_args):
    res = subprocess.run(
        [str(binary), mode, *extra_args],
        input=payload,
        capture_output=True,
        text=True,
        timeout=10,
    )
    return res.returncode, res.stdout.strip(), res.stderr.strip()


def test_differential_commands_and_sketch(diff_cli: Path):
    # 1. All 13 shapes x 3 sizes x 3 positions = 117 combinations
    checked = 0
    for shape in sorted(SHAPES):
        for size in ("small", "large", "tiny"):
            for pos in ("top left", "bottom right", "centre"):
                req = f"Draw a {size} blue {shape} on the {pos}."
                py_cmds = py_commands(req)
                rc, out, err = run_diff_cli(diff_cli, "commands", json.dumps(req), str(ROOT / "assets"))
                assert rc == 0, f"C++ failed on {req!r}: {err}"
                cpp_cmds = json.loads(out)
                assert cpp_cmds == py_cmds, f"Command mismatch on {req!r}:\nPY:  {py_cmds}\nCPP: {cpp_cmds}"

                py_strokes = py_compile_lines(py_cmds)
                rc2, out2, err2 = run_diff_cli(diff_cli, "compile", json.dumps(cpp_cmds))
                assert rc2 == 0, f"C++ compile failed on {req!r}: {err2}"
                cpp_strokes = json.loads(out2)
                assert cpp_strokes == py_strokes, f"Stroke mismatch on {req!r}"
                checked += 1

    # 2. Compound requests, arrows, wordmark aliases, colour aliases
    extras = [
        "Draw a circle and a violet star and a small green square.",
        "Draw the Omarchy logo in blue, centred on the board.",
        "Draw the Emerchie logo in blue.",
        "Draw a red arrow pointing up at the top and a yellow sun on the right",
        "Please sketch a pink heart at the top and then a purple diamond at the bottom",
        "Draw an orange rocket in the middle",
        "Add a white line on the left",
    ]
    for req in extras:
        py_cmds = py_commands(req)
        rc, out, err = run_diff_cli(diff_cli, "commands", json.dumps(req), str(ROOT / "assets"))
        assert rc == 0, f"C++ failed on {req!r}: {err}"
        assert json.loads(out) == py_cmds, f"Mismatch on {req!r}"
        py_st = py_compile_lines(py_cmds)
        rc2, out2, err2 = run_diff_cli(diff_cli, "compile", json.dumps(py_cmds))
        assert rc2 == 0 and json.loads(out2) == py_st, f"Compile mismatch on {req!r}"

    # 3. Invalid commands rejected identically
    for bad in [
        "draw a circle and erase everything",
        "draw a dolphin",
        "run shell",
        "draw a circle or triangle",
        "draw a line; send",
        "a" * 420,
        "draw a red blue star",
        "draw a circle pointing left",
        "draw an arrow pointing sideways",
        "",
    ]:
        rc, _, _ = run_diff_cli(diff_cli, "commands", json.dumps(bad), str(ROOT / "assets"))
        assert rc != 0, f"Expected failure for {bad!r}"

    # 4. Full sketch grammar (M, L, Q, C, Z, E, R, A, T with punctuation)
    complex_lines = [
        "ink 6 M 200 320 Q 250 220 300 320 C 320 350 340 310 360 320 L 400 380 Z",
        "blue 5 E 800 420 90 55",
        "rose 5 R 600 350 400 180",
        "green 5 A 500 200 720 240",
        "amber 3 T 800 440 40 HELLO WORLD 0123456789 +-.,!?/:()'&=%",
        "white 2 M 100 100 L 200 200 M 300 300 L 400 400",
    ]
    py_st = py_compile_lines(complex_lines)
    rc, out, err = run_diff_cli(diff_cli, "compile", json.dumps(complex_lines))
    assert rc == 0, f"Complex compile failed: {err}"
    assert json.loads(out) == py_st, "Complex compile mismatch"

    # 5. Invalid sketch lines rejected identically
    for bad in [
        [],
        ["rose 5 M 500 500 L 800 2000"],
        ["ink 6 M 2 15 ;rm something"],
        ["blue 6 <script>"],
        ["red 2 L 5 6"],
        ["ink 2 M 20 inf"],
        ["blue 2 M 10 10 L 25"],
    ]:
        rc, _, _ = run_diff_cli(diff_cli, "compile", json.dumps(bad))
        assert rc != 0, f"Expected compile failure for {bad!r}"

    # 6. Moonshot plan validation
    moonshot = (ROOT / "examples/moonshot.json").read_text()
    rc, out, err = run_diff_cli(diff_cli, "plan", moonshot)
    assert rc == 0, f"Plan failed: {err}"
    assert json.loads(out) == json.loads(moonshot)

    # 7. Device theme differential
    with tempfile.TemporaryDirectory() as d:
        tmp = Path(d)
        rc, out, _ = run_diff_cli(diff_cli, "theme", "", d)
        assert rc == 0 and out == ""
        colors = tmp / ".local/state/omarchy/current/theme/colors.toml"
        colors.parent.mkdir(parents=True)
        colors.write_text('background="#ff0000"\nforeground="url(https://invalid)"\n')
        rc, out, _ = run_diff_cli(diff_cli, "theme", "", d)
        assert rc == 0 and out == ""
        colors.write_text('background="#fffafa"\nforeground="#151517"\naccent="#00694f"\n')
        rc, out, _ = run_diff_cli(diff_cli, "theme", "", d)
        assert rc == 0 and out == "fffafa15151700694f151517151517"

    print(f"PASS differential commands ({checked} combos + extras), sketch grammar, moonshot plan, theme")


async def test_live_server_and_cli(host_bin: Path, draw_bin: Path):
    # 1. Retired flags rejected with exit code 2 and "unrecognized arguments"
    for flag in (["--share", "192.168.1.2"], ["--simulate"]):
        res = subprocess.run([str(host_bin), *flag], capture_output=True, text=True, timeout=5)
        assert res.returncode == 2 and "unrecognized arguments" in res.stderr

    # 2. HTTP security headers, WebSocket protocol, stage, doodle-draw, offline ask, agent ask, whisper
    with tempfile.TemporaryDirectory() as d:
        tmp = Path(d)
        port = 18870

        # Create mock CLIs for agent & whisper tests
        fake_bin = tmp / "bin"
        fake_bin.mkdir()
        (fake_bin / "omarchy-default-agent").write_text("#!/bin/sh\necho codex\n")
        (fake_bin / "codex").write_text(
            """#!/usr/bin/env python3
import json, pathlib, sys
s = sys.stdin.read()
assert sys.argv[1] == 'exec' and '--output-schema' in sys.argv
if 'invalid response' in s:
    lines = ['invalid 0 broken']
else:
    lines = ['green 5 E 800 420 90 55']
pathlib.Path('drawing.json').write_text(json.dumps({'commands': lines}))
"""
        )
        (fake_bin / "agy").write_text(
            """#!/usr/bin/env python3
import json, sys
if sys.argv[1:] == ['models']:
    print('gemini-alpha\\tGemini Alpha')
    sys.exit()
data = {'commands': ['blue 5 E 400 400 80 80']}
print(json.dumps({'event': 'result', 'result': {'status': 'SUCCESS', 'structured_output': data}}))
"""
        )
        (fake_bin / "whisper-cli").write_text(
            """#!/usr/bin/env python3
import pathlib, sys, wave
with wave.open(sys.argv[sys.argv.index('-f') + 1]) as f:
    assert f.getframerate() == 16000 and f.getnchannels() == 1
pathlib.Path('words.txt').write_text('Draw a blue circle')
"""
        )
        (fake_bin / "claude").write_text(
            """#!/usr/bin/env python3
import sys, time
_ = sys.stdin.read()
sys.stdout.write('{"commands":[')
sys.stdout.flush()
sys.stdout.write('"blue 5 E 400 400 80 80",')
sys.stdout.flush()
time.sleep(1.2)
sys.stdout.write('"rose 5 E 800 400 80 80",')
sys.stdout.flush()
time.sleep(1.2)
sys.stdout.write('"green 5 E 1200 400 80 80"]}\\n')
sys.stdout.flush()
"""
        )
        for name in ("omarchy-default-agent", "codex", "agy", "claude", "whisper-cli"):
            (fake_bin / name).chmod(0o700)

        usage = tmp / "state/omarchy/agents/usage"
        usage.mkdir(parents=True)
        for name in ("codex", "agy", "claude"):
            (usage / f"{name}.json").write_text(json.dumps({"id": name, "tierLabel": "Pro"}))

        whisper_model = tmp / "whisper.bin"
        whisper_model.write_bytes(b"fake")

        env = dict(
            os.environ,
            HOME=str(tmp),
            XDG_STATE_HOME=str(tmp / "state"),
            PATH=str(fake_bin) + os.pathsep + os.environ["PATH"],
        )

        proc = subprocess.Popen(
            [
                str(host_bin),
                "--data", str(tmp / "data"),
                "--port", str(port),
                "--stage",
                "--agent",
                "--voice-dir", str(tmp / "no-voice"),
                "--whisper-model", str(whisper_model),
            ],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            env=env,
        )
        try:
            url = None
            for line in proc.stdout:
                if line.startswith("Private host "):
                    url = line.split()[-1].strip()
                    break
            assert url, "C++ host failed to print Private host URL"
            token = urlsplit(url).fragment

            # HTTP security checks
            conn = HTTPConnection("127.0.0.1", port, timeout=5)
            conn.request("GET", "/", headers={"Host": f"evil.localhost:{port}"})
            assert conn.getresponse().status == 403
            conn.close()

            conn = HTTPConnection("127.0.0.1", port, timeout=5)
            conn.request("GET", "/device-theme", headers={"Host": f"127.0.0.1:{port}"})
            assert conn.getresponse().status == 403
            conn.close()

            conn = HTTPConnection("127.0.0.1", port, timeout=5)
            conn.request(
                "GET", "/device-theme",
                headers={"Host": f"127.0.0.1:{port}", "Sec-Fetch-Site": "same-origin"},
            )
            r = conn.getresponse()
            assert r.status == 200 and r.getheader("Cache-Control") == "no-store"
            r.read()
            conn.close()

            conn = HTTPConnection("127.0.0.1", port, timeout=5)
            conn.request("GET", "/speech.js", headers={"Host": f"127.0.0.1:{port}"})
            r = conn.getresponse()
            assert r.status == 200 and "'wasm-unsafe-eval'" in (r.getheader("Content-Security-Policy") or "")
            r.read()
            conn.close()

            conn = HTTPConnection("127.0.0.1", port, timeout=5)
            conn.request("GET", "/", headers={"Host": f"127.0.0.1:{port}"})
            r = conn.getresponse()
            assert r.status == 200 and "'wasm-unsafe-eval'" not in (r.getheader("Content-Security-Policy") or "")
            assert r.getheader("X-Content-Type-Options") == "nosniff"
            r.read()
            conn.close()
            print("PASS C++ HTTP routing and security headers")

            # WebSocket host session
            ws = await connect(
                f"ws://127.0.0.1:{port}/sync",
                origin=f"http://127.0.0.1:{port}",
                proxy=None,
                compression=None,
            )
            await ws.send(json.dumps({"op": "join", "token": token}))
            ready = json.loads(await ws.recv())
            assert ready["op"] == "ready" and ready["role"] == "host"
            assert ready["assistant"] is True and ready["agents"] is True and ready["mic"] is True

            # Test identify & models discovery
            await ws.send(json.dumps({"op": "identify"}))
            ident = json.loads(await ws.recv())
            assert ident["op"] == "assistant" and ident["state"] == "identity"
            assert ident["backend"] == "codex" and "agy" in ident["choices"]

            await ws.send(json.dumps({"op": "models", "backend": "agy"}))
            models_msg = json.loads(await ws.recv())
            assert models_msg["op"] == "assistant" and models_msg["state"] == "models"
            assert models_msg["models"].get("gemini-alpha") == "Gemini Alpha"

            # Test whisper dictate
            pcm = struct.pack("<" + "h" * 8000, *([1000] * 8000))
            await ws.send(json.dumps({"op": "dictate", "audio": base64.b64encode(pcm).decode()}))
            m1 = json.loads(await ws.recv())
            assert m1["state"] == "transcribing"
            m2 = json.loads(await ws.recv())
            assert m2["state"] == "transcript" and m2["text"] == "Draw a blue circle"

            # Test offline ask
            rev = ready["rev"]
            await ws.send(
                json.dumps(
                    {
                        "op": "ask",
                        "backend": "offline",
                        "pinned": False,
                        "model": "",
                        "text": "Draw a blue circle",
                        "seconds": 1,
                        "mode": "new",
                        "rev": rev,
                    }
                )
            )
            done = False
            while not done:
                m = json.loads(await ws.recv())
                if "rev" in m and m["op"] != "saved":
                    rev = m["rev"]
                if m.get("op") == "assistant" and m.get("state") == "done":
                    assert m["count"] == 1
                    done = True

            # Test agent ask (replace mode with codex)
            await ws.send(
                json.dumps(
                    {
                        "op": "ask",
                        "backend": "codex",
                        "pinned": False,
                        "model": "",
                        "text": "Draw a green ellipse",
                        "seconds": 3,
                        "mode": "replace",
                        "rev": rev,
                    }
                )
            )
            done = False
            while not done:
                m = json.loads(await ws.recv())
                if "rev" in m and m["op"] != "saved":
                    rev = m["rev"]
                if m.get("op") == "assistant" and m.get("state") == "done":
                    assert m["count"] == 1
                    done = True

            # Test invalid agent response recovery (retries once then reports failure)
            await ws.send(
                json.dumps(
                    {
                        "op": "ask",
                        "backend": "codex",
                        "pinned": False,
                        "model": "",
                        "text": "invalid response",
                        "seconds": 3,
                        "mode": "replace",
                        "rev": rev,
                    }
                )
            )
            failed = False
            while not failed:
                m = json.loads(await ws.recv())
                if m.get("op") == "assistant" and m.get("state") == "failure":
                    assert "Invalid drawing" in m["message"]
                    failed = True

            print("PASS C++ agent routing, model discovery, whisper dictation, offline & agent ask")

            # Test incremental streaming TTFS: claude streams 3 strokes over 2.4s,
            # first stroke MUST arrive on WS long before CLI exits (<0.8s)!
            t_stream0 = time.perf_counter()
            await ws.send(
                json.dumps(
                    {
                        "op": "ask",
                        "backend": "claude",
                        "pinned": True,
                        "model": "",
                        "text": "Draw three circles",
                        "seconds": 5,
                        "mode": "replace",
                        "rev": rev,
                    }
                )
            )
            first_start_s = None
            stream_done = False
            while not stream_done:
                m = json.loads(await ws.recv())
                if "rev" in m and m["op"] != "saved":
                    rev = m["rev"]
                if m.get("op") == "start" and first_start_s is None:
                    first_start_s = time.perf_counter() - t_stream0
                if m.get("op") == "assistant" and m.get("state") == "done":
                    assert m["count"] == 3, f"Expected 3 streamed strokes, got {m}"
                    stream_done = True
            total_stream_s = time.perf_counter() - t_stream0
            assert first_start_s is not None and first_start_s < 0.8, (
                f"Expected streamed first stroke <0.8s (before 2.4s CLI exit), got {first_start_s:.2f}s"
            )
            print(
                f"PASS incremental stroke streaming (TTFS={first_start_s*1000:.0f}ms while CLI ran {total_stream_s*1000:.0f}ms)"
            )

            # Test native doodle-draw CLI (--again --ink -) against C++ host
            draw_res = subprocess.run(
                [
                    str(draw_bin),
                    "--data", str(tmp / "data"),
                    "--ink", "-",
                    "--delay", "0",
                    "--seconds", "1",
                    "--again",
                ],
                input="blue 5 E 800 500 100 100\n",
                capture_output=True,
                text=True,
                timeout=15,
            )
            assert draw_res.returncode == 0, f"doodle-draw failed: {draw_res.stderr}"
            assert "1 strokes confirmed" in draw_res.stdout
            print("PASS native C++ doodle-draw CLI against C++ host")

            await ws.close()
        finally:
            proc.terminate()
            proc.wait(timeout=10)
        assert not (tmp / "data/stage-session.json").exists()
        print("PASS clean stage shutdown & credential removal")


async def test_stress_concurrency(host_bin: Path):
    """Run 8 concurrent WS clients against host (great under ASan/UBSan)."""
    with tempfile.TemporaryDirectory() as d:
        tmp = Path(d)
        port = 18890
        proc = subprocess.Popen(
            [str(host_bin), "--data", str(tmp), "--port", str(port)],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        try:
            url = None
            for line in proc.stdout:
                if line.startswith("Private host "):
                    url = line.split()[-1].strip()
                    break
            assert url
            token = urlsplit(url).fragment

            async def worker(wid: int):
                ws = await connect(
                    f"ws://127.0.0.1:{port}/sync",
                    origin=f"http://127.0.0.1:{port}",
                    proxy=None,
                    compression=None,
                )
                await ws.send(json.dumps({"op": "join", "token": token}))
                ready = json.loads(await ws.recv())
                assert ready["op"] == "ready"
                for i in range(25):
                    sid = f"{wid:04x}{i:020x}"
                    await ws.send(
                        json.dumps(
                            {
                                "op": "start",
                                "id": sid,
                                "tool": "pen",
                                "color": wid % 6,
                                "width": 6,
                                "p": [100 + wid * 10, 100 + i * 5],
                            }
                        )
                    )
                    await ws.send(
                        json.dumps(
                            {
                                "op": "move",
                                "id": sid,
                                "at": 2,
                                "p": [120 + wid * 10, 120 + i * 5, 140 + wid * 10, 140 + i * 5],
                            }
                        )
                    )
                    await ws.send(json.dumps({"op": "end", "id": sid, "at": 6}))
                # Drain a bit then close
                await asyncio.sleep(0.05)
                await ws.close()

            await asyncio.gather(*(worker(i) for i in range(8)))
            await asyncio.sleep(0.2)
            doc = json.loads((tmp / "board.json").read_text())
            assert doc["index"] == 200 and len(doc["items"]) == 200
            print("PASS 8-client concurrent stress test (200 strokes persisted)")
        finally:
            proc.terminate()
            rc = proc.wait(timeout=10)
            err = proc.stderr.read()
            assert rc == 0, f"Host exited with {rc}: {err}"
            assert "ERROR: AddressSanitizer" not in err and "runtime error:" not in err, err


def main():
    build_dir = Path(sys.argv[1]) if len(sys.argv) > 1 else (ROOT / "build")
    diff_cli = build_dir / "doodle-diff-cli"
    host_bin = build_dir / "doodle-host"
    draw_bin = build_dir / "doodle-draw"

    test_differential_commands_and_sketch(diff_cli)
    asyncio.run(test_live_server_and_cli(host_bin, draw_bin))
    asyncio.run(test_stress_concurrency(host_bin))
    print("ALL DIFFERENTIAL & STRESS TESTS PASSED")


if __name__ == "__main__":
    main()
