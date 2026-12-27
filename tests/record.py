"""Step the drawing client at 30 Hz and photograph Chromium after each batch."""

from verify import *
import math

driver = runpy.run_path("draw")
out = ROOT / "results"
out.mkdir(exist_ok=True)
fps = 30
length = 15
with (
    tempfile.TemporaryDirectory() as tmp,
    server(tmp, stage=True) as url,
    sync_playwright() as p,
):
    tmp = Path(tmp)
    b = launch(p, tmp)
    h = page(b, 1440, 900, url)
    t = b.new_page(
        viewport={"width": 1024, "height": 768}, device_scale_factor=1.5, has_touch=True
    )
    t.goto(url)
    wait(h, "connected")
    wait(t, "connected")
    t.wait_for_timeout(500)
    encoder = subprocess.Popen(
        [
            "ffmpeg",
            "-hide_banner",
            "-loglevel",
            "error",
            "-y",
            "-f",
            "image2pipe",
            "-vcodec",
            "mjpeg",
            "-framerate",
            str(fps),
            "-i",
            "pipe:0",
            "-an",
            "-vf",
            "scale=1440:1080:out_color_matrix=bt709:flags=lanczos,format=yuv420p",
            "-vcodec",
            "libx264",
            "-threads",
            "3",
            "-preset",
            "veryfast",
            "-crf",
            "16",
            "-color_primaries",
            "bt709",
            "-color_trc",
            "bt709",
            "-colorspace",
            "bt709",
            "-movflags",
            "+faststart",
            str(out / "Moonshot.mp4"),
        ],
        stdin=subprocess.PIPE,
    )

    def grab(n=1):
        pic = t.screenshot(type="jpeg", quality=95)
        for _ in range(n):
            encoder.stdin.write(pic)

    grab(4)
    rows = driver["plan"](ROOT / "examples/moonshot.json")
    # A synchronous socket lets the recorder wait for each real browser redraw.
    from websockets.sync.client import connect

    token = json.loads((tmp / "stage-session.json").read_text())["key"]
    with connect(
        "ws://127.0.0.1:8770/sync", origin="http://127.0.0.1:8770", proxy=None
    ) as client:
        client.send(json.dumps(dict(op="join", token=token)))
        assert json.loads(client.recv())["role"] == "draw"
        schedule = list(driver["events"](rows, length, fps))
        n = 0
        committed = 0
        pen = 0
        for frame in range(length * fps + 1):
            while n < len(schedule) and schedule[n][0] <= frame / fps:
                _, m = schedule[n]
                n += 1
                client.send(json.dumps(m))
                while True:
                    reply = json.loads(client.recv())
                    if reply["op"] != "saved":
                        break
                assert reply["op"] == m["op"], reply
                if m["op"] == "start":
                    pen = 2
                if m["op"] == "move":
                    pen += len(m["p"])
                if m["op"] == "end":
                    committed += 1
                    pen = 0
            wait(
                t,
                "([index,points])=>!frame&&doc.index===index&&([...live.values()][0]?.p.length||0)===points",
                [committed, pen],
            )
            grab()
            if frame % 60 == 0:
                print(frame, committed, flush=True)
        assert committed == len(rows) == 114
    wait(t, "document.getElementById('agentTip').hidden")
    grab(16)
    finger = touch(t)
    t.get_by_title("Rose", exact=True).tap()
    t.wait_for_timeout(150)
    r = t.locator("#ink").bounding_box()
    for i in range(32):
        a = math.pi * 2 * i / 31
        x = 1010 + 192 * math.cos(a) * 0.974 + 102 * math.sin(a) * 0.225
        y = 218 - 192 * math.cos(a) * 0.225 + 102 * math.sin(a) * 0.974
        finger(
            "Start" if i == 0 else "Move",
            (r["x"] + r["width"] * x / 1600, r["y"] + r["height"] * y / 1000),
        )
        t.evaluate("()=>new Promise(resolve=>requestAnimationFrame(()=>resolve(true)))")
        grab()
    finger("End")
    wait(h, "doc.index===115")
    grab(21)
    t.tap("#undo")
    wait(h, "doc.index===114")
    wait(t, "n=>doc.index===n", 114)
    assert synced(t, h)["index"] == 114
    t.wait_for_timeout(180)
    grab(46)
    encoder.stdin.close()
    assert encoder.wait() == 0
    print("PASS 114 client strokes, 1 manual stroke, undo", flush=True)
    b.close()
