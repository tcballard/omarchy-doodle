"""Draw a reproducible flight sketch with touch input, then capture actual app pages."""

from verify import *
import math, random

random.seed(25)
sin, cos, pi = math.sin, math.cos, math.pi


def ellipse(x, y, w, h, n=24, angle=0):
    return [
        (
            x
            + w * cos(i * 2 * pi / n) * cos(angle)
            - h * sin(i * 2 * pi / n) * sin(angle),
            y
            + w * cos(i * 2 * pi / n) * sin(angle)
            + h * sin(i * 2 * pi / n) * cos(angle),
        )
        for i in range(n + 1)
    ]


glyphs = {
    "M": (10, "0,10 1,0 1,0 4,8 4,8 9,0 9,0 9,10"),
    "o": (6, "4,4 2,3 0,5 0,9 2,10 5,9 5,5 3,3 2,4"),
    "n": (6, "0,4 0,10 0,6 3,3 5,4 5,9 6,10"),
    "s": (5, "4,4 2,3 0,5 1,6 5,7 4,10 1,10 0,9"),
    "h": (6, "0,0 0,10 0,7 2,4 4,3 5,5 5,10"),
    "t": (4, "2,1 2,8 2,10 4,9;0,4 4,4"),
    "L": (7, "1,0 0,10 0,10 6,10"),
    "i": (2, "1,4 1,10;1,1 1,1.2"),
    "f": (4, "2,13 1,6 1,0 3,0 4,1;0,5 4,5"),
    "!": (2, "1,0 1,7;1,10 1,10.1"),
    "O": (9, "5,0 2,0 0,3 0,8 3,10 7,9 8,5 7,1 4,0"),
    "r": (5, "0,4 0,10 0,6 2,4 4,4"),
    "b": (6, "0,0 0,10 0,7 2,4 5,4 5,8 3,10 0,9"),
    "a": (6, "5,4 2,3 0,6 0,10 3,10 5,6 5,4 5,9 6,10"),
    "d": (6, "5,4 2,3 0,6 0,10 3,10 5,7 5,0 5,9 6,10"),
    "g": (6, "5,4 2,3 0,6 0,10 3,10 5,6 5,4 5,11 4,14 1,14 0,13"),
    " ": (3, ""),
}


def text(word, x, y, size, tilt=0):
    start = x
    for ch in word:
        w, desc = glyphs[ch]
        dy = random.uniform(-0.24, 0.24)
        if desc:
            for path in desc.split(";"):
                p = []
                for pair in path.split():
                    u, v = map(float, pair.split(","))
                    p.append(
                        (
                            x + (u + 0.14 * (10 - v)) * size,
                            y + (v + dy) * size + tilt * (x - start),
                        )
                    )
                line(p)
        x += size * (w + 1.15)


def line(pts, jitter=1.25):
    global count
    r = rect
    draw(
        finger,
        [
            (
                r["x"] + (x + random.uniform(-jitter, jitter)) * r["width"] / 1600,
                r["y"] + (y + random.uniform(-jitter, jitter)) * r["height"] / 1000,
            )
            for x, y in pts
        ],
    )
    count += 1


def star(x, y, s):
    line(
        [
            (x, y - s),
            (x + 2, y - 3),
            (x + s * 0.75, y),
            (x + 2, y + 2),
            (x, y + s),
            (x - 3, y + 2),
            (x - s * 0.75, y),
            (x - 3, y - 3),
            (x, y - s),
        ],
        0.6,
    )


def color(c):
    t.locator("#colors button").nth(c).click()
    assert t.evaluate("settings[tool][0]") == c


def rocket(p):
    a = 0.66
    line([(718 + x * cos(a) - y * sin(a), 475 + x * sin(a) + y * cos(a)) for x, y in p])


