"""Offline drawing, live opt-in and Taildrop contract tests. No network peers."""

import asyncio
import base64
import json
import os
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import AsyncMock, patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from commands import commands, SHAPES
import transfer
from sketch import compile_lines

wb = runpy.run_path(str(ROOT / "whiteboard"))
for shape in SHAPES:
    for size in ("small", "large", "tiny"):
        for position in ("top left", "bottom right", "centre"):
            for stroke in compile_lines(
                commands(f"Draw a {size} blue {shape} on the {position}.")
            ):
                assert stroke["color"] in range(6)
                assert len(stroke["p"]) % 2 == 0
                assert all(
                    0 <= n <= (1600, 1000)[i % 2] for i, n in enumerate(stroke["p"])
                )
assert (
    len(
        compile_lines(
            commands("Draw a circle and a violet star and a small green square.")
        )
    )
    == 3
)
assert (
    len(compile_lines(commands("Draw the Omarchy logo in blue, centred on the board.")))
    > 6
)
assert commands("Draw the Omarchy logo in blue.") == commands(
    "Draw the Emerchie logo in blue."
)
for unsupported in [
    "draw a circle and erase everything",
    "draw a dolphin",
    "run shell",
    "draw a circle or triangle",
    "draw a line; send",
    "a" * 420,
    "draw a red blue star",
]:
    try:
        commands(unsupported)
    except ValueError:
        pass
    else:
        raise AssertionError(unsupported)
print(
    "PASS 117 size/position/shape combinations, wordmark, compound requests and rejection"
)
raw = "100.99.2.2\txps\n100.99.2.5\toff\toffline; last seen 5m ago\n192.168.1.2\tnot-tailnet\n-invalid\tno\nfd7a:115c:a1e0::1\tmobile\n"
assert transfer.targets(raw) == {"100.99.2.2": "xps", "fd7a:115c:a1e0::1": "mobile"}


class Client:
    pass


async def check():
    sent = []
    c = Client()
    board = SimpleNamespace(
        serial=5,
        active={},
        doc={"name": "../../board"},
        send=lambda c, m: sent.append(m),
    )

    async def mock(*args):
        if args == ("--targets",):
            return raw
        path = Path(args[0])
        assert (
            path.is_absolute()
            and path.name.startswith("board-")
            and args[1] == "100.99.2.2:"
        )
        assert path.read_bytes() == data
        paths.append(path)

    paths = []
    data = b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR\x00\x00\x06@\x00\x00\x03\xe8"
    request = dict(
        op="send_png", ip="100.99.2.2", rev=5, png=base64.b64encode(data).decode()
    )
    with patch.object(transfer, "cli", mock):
        await transfer.handle(board, c, dict(op="targets"))
        for fields in [
            dict(ip="bad:"),
            dict(ip="100.99.2.5"),
            dict(rev=1),
            dict(png="AAAA"),
        ]:
            await transfer.handle(board, c, request | fields)
            assert "error" in sent[-1] and not paths
        await transfer.handle(board, c, request)
        assert sent[-1]["sent"] == "xps" and not paths[0].exists()
        c.targets["100.99.2.2"] = "replacement"
        await transfer.handle(board, c, request)
        assert "error" in sent[-1] and len(paths) == 1
    with patch.object(transfer, "cli", AsyncMock(side_effect=FileNotFoundError)):
        await transfer.handle(board, c, dict(op="targets"))
        assert "Install Tailscale" in sent[-1]["error"]
    print(
        "PASS offline, stale, invalid and changed targets, missing Tailscale, cleanup"
    )
    with TemporaryDirectory() as d:
        b = wb["Board"](Path(d) / "board.json")
        b.folder = Path(d)
        b.peers[c] = "host"
        c.token = ""
        c.local = True
        b.send = lambda c, m: sent.append(m)
        choices = [
            dict(
                ifname="wlan0",
                addr_info=[
                    dict(local=ip) for ip in ["127.0.0.1", "192.168.1.55", "8.8.8.8"]
                ],
            )
        ]
        with patch(
            "subprocess.check_output", return_value=json.dumps(choices).encode()
        ):
            assert wb["networks"]() == {"192.168.1.55": "wlan0"}
        with patch.dict(
            b.live_request.__func__.__globals__,
            {"networks": lambda: {"127.0.0.2": "simulation"}},
        ):
            await b.live_request(c, dict(op="start_share", ip="8.8.8.8"))
            assert b.lan is None
            # Bind only test loopback, on an ephemeral port to avoid hardware or other hosts.
            original = b.listen
            b.listen = lambda ip, port, ctx: original(ip, 0, ctx)
            await b.live_request(c, dict(op="start_share", ip="127.0.0.2"))
            assert b.lan and len(b.fingerprint) == 64
            b.manage(dict(op="stop"))
            await b.remote.wait_closed()
            assert not b.lan and not b.grants
        print("PASS live sharing opt-in, address checks, TLS and stop")


asyncio.run(check())
