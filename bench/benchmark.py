#!/usr/bin/env python3
"""Reproducible benchmark harness for Doodle backends (Python vs C++).

Measures identical workloads against any backend command implementing the Doodle
wire protocol and CLI contract:
  - Startup time (spawn -> Private host URL + HTTP/WS ready)
  - Idle and active memory (VmRSS, Pss, VmHWM from /proc/<pid>/*)
  - CPU consumption (utime + stime ticks during active workload)
  - Stroke latency (client A -> server -> client B fanout: median, p95, p99, max)
  - Stroke throughput (messages/sec and strokes/sec)
  - Persistence (atomic save time and board.json size for small & large boards)
  - Large-board performance (5,000 strokes / 500,000 ints: load, ready snapshot, undo/redo, RSS)
"""

import argparse
import asyncio
import json
import os
import secrets
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from urllib.parse import urlsplit
from http.client import HTTPConnection

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "vendor"))
from websockets.asyncio.client import connect

CLK_TCK = os.sysconf(os.sysconf_names["SC_CLK_TCK"])


def read_proc_mem(pid: int) -> dict:
    info = {}
    try:
        for line in Path(f"/proc/{pid}/status").read_text().splitlines():
            for key in ("VmRSS", "VmHWM", "VmSize", "Threads"):
                if line.startswith(key + ":"):
                    parts = line.split()
                    info[key] = int(parts[1])  # kB for Vm*, count for Threads
    except OSError:
        pass
    try:
        for line in Path(f"/proc/{pid}/smaps_rollup").read_text().splitlines():
            for key in ("Pss", "Rss", "Private_Dirty"):
                if line.startswith(key + ":"):
                    info[key] = int(line.split()[1])  # kB
    except OSError:
        pass
    return info


def read_proc_cpu(pid: int) -> float:
    try:
        stat = Path(f"/proc/{pid}/stat").read_text()
        rparen = stat.rfind(")")
        fields = stat[rparen + 2 :].split()
        utime = int(fields[11])
        stime = int(fields[12])
        return (utime + stime) / CLK_TCK
    except OSError:
        return 0.0


def percentile(values, p):
    if not values:
        return 0.0
    s = sorted(values)
    idx = min(len(s) - 1, max(0, int(round((p / 100.0) * (len(s) - 1)))))
    return s[idx]


def make_large_board(path: Path, n_strokes: int = 5000, pts_per_stroke: int = 50):
    items = []
    for i in range(n_strokes):
        base_x = (i * 17) % 1400
        base_y = (i * 13) % 800
        p = []
        for j in range(pts_per_stroke):
            p.append(min(1600, base_x + j * 3))
            p.append(min(1000, base_y + (j % 20) * 5))
        items.append(
            {
                "id": f"{i:024x}",
                "tool": "pen",
                "color": i % 6,
                "width": 6,
                "p": p,
            }
        )
    doc = {
        "format": 1,
        "name": "Large Benchmark Board",
        "paper": "night",
        "image": "",
        "items": items,
        "index": len(items),
    }
    raw = json.dumps(doc, separators=(",", ":"))
    path.write_text(raw)
    return len(raw)