def sketch():
    # The lettering, orbit, exhaust and rocket are all ordinary pen strokes.
    color(0)
    text("Moon shot", 115, 114, 8.9, -0.058)
    color(4)
    line([(111, 240), (195, 222), (385, 205), (568, 202), (610, 205)])
    line([(233, 239), (331, 225), (439, 221)])
    # lunar disc and craters
    color(2)
    line(ellipse(1310, 280, 158, 154, 40))
    line([(1201, 170), (1248, 142), (1325, 131), (1411, 165)])
    for x, y, w, h in [
        (1262, 227, 27, 24),
        (1332, 351, 34, 26),
        (1404, 259, 17, 22),
        (1231, 329, 14, 12),
        (1340, 185, 11, 9),
    ]:
        line(ellipse(x, y, w, h, 14, 0.3))
    line([(1383, 404), (1432, 356), (1453, 296)])
    t.click("#fine")
    assert t.evaluate("tool") == "fine"
    color(2)
    for i in range(9):
        a = 0.12 + i * 0.138
        line(
            [
                (1310 + 150 * cos(a), 280 + 147 * sin(a)),
                (1310 + 128 * cos(a), 280 + 121 * sin(a)),
            ]
        )
    t.click("#pen")
    assert t.evaluate("tool") == "pen"
    color(1)
    for i in range(7):

        def arc(u):
            return (876 + 267 * u, 284 - 224 * u + 174 * u * u)

        line([arc(i / 7), arc((i + 0.35) / 7), arc((i + 0.62) / 7)])
    line([(1119, 193), (1147, 236), (1147, 236), (1096, 243)])
    # fuselage
    color(0)
    rocket(
        [
            (-77, 122),
            (-93, 67),
            (-94, -24),
            (-79, -101),
            (-54, -159),
            (-19, -219),
            (0, -237),
            (0, -237),
            (25, -206),
            (60, -151),
            (85, -80),
            (94, 7),
            (88, 80),
            (76, 121),
            (76, 121),
            (38, 129),
            (-25, 132),
            (-78, 122),
        ]
    )
    rocket(
        [(-57, 131), (-66, 159), (-66, 159), (3, 165), (68, 158), (68, 158), (57, 130)]
    )
    rocket([(-71, -115), (-15, -103), (29, -105), (72, -115)])
    rocket(ellipse(0, -15, 46, 46, 25))
    color(1)
    rocket(ellipse(0, -15, 34, 34, 22))
    rocket([(-20, -17), (-15, -31), (-4, -35)])
    rocket(
        [
            (-94, 21),
            (-147, 62),
            (-161, 103),
            (-158, 177),
            (-158, 177),
            (-120, 134),
            (-78, 108),
        ]
    )
    rocket(
        [(93, 22), (145, 56), (162, 103), (159, 178), (159, 178), (125, 138), (80, 105)]
    )
    rocket([(-85, 84), (-27, 95), (39, 93), (85, 83)])
    rocket([(-86, 96), (-27, 106), (39, 104), (81, 96)])
    rocket([(-26, -173), (-4, -206), (9, -184)])
    t.click("#fine")
    assert t.evaluate("tool") == "fine"
    color(1)
    for i in range(6):
        rocket([(-54 + i * 15, -155 + i * 5), (-37 + i * 14, -179 + i * 6)])
    rocket([(70, -59), (75, -14), (72, 39)])
    t.click("#pen")
    assert t.evaluate("tool") == "pen"
    color(4)
    rocket(
        [
            (-54, 175),
            (-48, 219),
            (-26, 254),
            (-29, 219),
            (0, 301),
            (0, 301),
            (31, 218),
            (30, 249),
            (52, 211),
            (52, 175),
        ]
    )
    rocket([(-23, 180), (-13, 208), (0, 239), (22, 183)])
    rocket([(-72, 209), (-70, 254), (-59, 282)])
    rocket([(71, 190), (69, 234), (62, 258)])
    # launch plume
    color(0)
    line(
        [
            (483, 698),
            (418, 761),
            (418, 761),
            (383, 719),
            (324, 719),
            (281, 756),
            (282, 791),
            (250, 774),
            (212, 790),
            (203, 821),
            (164, 800),
            (119, 824),
            (107, 859),
            (108, 879),
            (147, 897),
            (224, 896),
            (245, 887),
            (273, 911),
            (320, 910),
            (347, 889),
            (400, 905),
            (451, 900),
            (482, 863),
            (476, 834),
            (515, 836),
            (551, 802),
            (543, 761),
            (569, 703),
        ]
    )
    t.click("#fine")
    assert t.evaluate("tool") == "fine"
    color(1)
    line([(309, 801), (319, 767), (344, 755), (374, 762)])
    line([(424, 846), (404, 822), (365, 819), (343, 843)])
    line([(175, 854), (198, 843), (218, 852)])
    line([(478, 773), (488, 745), (502, 728)])
    line([(604, 710), (599, 743)])
    line([(437, 678), (409, 696)])
    t.click("#pen")
    assert t.evaluate("tool") == "pen"
    color(5)
    text("Lift off!", 770, 777, 5.65, -0.028)
    line([(741, 828), (670, 816), (642, 781), (644, 720)])
    line([(619, 744), (644, 713), (644, 713), (661, 746)])
    color(2)
    text("Orbit", 1092, 568, 6, 0.025)
    line([(1288, 615), (1345, 598), (1371, 545), (1355, 472)])
    line([(1335, 506), (1353, 466), (1353, 466), (1388, 490)])
    color(4)
    for x, y, s in [
        (340, 439, 25),
        (724, 142, 16),
        (1083, 415, 22),
        (1410, 765, 27),
        (116, 594, 13),
        (1466, 103, 14),
    ]:
        star(x, y, s)
    color(1)
    for x, y, s in [
        (494, 340, 13),
        (997, 639, 16),
        (1234, 837, 16),
        (936, 94, 11),
        (248, 636, 13),
    ]:
        star(x, y, s)
    for x, y in [
        (250, 349),
        (441, 550),
        (168, 385),
        (649, 260),
        (1131, 100),
        (1492, 545),
        (883, 689),
        (1098, 862),
        (1391, 877),
        (1308, 720),
        (343, 589),
        (574, 188),
        (1010, 510),
    ]:
        line([(x, y), (x + 2, y + 2)])


