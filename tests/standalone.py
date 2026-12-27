"""Exercise real TinyASR in Chromium with a synthetic microphone and a local Taildrop double."""

from smoke import *
import json
import socket
import sys

sys.path.insert(0, str(ROOT))
from commands import commands
from sketch import compile_lines

results = ROOT / "results"
results.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory() as d, sync_playwright() as p:
    tmp = Path(d)
    wav = tmp / "test.wav"
    subprocess.run(
        [
            "ffmpeg",
            "-loglevel",
            "error",
            "-f",
            "lavfi",
            "-i",
            "flite=text=Draw the Omarchy logo:voice=rms",
            "-af",
            "volume=2,adelay=850:all=1,apad=pad_dur=3",
            "-ar",
            "16000",
            "-ac",
            "1",
            str(wav),
        ],
        check=True,
    )
    dest = tmp / "received.png"
    fake = tmp / "tailscale"
    fake.write_text(f"""#!/usr/bin/env python3
from pathlib import Path
import sys,shutil
assert sys.argv[1:3]==['file','cp']
if sys.argv[3]=='--targets':
 print("100.71.1.6\\txps-13")
 print("100.71.1.8\\told-laptop\\toffline")
else:
 assert sys.argv[4]=='100.71.1.6:'
 shutil.copyfile(sys.argv[3],{str(dest)!r})
""")
    fake.chmod(0o700)
    os.environ["PATH"] = d + os.pathsep + os.environ["PATH"]
    with server(tmp, simulate=False, extras=["--port", "8887"]) as url:
        with socket.socket() as sock:
            assert sock.connect_ex(("127.0.0.2", 8771)) != 0
        b = p.chromium.launch(
            executable_path=os.getenv("BROWSER"),
            args=[
                "--no-proxy-server",
                "--use-fake-ui-for-media-stream",
                "--use-fake-device-for-media-stream",
                "--use-file-for-fake-audio-capture=" + str(wav),
            ],
        )
        h = page(b, 1024, 768, url, True)
        errors = []
        h.on("pageerror", lambda error: errors.append(str(error)))
        h.on(
            "request",
            lambda r: (
                errors.append(r.url)
                if not r.url.startswith("http://127.0.0.1:8887/")
                else None
            ),
        )
        wait(h, "connected&&tiny()&&role==='host'&&!devices.url")
        h.tap("#ask")
        wait(h, "backend==='offline'")
        h.tap("#record")
        wait(
            h,
            "!recorder&&!transcribing&&($('description').value||$('micStatus').textContent)",
            timeout=18,
        )
        text = h.input_value("#description")
        print("Mic result", repr(text), h.inner_text("#micStatus"), flush=True)
        h.screenshot(path=results / "Whiteboard-Voice.png")
        assert "omarchy" in text.lower() and "logo" in text.lower(), text
        assert h.evaluate("doc.index===0")
        h.tap("#go")
        wait(h, "!job && doc.index>1")
        expected = compile_lines(commands("Draw the Omarchy logo"))
        assert h.evaluate("items().map(s=>s.p)") == [s["p"] for s in expected]
        print(
            "PASS real local WebAudio → TinyASR → transcript review → wordmark strokes"
        )

        def draw(text):
            h.tap("#ask")
            wait(h, "backend==='offline'")
            h.fill("#description", text)
            n = h.evaluate("doc.index")
            h.tap("#go")
            wait(h, "n=>!job && doc.index>n", n)

        draw(
            "Draw a tiny star in amber at the top left and a tiny violet star at the top right"
        )
        draw("Add a green arrow at the bottom")
        h.wait_for_timeout(350)
        h.screenshot(path=results / "Whiteboard-Standalone.png")
        h.tap("#drop")
        h.locator("#panel .peer").filter(has_text="xps-13").tap()
        assert not dest.exists()
        wait(h, '!document.querySelector("#panel .primary").disabled')
        h.screenshot(path=results / "Whiteboard-Taildrop.png")
        h.get_by_text("Send PNG", exact=True).tap()
        wait(h, "$('notice').textContent.includes('Sent to xps-13')")
        assert dest.read_bytes().startswith(b"\x89PNG")
        h.tap("#export")
        with h.expect_download() as down:
            h.get_by_text("PNG image", exact=True).tap()
        assert Path(down.value.path()).read_bytes() == dest.read_bytes()
        print("PASS explicit Taildrop confirmation and exact PNG via fake CLI")
        for width, height in [(768, 1024), (1024, 768), (820, 600)]:
            h.set_viewport_size(dict(width=width, height=height))
            assert h.evaluate(
                "document.querySelector('header').scrollWidth<=innerWidth"
            )
        h.tap("#ask")
        h.fill("#description", "Clear the board")
        h.tap("#go")
        h.get_by_text("Close", exact=True).tap()
        snap = h.evaluate("doc")
        h.tap("#ask")
        h.fill("#description", "Paint something unspecified")
        h.tap("#go")
        wait(h, "$('micStatus').textContent.includes('Try')")
        assert h.evaluate("doc") == snap and not errors, errors
        b.close()
    assert json.loads((tmp / "board.json").read_text()) == snap
    print(
        "PASS offline persistence, rotation, clear confirmation, unsupported requests"
    )
