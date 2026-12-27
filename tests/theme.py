"""Desktop theme refresh leaves exported ink unchanged."""

from verify import *
from unittest.mock import patch

with tempfile.TemporaryDirectory() as d, sync_playwright() as p:
    tmp = Path(d)
    get_theme = runpy.run_path("whiteboard")["device_theme"]
    colors = tmp / ".local/state/omarchy/current/theme/colors.toml"
    colors.parent.mkdir(parents=True)
    with patch.dict(os.environ, HOME=d):
        assert get_theme() == ""
        colors.write_text('background="#ff0000"\nforeground="url(https://invalid)"')
        assert get_theme() == ""
        colors.write_text(
            'background="#fffafa"\nforeground="#151517"\naccent="#00694f"'
        )
        light_theme = get_theme()
        assert light_theme == "fffafa15151700694f151517151517"
        colors.write_text(
            'background="#100f17"\nforeground="#e5dfef"\naccent="#c2aaf4"'
        )
        with server(tmp) as url:
            b = launch(p, tmp)
            h = page(b, 729, 861, url)
            wait(h, "connected")
            accent = "getComputedStyle(document.querySelector('#export svg')).color"
            wait(h, accent + "==='rgb(194, 170, 244)'")
            h.mouse.click(350, 410)
            wait(h, "doc.index===1")
            before = export(h, "png", tmp).read_bytes()
            colors.write_text(
                'background="#efefef"\nforeground="#191919"\naccent="#9c2041"'
            )
            h.evaluate("window.dispatchEvent(new Event('focus'))")
            wait(h, accent + "==='rgb(156, 32, 65)'")
            assert export(h, "png", tmp).read_bytes() == before
            assert synced(h)["index"] == 1
            b.close()
            print("PASS theme refresh and identical PNG")
