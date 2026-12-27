"""Exercise real TinyASR in Chromium with a synthetic microphone."""

from smoke import *
import json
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
    with server(tmp, extras=["--port", "8887"]) as url:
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
        wait(h, "connected&&tiny()&&role==='host'")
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
        h.tap("#export")
        with h.expect_download() as down:
            h.get_by_text("PNG image", exact=True).tap()
        assert Path(down.value.path()).read_bytes().startswith(b"\x89PNG")
        print("PASS offline PNG export")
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
