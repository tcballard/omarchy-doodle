"""Run the actual CLI in wall-clock time against authenticated clients."""

from verify import *
import runpy
from websockets.sync.client import connect

with tempfile.TemporaryDirectory() as tmp, sync_playwright() as p:
    tmp = Path(tmp)
    saved = tmp / "board.json"
    saved.write_text('{"name":"untouched"}')
    with server(tmp, stage=True) as url:
        b = launch(p, tmp)
        h = page(b, 1600, 900, url)
        t = page(b, 1024, 768, url, True)
        wait(h, "connected")
        wait(t, "connected")
        token = json.loads((tmp / "stage-session.json").read_text())["key"]
        with connect(
            "ws://127.0.0.1:8770/sync", origin="http://127.0.0.1:8770", proxy=None
        ) as cli:
            cli.send(json.dumps(dict(op="join", token=token)))
            assert json.loads(cli.recv())["role"] == "draw"
            for op in ("models", "undo", "close_app", "paper", "image", "ask"):
                cli.send(json.dumps(dict(op=op, value="day")))
                assert json.loads(cli.recv())["op"] == "error"
        print(
            "PASS local agent denied model discovery, undo, exit, image, paper and generation"
        )
        cmd = ["python3", "-S", "draw", "--data", str(tmp), "--delay", "0"]
        proc = subprocess.Popen(cmd)
        wait(t, 'live.size>0&&!document.getElementById("agentTip").hidden')
        assert proc.wait(timeout=35) == 0
        wait(h, "doc.index===114")
        d = synced(h, t)
        rows = json.loads(Path("examples/moonshot.json").read_text())
        assert len(d["items"]) == len(rows) and all(
            s["agent"] and all(s[k] == v for k, v in r.items())
            for s, r in zip(d["items"], rows)
        )
        print("PASS live client, cursor, 114 strokes identical in both local windows")
        assert subprocess.run(cmd).returncode != 0
        assert subprocess.run(cmd + ["--again", "--seconds", "3"]).returncode == 0
        wait(h, "doc.index===229")
        assert h.evaluate("items().length===114")
        t.touchscreen.tap(384, 340)
        wait(h, "doc.index===230")
        assert subprocess.run(cmd + ["--again"]).returncode != 0
        t.click("#undo")
        wait(h, "doc.index===229")
        assert synced(h, t)["index"] == 229
        print("PASS repeat take, human ink and undo, refused overwrite")
        b.close()
    assert not (tmp / "stage-session.json").exists()
    assert saved.read_text() == '{"name":"untouched"}'
    print("PASS saved document untouched, stage credential removed")
