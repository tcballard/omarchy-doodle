import time
import subprocess, tempfile, runpy, os
from pathlib import Path
from playwright.sync_api import sync_playwright
from contextlib import contextmanager

ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)


@contextmanager
def server(tmp, stage=False, extras=()):
    proc = subprocess.Popen(
        ["python3", "-S", "whiteboard", "--data", str(tmp)]
        + (["--stage"] if stage else [])
        + list(extras),
        stdout=subprocess.PIPE,
        text=True,
    )
    try:
        for line in proc.stdout:
            if line.startswith("Private host "):
                yield line.split()[-1]
                return
        raise RuntimeError("host failed")
    finally:
        proc.terminate()
        proc.wait(timeout=10)


def launch(p, t, extra_args=()):
    root = t / "browser"
    root.mkdir(exist_ok=True)
    return p.chromium.launch(
        executable_path=os.getenv("BROWSER"),
        env={
            **os.environ,
            "HOME": str(root),
            "XDG_DATA_HOME": str(root / ".local/share"),
        },
        args=["--no-proxy-server", *extra_args],
    )


def wait(page, expression, arg=None, timeout=5):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if page.evaluate(expression, arg):
            return
        page.wait_for_timeout(30)
    raise AssertionError(expression)


def page(b, w, h, url, touch=False):
    t = b.new_page(viewport={"width": w, "height": h}, has_touch=touch)
    t.set_default_timeout(4500)
    t.on("pageerror", lambda e: print("JS ERROR", e, flush=True))
    t.on("console", lambda m: print("console", m.text) if m.type == "error" else None)
    t.goto(url)
    return t


if __name__ == "__main__":
    with (
        tempfile.TemporaryDirectory() as tmp,
        server(tmp) as url,
        sync_playwright() as p,
    ):
        b = launch(p, Path(tmp))
        h = page(b, 1440, 900, url)
        wait(h, "connected")
        h.mouse.move(460, 530)
        h.mouse.down()
        h.mouse.move(940, 290, steps=18)
        h.mouse.up()
        wait(h, "doc.index===1 && !live.size && !local.size")
        stroke = h.evaluate("doc.items[0]")
        assert len(stroke["p"]) >= 6 and stroke["p"][0] < stroke["p"][-2]
        h.keyboard.press("Control+z")
        wait(h, "doc.index===0")
        h.keyboard.press("Control+Shift+z")
        wait(h, "doc.index===1")
        h.reload()
        wait(h, "connected && doc.index===1")
        assert h.evaluate("doc.items[0]") == stroke
        h.keyboard.press("d")
        wait(h, "$('askBox').open")
        assert h.input_value("#description") == "", "Shortcut leaked into the prompt"
        b.close()
        print("PASS mouse drag, keyboard undo/redo, reload and clean prompt")
