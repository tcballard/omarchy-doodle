"""Test the actual tablet and window lifecycle with an isolated Chromium stand-in."""

from smoke import *
import json
from urllib.parse import urlsplit

with tempfile.TemporaryDirectory() as folder, sync_playwright() as p:
    tmp = Path(folder)
    env = dict(
        os.environ,
        HOME=folder,
        XDG_DATA_HOME=folder + "/data",
        PATH=folder + os.pathsep + os.environ["PATH"],
    )
    shim = tmp / "chromium"
    shim.write_text("""#!/usr/bin/env python3
import json, os, sys, time
from pathlib import Path
Path(os.environ['HOME'],'window').write_text(json.dumps(sys.argv[1:]))
time.sleep(45)
""")
    shim.chmod(0o700)
    subprocess.run(["./install-local"], env=env, check=True)
    proc = subprocess.Popen([str(tmp / ".local/bin/omarchy-whiteboard")], env=env)
    try:
        for i in range(100):
            if (tmp / "window").exists():
                break
            time.sleep(0.05)
        flags = json.loads((tmp / "window").read_text())
        url = next(a[6:] for a in flags if a.startswith("--app="))
        assert urlsplit(url).hostname == "127.0.0.1" and "--start-fullscreen" in flags
        b = p.chromium.launch(executable_path=os.getenv("BROWSER"))
        h = page(b, 1024, 768, url, True)
        wait(h, 'connected && role==="host" && !devices.url')
        h.touchscreen.tap(245, 340)
        wait(h, "doc.index===1")
        h.tap("#more")
        h.get_by_text("Close Whiteboard", exact=True).tap()
        h.get_by_text("Exit", exact=True).tap()
        assert proc.wait(timeout=8) == 0
        assert (
            json.loads(
                (tmp / ".local/share/omarchy-whiteboard/board.json").read_text()
            )["index"]
            == 1
        )
        b.close()
        print("PASS launcher, local-only host, touch exit and save")
    finally:
        if proc.poll() is None:
            proc.terminate()
            proc.wait(timeout=10)