def start_backend(cmd, data_dir: Path, port: int, extra_args=()):
    full_cmd = [*cmd, "--data", str(data_dir), "--port", str(port), *extra_args]
    t0 = time.perf_counter()
    proc = subprocess.Popen(
        full_cmd,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    url = None
    assert proc.stdout is not None
    for line in proc.stdout:
        if line.startswith("Private host "):
            url = line.split()[-1].strip()
            break
    t_ready = time.perf_counter() - t0
    if not url:
        err = proc.stderr.read() if proc.stderr else ""
        proc.kill()
        raise RuntimeError(f"Backend failed to start: {err}")
    return proc, url, t_ready


async def ws_connect(url: str):
    parts = urlsplit(url)
    token = parts.fragment
    port = parts.port
    ws = await connect(
        f"ws://127.0.0.1:{port}/sync",
        origin=f"http://127.0.0.1:{port}",
        proxy=None,
        compression=None,
        max_size=64_000_000,
    )
    t0 = time.perf_counter()
    await ws.send(json.dumps({"op": "join", "token": token}))
    raw = await ws.recv()
    t_ready_ms = (time.perf_counter() - t0) * 1000.0
    msg = json.loads(raw)
    assert msg["op"] == "ready", f"Expected ready, got {msg.get('op')}"
    return ws, msg, t_ready_ms


async def bench_startup(cmd, port: int, runs: int = 5):
    times_ms = []
    http_ms = []
    idle_mem = None
    for i in range(runs):
        with tempfile.TemporaryDirectory() as d:
            proc, url, t_ready = start_backend(cmd, Path(d), port + i)
            try:
                times_ms.append(t_ready * 1000.0)
                t0 = time.perf_counter()
                conn = HTTPConnection("127.0.0.1", port + i, timeout=5)
                conn.request("GET", "/", headers={"Host": f"127.0.0.1:{port + i}"})
                resp = conn.getresponse()
                body = resp.read()
                assert resp.status == 200 and len(body) > 100
                conn.close()
                http_ms.append((time.perf_counter() - t0) * 1000.0)
                if i == runs - 1:
                    await asyncio.sleep(0.15)
                    idle_mem = read_proc_mem(proc.pid)
            finally:
                proc.terminate()
                proc.wait(timeout=10)
    return {
        "runs": runs,
        "startup_median_ms": round(statistics.median(times_ms), 2),
        "startup_min_ms": round(min(times_ms), 2),
        "startup_max_ms": round(max(times_ms), 2),
        "first_http_median_ms": round(statistics.median(http_ms), 2),
        "idle_mem_kb": idle_mem,
    }


async def bench_active_workload(cmd, port: int):
    with tempfile.TemporaryDirectory() as d:
        tmp = Path(d)
        proc, url, _ = start_backend(cmd, tmp, port)
        try:
            ws_a, _, join_a_ms = await ws_connect(url)
            ws_b, _, join_b_ms = await ws_connect(url)
            connected_mem = read_proc_mem(proc.pid)

            # 1. Stroke fanout latency: 200 single-move strokes from A -> B
            latencies_ms = []
            for i in range(200):
                sid = f"{i + 1:024x}"
                t0 = time.perf_counter()
                await ws_a.send(
                    json.dumps(
                        {
                            "op": "start",
                            "id": sid,
                            "tool": "pen",
                            "color": i % 6,
                            "width": 6,
                            "p": [100 + i, 200],
                        }
                    )
                )
                # wait for B to receive start
                while True:
                    m = json.loads(await ws_b.recv())
                    if m.get("op") == "start" and m["s"]["id"] == sid:
                        break
                # drain A's own start
                while True:
                    m = json.loads(await ws_a.recv())
                    if m.get("op") == "start" and m["s"]["id"] == sid:
                        break

                t_move = time.perf_counter()
                await ws_a.send(
                    json.dumps(
                        {
                            "op": "move",
                            "id": sid,
                            "at": 2,
                            "p": [110 + i, 210, 120 + i, 220, 130 + i, 230],
                        }
                    )
                )
                while True:
                    m = json.loads(await ws_b.recv())
                    if m.get("op") == "move" and m["id"] == sid:
                        break
                latencies_ms.append((time.perf_counter() - t_move) * 1000.0)
                while True:
                    m = json.loads(await ws_a.recv())
                    if m.get("op") == "move" and m["id"] == sid:
                        break

                await ws_a.send(json.dumps({"op": "end", "id": sid, "at": 8}))
                while True:
                    m = json.loads(await ws_b.recv())
                    if m.get("op") == "end" and m["id"] == sid:
                        break
                while True:
                    m = json.loads(await ws_a.recv())
                    if m.get("op") == "end" and m["id"] == sid:
                        break

            # 2. Sustained throughput: 1,000 strokes x 5 move chunks (7,000 msgs)
            # Sent in batches of 32 strokes (224 msgs) to respect the 512-msg peer queue cap.
            n_strokes = 1000
            batch_size = 32
            moves_per_stroke = 5
            chunk_pts = [100, 100, 110, 110, 120, 120, 130, 130, 140, 140, 150, 150, 160, 160, 170, 170]
            cpu_before = read_proc_cpu(proc.pid)
            t_tp_start = time.perf_counter()

            async def drain_until_end(ws, expected_ends):
                seen = 0
                while seen < expected_ends:
                    m = json.loads(await ws.recv())
                    if m.get("op") == "end":
                        seen += 1

            for start_idx in range(0, n_strokes, batch_size):
                end_idx = min(n_strokes, start_idx + batch_size)
                count = end_idx - start_idx
                task_a = asyncio.create_task(drain_until_end(ws_a, count))
                task_b = asyncio.create_task(drain_until_end(ws_b, count))
                for i in range(start_idx, end_idx):
                    sid = f"aa{i:022x}"
                    await ws_a.send(
                        json.dumps(
                            {
                                "op": "start",
                                "id": sid,
                                "tool": "pen",
                                "color": i % 6,
                                "width": 6,
                                "p": [50, 50],
                            }
                        )
                    )
                    at = 2
                    for _ in range(moves_per_stroke):
                        await ws_a.send(
                            json.dumps({"op": "move", "id": sid, "at": at, "p": chunk_pts})
                        )
                        at += len(chunk_pts)
                    await ws_a.send(json.dumps({"op": "end", "id": sid, "at": at}))
                await asyncio.gather(task_a, task_b)
            t_tp_elapsed = time.perf_counter() - t_tp_start
            cpu_after = read_proc_cpu(proc.pid)
            active_mem = read_proc_mem(proc.pid)

            # Wait for atomic persistence ("saved" event)
            t_save_start = time.perf_counter()
            saved_seen = False
            while not saved_seen:
                try:
                    raw = await asyncio.wait_for(ws_a.recv(), timeout=2.0)
                    if json.loads(raw).get("op") == "saved":
                        saved_seen = True
                except TimeoutError:
                    break
            save_wait_ms = (time.perf_counter() - t_save_start) * 1000.0
            board_bytes = (tmp / "board.json").stat().st_size if (tmp / "board.json").exists() else 0

            await ws_a.close()
            await ws_b.close()

            total_msgs = n_strokes * (2 + moves_per_stroke)
            return {
                "join_empty_ms": round(join_a_ms, 2),
                "connected_mem_kb": connected_mem,
                "active_mem_kb": active_mem,
                "latency_move_fanout_ms": {
                    "samples": len(latencies_ms),
                    "median": round(statistics.median(latencies_ms), 3),
                    "p95": round(percentile(latencies_ms, 95), 3),
                    "p99": round(percentile(latencies_ms, 99), 3),
                    "max": round(max(latencies_ms), 3),
                },
                "throughput": {
                    "strokes": n_strokes,
                    "messages": total_msgs,
                    "elapsed_s": round(t_tp_elapsed, 3),
                    "strokes_per_sec": round(n_strokes / t_tp_elapsed, 1),
                    "messages_per_sec": round(total_msgs / t_tp_elapsed, 1),
                    "server_cpu_s": round(cpu_after - cpu_before, 3),
                },
                "persistence_after_burst": {
                    "saved_event_seen": saved_seen,
                    "wait_ms": round(save_wait_ms, 2),
                    "board_json_bytes": board_bytes,
                },
            }
        finally:
            proc.terminate()
            proc.wait(timeout=10)


async def bench_large_board(cmd, port: int):
    with tempfile.TemporaryDirectory() as d:
        tmp = Path(d)
        board_size = make_large_board(tmp / "board.json", n_strokes=5000, pts_per_stroke=50)
        proc, url, load_s = start_backend(cmd, tmp, port)
        try:
            loaded_mem = read_proc_mem(proc.pid)
            ws, ready, ready_ms = await ws_connect(url)
            assert ready["doc"]["index"] == 5000
            after_ready_mem = read_proc_mem(proc.pid)

            # Measure 50 undo + 50 redo round-trips
            undo_lat = []
            for _ in range(50):
                t0 = time.perf_counter()
                await ws.send(json.dumps({"op": "undo"}))
                while True:
                    m = json.loads(await ws.recv())
                    if m.get("op") == "index":
                        break
                undo_lat.append((time.perf_counter() - t0) * 1000.0)

            for _ in range(50):
                await ws.send(json.dumps({"op": "redo"}))
                while True:
                    m = json.loads(await ws.recv())
                    if m.get("op") == "index":
                        break

            # Measure persistence save time after a single undo on the large board
            t_save_t0 = time.perf_counter()
            await ws.send(json.dumps({"op": "undo"}))
            while True:
                m = json.loads(await ws.recv())
                if m.get("op") == "saved":
                    break
            large_save_ms = (time.perf_counter() - t_save_t0) * 1000.0
            final_mem = read_proc_mem(proc.pid)
            await ws.close()

            return {
                "board_json_bytes": board_size,
                "strokes": 5000,
                "points_ints": 500000,
                "load_startup_ms": round(load_s * 1000.0, 2),
                "ready_snapshot_ms": round(ready_ms, 2),
                "undo_rtt_median_ms": round(statistics.median(undo_lat), 3),
                "undo_rtt_p95_ms": round(percentile(undo_lat, 95), 3),
                "large_save_including_90ms_debounce_ms": round(large_save_ms, 2),
                "loaded_mem_kb": loaded_mem,
                "after_ready_mem_kb": after_ready_mem,
                "final_mem_kb": final_mem,
            }
        finally:
            proc.terminate()
            proc.wait(timeout=10)


async def run_all(args):
    cmd = args.cmd
    port = args.port
    results = {
        "label": args.label,
        "command": cmd,
        "startup": await bench_startup(cmd, port, runs=args.startup_runs),
        "active": await bench_active_workload(cmd, port + 20),
        "large_board": await bench_large_board(cmd, port + 30),
    }
    text = json.dumps(results, indent=2)
    if args.out:
        Path(args.out).write_text(text + "\n")
    print(text)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--label", required=True)
    p.add_argument("--port", type=int, default=18770)
    p.add_argument("--startup-runs", type=int, default=5)
    p.add_argument("--out", type=str)
    p.add_argument("cmd", nargs=argparse.REMAINDER)
    args = p.parse_args()
    if args.cmd and args.cmd[0] == "--":
        args.cmd = args.cmd[1:]
    if not args.cmd:
        p.error("Provide backend command after --")
    asyncio.run(run_all(args))


if __name__ == "__main__":
    main()
