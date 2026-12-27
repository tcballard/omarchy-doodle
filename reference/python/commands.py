"""Small, deterministic English drawing vocabulary. Only emit bounded pen data."""

import json
import math
from pathlib import Path
import re

WORDMARK = json.loads((Path(__file__).resolve().parents[2] / "assets/omarchy.json").read_text())
HINT = "Try “Draw a blue circle on the left”, “Add a green arrow” or “Draw the Omarchy logo”."
COLOURS = {
    "red": "rose",
    "pink": "rose",
    "orange": "amber",
    "yellow": "amber",
    "purple": "violet",
    "blue": "blue",
    "green": "green",
    "white": "ink",
    "black": "ink",
    "ink": "ink",
    "rose": "rose",
    "amber": "amber",
    "violet": "violet",
}
SHAPES = {
    "circle",
    "oval",
    "square",
    "rectangle",
    "triangle",
    "line",
    "arrow",
    "star",
    "heart",
    "rocket",
    "wordmark",
    "diamond",
    "sun",
}


def commands(request):
    if not isinstance(request, str) or not 1 <= len(request) <= 400:
        raise ValueError(HINT)
    phrase = re.sub(r"[.,!?]+", " ", request.lower()).strip()
    phrase = re.sub(
        r"\b(?:o[ -]?marchy|o[ -]?mar[ -]?key|oh marky|emerchie|oh marcy|omarky|o monarchy|monarchy) (?:logoa?|wordmark)\b",
        "wordmark",
        phrase,
    )
    phrase = re.sub(r"\b(?:centred|centered|centre|middle)\b", "center", phrase)
    chunks = re.split(r"\s+(?:and then|and|then)\s+", phrase)
    if not 1 <= len(chunks) <= 3:
        raise ValueError(HINT)
    result = []
    for n, chunk in enumerate(chunks):
        words = chunk.split()

        def pick(options, default):
            hits = [w for w in words if w in options]
            if len(hits) > 1:
                raise ValueError(HINT)
            if hits:
                words.remove(hits[0])
                return hits[0]
            return default

        shape = pick(SHAPES, None)
        colour = COLOURS[pick(COLOURS, "blue")]
        size = pick({"small", "large", "big", "tiny"}, None)
        direction = "right"
        if "pointing" in words:
            if shape != "arrow":
                raise ValueError(HINT)
            words.remove("pointing")
            direction = pick({"left", "right", "up", "down"}, None)
            if not direction:
                raise ValueError(HINT)
        side = pick({"left", "right", "center"}, None)
        vertical = pick({"top", "bottom"}, None)
        if not shape or set(words) - set(
            "please draw sketch make add put me a an the on in at of to side board corner canvas".split()
        ):
            raise ValueError(HINT)
        x = {"left": 325, "center": 800, "right": 1275}.get(
            side, round(1600 * (n + 0.5) / len(chunks))
        )
        y = {"top": 235, "bottom": 765}.get(vertical, 500)
        r = {"small": 115, "tiny": 70, "big": 375, "large": 375}.get(size, 230)
        ar = 2.14 if shape == "wordmark" else 1.0
        bound = min(x, 1600 - x, 800 / len(chunks)) - 28
        if shape == "wordmark" and not size:
            r = 310
        r = min(r, bound / ar, y - 24, 976 - y)
        w = round(max(2, min(9, r * 0.024))) if shape == "wordmark" else 7

        def emit(code, ink=colour, width=w):
            result.append(f"{ink} {width} {code}")

        def xy(u, v):
            return f"{round(x + u * r)} {round(y + v * r)}"

        def line(pts, close=False, ink=colour):
            emit("M " + " L ".join(xy(*p) for p in pts) + (" Z" if close else ""), ink)

        def ellipse(u, v, a, b, ink=colour):
            emit(f"E {xy(u, v)} {round(a * r)} {round(b * r)}", ink)

        if shape == "wordmark":
            for path in WORDMARK:
                line([((u - 607.5) / 285, (v - 142.5) / 285) for u, v in path], True)
        elif shape in ("circle", "oval", "sun"):
            a = 0.62 if shape == "sun" else 1
            ellipse(0, 0, a, 0.62 if shape == "oval" else a)
            if shape == "sun":
                for i in range(12):
                    t = i * math.pi / 6
                    line([(math.cos(t) * z, math.sin(t) * z) for z in (0.79, 1)])
        elif shape in ("square", "rectangle"):
            h = 1 if shape == "square" else 0.59
            emit(f"R {xy(-1, -h)} {round(r * 2)} {round(r * 2 * h)}")
        elif shape == "line":
            line([(-1, 0), (1, 0)])
        elif shape == "arrow":
            u, v = {"left": (-1, 0), "right": (1, 0), "up": (0, -1), "down": (0, 1)}[
                direction
            ]
            emit(f"A {xy(-u, -v)} {xy(u, v)}")
        elif shape in ("triangle", "diamond", "star"):
            k = {"triangle": 3, "diamond": 4, "star": 10}[shape]
            pts = []
            for i in range(k):
                a = math.tau * i / k
                length = 0.43 if shape == "star" and i % 2 else 1
                pts.append((length * math.sin(a), -length * math.cos(a)))
            line(pts, True)
        elif shape == "heart":
            line(
                [
                    (
                        math.sin(t) ** 3,
                        -(
                            13 * math.cos(t)
                            - 5 * math.cos(2 * t)
                            - 2 * math.cos(3 * t)
                            - math.cos(4 * t)
                        )
                        / 18,
                    )
                    for t in (math.tau * i / 96 for i in range(96))
                ],
                True,
            )
        elif shape == "rocket":
            emit(
                f"M {xy(0, -1)} Q {xy(-0.52, -0.54)} {xy(-0.26, 0.45)} L {xy(0.26, 0.45)} Q {xy(0.52, -0.54)} {xy(0, -1)}"
            )
            ellipse(0, -0.28, 0.17, 0.17, "ink")
            ellipse(0, -0.28, 0.13, 0.13)
            for s in (-1, 1):
                line(
                    [
                        (0.32 * s, 0.02),
                        (0.54 * s, 0.28),
                        (0.55 * s, 0.63),
                        (0.26 * s, 0.41),
                    ]
                )
                line([(0.74 * s, 0.38), (0.74 * s, 0.85)], ink="violet")
            line([(-0.19, 0.52), (0, 1), (0.19, 0.52)], ink="amber")
            line([(-0.08, 0.54), (0, 0.76), (0.08, 0.54)], ink="rose")
    return result