if __name__ == "__main__":
    out = ROOT / "results"
    out.mkdir(exist_ok=True)
    with (
        tempfile.TemporaryDirectory() as tmp,
        server(tmp) as url,
        sync_playwright() as p,
    ):
        b = launch(p, Path(tmp))
        h = page(b, 1600, 900, url)
        t = page(b, 1024, 768, url, True)
        wait(h, "connected")
        h.click("#name")
        h.fill("#panel input", "Flight plan")
        h.get_by_text("Rename").click()
        wait(t, "connected")
        finger = touch(t)
        rect = t.locator("#ink").bounding_box()
        count = 0
        sketch()
        assert synced(t, h)["index"] == count
        t.wait_for_timeout(250)
        t.screenshot(path=out / "Doodle-Compact.png")
        color(3)
        line(ellipse(1010, 218, 192, 102, 31, -0.23))
        wait(h, "doc.index===" + str(count))
        h.screenshot(path=out / "Doodle-Desktop.png")
        t.click("#undo")
        wait(h, "doc.index===" + str(count - 1))
        wait(t, "n=>doc.index===n", count - 1)
        assert synced(t, h)["index"] == count - 1
        h.click("#present")
        h.wait_for_timeout(1850)
        h.screenshot(path=out / "Doodle-Presenter.png")
        h.keyboard.press("Escape")
        more(t, "Light paper")
        wait(h, "doc.paper==='day'")
        t.wait_for_timeout(250)
        t.screenshot(path=out / "Doodle-Paper.png")
        more(t, "Tokyo Night")
        wait(h, "doc.paper==='night'")
        for kind in ("png", "svg"):
            f = export(h, kind, out)
            check = b.new_page()
            check.goto(f.as_uri())
            assert check.evaluate("!!document.querySelector('img,svg')")
            check.close()
        print(
            "PASS",
            count,
            "touch strokes, circle, undo, presenter, light paper, exports reopened",
        )
