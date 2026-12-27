"""Verify the desktop board in local browser windows at different sizes."""

from smoke import *
import json, math, re, xml.etree.ElementTree as ET
from PIL import Image, ImageChops


def touch(t):
    c = t.context.new_cdp_session(t)

    def dispatch(kind, *pts):
        c.send(
            "Input.dispatchTouchEvent",
            dict(
                type="touch" + kind,
                touchPoints=[
                    {"x": x, "y": y, "id": i + 1, "radiusX": 5, "radiusY": 5}
                    for i, (x, y) in enumerate(pts)
                ],
            ),
        )

    return dispatch


def draw(t, points):
    t("Start", points[0])
    for p in points[1:]:
        t("Move", p)
    t("End")


def synced(*pages):
    for p in pages:
        wait(p, "connected && !local.size && !live.size")
    a = pages[0].evaluate("doc")
    for p in pages[1:]:
        wait(p, "d=>JSON.stringify(doc)===JSON.stringify(d)", arg=a)
    return a


def export(h, kind, tmp):
    h.click("#export")
    with h.expect_download() as down:
        h.get_by_text(
            kind.upper() + (" image" if kind == "png" else " drawing")
        ).click()
    path = tmp / ("board." + kind)
    down.value.save_as(path)
    return path


def more(t, name):
    t.click("#more")
    t.get_by_text(name, exact=True).click()


