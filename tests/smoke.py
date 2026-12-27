import time
import subprocess, tempfile, runpy, os
from pathlib import Path
from playwright.sync_api import sync_playwright
from contextlib import contextmanager

ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)


@contextmanager
def server(tmp, simulate=True, stage=False, extras=()):
    proc = subprocess.Popen(
        ["python3", "-S", "whiteboard", "--data", str(tmp)]
        + (["--simulate"] if simulate else [])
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
    runpy.run_path("tablet")["profile"](root, t / "127.0.0.2/host.pem")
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


def pair(h, t, draw=True):
    h.locator("#link").click()
    h.get_by_text("New pairing code").click()
    code = h.locator("output").inner_text()
    t.fill("#code", code)
    t.get_by_role("button", name="Pair device", exact=True).click()
    h.get_by_text("Allow drawing" if draw else "View only", exact=True).last.click()
    wait(t, "connected")
    h.get_by_text("Close", exact=True).click()
    t.wait_for_timeout(150)


if __name__ == "__main__":
    with (
        tempfile.TemporaryDirectory() as tmp,
        server(tmp) as url,
        sync_playwright() as p,
    ):
        b = launch(p, Path(tmp))
        h = page(b, 1440, 900, url)
        t = page(b, 1024, 768, "https://127.0.0.2:8771/", True)
        pair(h, t)
        t.touchscreen.tap(400, 400)
        wait(h, "doc.index===1")
        (ROOT / "results").mkdir(exist_ok=True)
        t.screenshot(path=ROOT / "results/smoke.png")
        print("ok")
