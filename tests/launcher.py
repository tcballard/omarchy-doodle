"""Test the desktop install and window lifecycle with an isolated Chromium stand-in."""

from smoke import *
import json, xml.etree.ElementTree as ET
from urllib.parse import urlsplit
from http.client import HTTPConnection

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
    theme = tmp / ".local/state/omarchy/current/theme/colors.toml"
    theme.parent.mkdir(parents=True)
    theme.write_text('background="#100f17"\nforeground="#ffffff"\naccent="#679ace"')
    for agents in (False, True):
        (tmp / "window").unlink(missing_ok=True)
        install = ["./install-local"]
        if agents:
            install.extend(["--desktop", "--agent"])
        subprocess.run(install, env=env, check=True)
        desktop = (
            tmp / "data/applications/io.github.tcballard.omarchy_whiteboard.desktop"
        )
        assert "Name=Doodle" in desktop.read_text().splitlines()
        assert "Icon=" + desktop.stem in desktop.read_text().splitlines()
        icon = tmp / "data/icons/hicolor/scalable/apps" / (desktop.stem + ".svg")
        path = ET.parse(icon).find("{http://www.w3.org/2000/svg}path")
        assert path.get("stroke") == "#679ace"
        proc = subprocess.Popen([str(tmp / ".local/bin/omarchy-whiteboard")], env=env)
        try:
            for i in range(100):
                if (tmp / "window").exists():
                    break
                time.sleep(0.05)
            flags = json.loads((tmp / "window").read_text())
            url = next(a[6:] for a in flags if a.startswith("--app="))
            assert urlsplit(url).hostname == "doodle.localhost"
            window_class = "chrome-" + urlsplit(url).hostname + "__-Default"
            assert "StartupWMClass=" + window_class in desktop.read_text().splitlines()
            assert "--start-fullscreen" not in flags
            assert urlsplit(url).port == 8772
            # Only the app name and exact numeric loopback address are accepted.
            port = urlsplit(url).port
            for host, origin in [
                ("other.localhost", "other.localhost"),
                ("doodle.localhost", "127.0.0.1"),
                ("127.0.0.1", "doodle.localhost"),
            ]:
                client = HTTPConnection("127.0.0.1", port, timeout=3)
                client.request(
                    "GET",
                    "/sync",
                    headers={
                        "Host": f"{host}:{port}",
                        "Origin": f"http://{origin}:{port}",
                    },
                )
                assert client.getresponse().status in (403, 404)
                client.close()
            b = p.chromium.launch(executable_path=os.getenv("BROWSER"))
            h = page(b, 1024, 768, url, True)
            wait(h, 'connected && role==="host"')
            assert h.evaluate("isSecureContext && !!navigator.mediaDevices")
            assert h.title() == "Doodle"
            assert h.inner_text("header strong") == "Doodle"
            assert h.locator("svg.brand path").get_attribute("d") == path.get("d")
            wait(h, "favicon.dataset.color==='rgb(103, 154, 206)'")
            assert h.evaluate("$('picker').hidden") != agents
            assert h.evaluate("doc.index") == int(agents)
            h.touchscreen.tap(245, 340)
            wait(h, "n=>doc.index===n", 1 + int(agents))
            h.tap("#more")
            h.get_by_text("Close Doodle", exact=True).tap()
            h.get_by_text("Exit", exact=True).tap()
            assert proc.wait(timeout=8) == 0
            assert json.loads(
                (tmp / ".local/share/omarchy-whiteboard/board.json").read_text()
            )["index"] == 1 + int(agents)
            b.close()
            print(
                "PASS",
                "agent-enabled" if agents else "offline",
                "launcher, icon, local-only host, touch exit and save",
            )
        finally:
            if proc.poll() is None:
                proc.terminate()
                proc.wait(timeout=10)