def check():
    with tempfile.TemporaryDirectory() as tmp, sync_playwright() as p:
        tmp = Path(tmp)
        with server(tmp) as url:
            b = launch(p, tmp)
            h = page(b, 1600, 900, url)
            t = page(b, 1024, 768, url, True)
            wait(h, "connected")
            wait(t, "connected")
            assert not h.locator("#drop,#link,#code").count()
            assert h.inner_text("#status") == "Local"
            h.evaluate("""()=>{
                window.rejections = 0
                socket.addEventListener('message', e=>{
                    if(JSON.parse(e.data).op==='error')window.rejections++
                })
                for (const op of ['targets','send_png','networks','start_share','invite'])
                    send({op})
            }""")
            wait(h, "window.rejections===5")
            assert h.evaluate("connected && doc.index===0")
            print("PASS desktop toolbar and rejection of retired device commands")
            r = t.locator("#ink").bounding_box()
            known = [
                (r["x"] + r["width"] * x, r["y"] + r["height"] * 0.5)
                for x in (0.25, 0.5, 0.75)
            ]
            finger = touch(t)
            finger("Start", known[0])
            finger("Move", known[1])
            wait(h, "live.size===1&&ctx.getImageData(550,500,1,1).data[3]>0")
            assert h.evaluate("doc.index===0")
            finger("Move", known[2])
            finger("End")
            d = synced(t, h)
            assert d["index"] == 1
            s = d["items"][0]
            assert s["p"] == [400, 500, 800, 500, 1200, 500], s
            print(
                "PASS finger-down visible before lift, 4:3 → 16:9 exact mapped points"
            )
            draw(
                finger,
                [
                    (
                        r["x"] + r["width"] * (0.5 + 0.4 * math.cos(i * math.pi / 30)),
                        r["y"]
                        + r["height"] * (0.5 + 0.41 * math.sin(i * math.pi / 30)),
                    )
                    for i in range(61)
                ],
            )
            wait(h, "doc.index===2")
            t.tap("#undo")
            wait(h, "doc.index===1")
            assert synced(h, t)["items"][0] == s
            print("PASS one touch on Undo after circling preserves the earlier stroke")
            for w, height in [(768, 1024), (390, 844), (1024, 768)]:
                t.set_viewport_size(dict(width=w, height=height))
                t.wait_for_timeout(120)
                box = t.locator("#ink").bounding_box()
                assert abs(box["width"] / box["height"] - 1.6) < 0.003
                assert t.evaluate(
                    """Array.from(document.querySelectorAll("header button, footer button")).every(e=>{let r=e.getBoundingClientRect();return !r.width||(r.left>=0&&r.right<=innerWidth&&r.bottom<=innerHeight)})"""
                )
                assert t.evaluate("doc.index===1")
            finger("Start", (350, 350))
            finger("Start", (350, 350), (550, 350))
            finger("Move", (320, 380), (640, 380))
            finger("End")
            assert t.evaluate("zoom>1&&dx!==0&&dy!==0")
            t.click("#reset")
            assert synced(t, h)["index"] == 1
            print(
                "PASS rotation, portrait and compact UI, gesture pan/zoom, no extra dot"
            )
            t.tap("#fine")
            assert t.evaluate("tool==='fine'")
            t.tap("#pen")
            t.tap("#pen")
            assert t.evaluate("tool==='pen'&&!menu.open")
            t.tap("#marker")
            assert t.evaluate("tool==='marker'")
            t.tap("#width")
            t.get_by_text("38 px").tap()
            draw(finger, [(320, 220), (530, 360)])
            wait(h, "doc.index===2&&doc.items[1].width===38")
            t.click("#undo")
            wait(h, "doc.index===1")
            print("PASS three pen tools, repeat tap and touch width selection")
            t.click("#laser")
            draw(finger, [(455, 370), (480, 375)])
            h.wait_for_selector("#beam")
            h.wait_for_selector("#beam", state="hidden")
            assert synced(t, h)["index"] == 1
            png = export(h, "png", tmp)
            svg = export(h, "svg", tmp)
            image = Image.open(png).convert("RGB")
            assert image.size == (1600, 1000) and image.getpixel((800, 500)) == (
                130,
                177,
                255,
            )
            assert ImageChops.difference(
                image, Image.new("RGB", image.size, image.getpixel((0, 0)))
            ).getbbox() == (397, 497, 1203, 503)
            path = ET.parse(svg).find("{http://www.w3.org/2000/svg}path")
            assert path.attrib["d"] == "M400 500Q800 500 1000 500L1200 500"
            check_page = b.new_page()
            for f in [png, svg]:
                check_page.goto(f.as_uri())
                assert check_page.evaluate("!!document.querySelector('img,svg')")
            print(
                "PASS laser expiry and exclusion, reopened PNG bounds and SVG centreline"
            )
            t.click("#eraser")
            draw(finger, [(512, 320), (512, 450)])
            wait(h, "doc.index===2")
            assert Image.open(export(h, "png", tmp)).getpixel((800, 500))[
                :3
            ] == image.getpixel((0, 0))
            assert "<mask " in export(h, "svg", tmp).read_text()
            t.click("#undo")
            wait(h, "doc.index===1")
            t.click("#pen")
            for i in range(10):
                t.touchscreen.tap(200 + i * 10, 240)
            wait(h, "doc.index===11")
            t.evaluate(
                "()=>{for(let i=0;i<12;i++)send({op:'undo'});for(let i=0;i<11;i++)send({op:'redo'})}"
            )
            wait(h, "doc.index===11")
            more(t, "Clear ink")
            t.locator(".danger").click()
            wait(h, "doc.items.at(-1).tool==='clear'&&items().length===0")
            t.click("#undo")
            wait(h, "items().length===11")
            wait(t, "doc.index===11 && doc.items.at(-1).tool==='clear'")
            assert synced(t, h)["index"] == 11
            print(
                "PASS eraser, rapid undo and redo, history branching, recoverable clear"
            )
            finger("Start", (200, 200))
            finger("Move", (285, 235))
            wait(h, "live.size===1")
            t.evaluate("socket.close()")
            wait(h, "live.size===0")
            finger("End")
            h.mouse.click(500, 300)
            wait(t, "connected&&doc.index===12")
            d = synced(h, t)
            assert len({x["id"] for x in d["items"]}) == len(d["items"]) == 12
            print(
                "PASS mid-stroke interruption discarded unfinished ink, missing host stroke restored once"
            )
            more(t, "Light paper")
            wait(h, "doc.paper==='day'")
            h.set_input_files("#file", png)
            wait(
                t,
                "doc.image.length>10&&document.querySelector('#picture').naturalWidth===1600",
            )
            draw(finger, [(350, 440), (440, 480)])
            wait(h, "doc.index===13")
            snapshot = synced(t, h)
            assert "<image " in export(h, "svg", tmp).read_text()
            assert Image.open(export(h, "png", tmp)).getpixel((410, 500))[:3] == (
                41,
                95,
                192,
            )
            print(
                "PASS light paper, selected PNG underlay and SVG/PNG annotation export"
            )
            h.wait_for_timeout(350)
            assert json.loads((tmp / "board.json").read_text()) == snapshot
        with server(tmp) as url:
            h = page(b, 1280, 800, url)
            wait(h, "connected")
            assert h.evaluate("doc") == snapshot
            assert h.inner_text("#status") == "Local"
            print(
                "PASS saved JSON before shutdown and offline local restart with same document"
            )
            b.close()


if __name__ == "__main__":
    check()
