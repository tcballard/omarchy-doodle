"""Build the agent score from our exported SVG, via exact parametric centre lines."""

import math, re, json
from xml.etree import ElementTree
from pathlib import Path


def sample(node):
    path = node.get("d")
    if not path:
        return [int(node.get("cx")), int(node.get("cy"))]
    points = []
    for part in re.findall(r"[MLQ][^MLQ]+", path):
        n = list(map(float, part[1:].split()))
        x, y = n[-2:]
        if not points:
            points.append((x, y))
            continue
        a, b = points[-1]
        u, v = n[:2] if len(n) > 2 else ((a + x) / 2, (b + y) / 2)
        steps = max(
            1, math.ceil((math.hypot(a - u, b - v) + math.hypot(u - x, v - y)) / 4)
        )
        for i in range(1, steps + 1):
            t = i / steps
            points.append(
                (
                    (1 - t) ** 2 * a + 2 * t * (1 - t) * u + t * t * x,
                    (1 - t) ** 2 * b + 2 * t * (1 - t) * v + t * t * y,
                )
            )
    return [round(n) for pair in points for n in pair]


if __name__ == "__main__":
    svg = ElementTree.parse("examples/original.svg").getroot()[2:]
    assert len(svg) == 114
    colors = ["#e2e8fa", "#82b1ff", "#bb9af7", "#f58098", "#ffc078", "#9bd8a2"]
    lines = []
    # Start with the recognisable rocket. Finish with the title and gold underline.
    for lo, hi in [(36, 65), (28, 36), (11, 28), (65, 90), (90, 114), (0, 11)]:
        for node in svg[lo:hi]:
            w = int(node.get("stroke-width", "6"))
            lines.append(
                dict(
                    tool="pen" if w == 6 else "fine",
                    color=colors.index(node.get("stroke") or node.get("fill")),
                    width=w,
                    p=sample(node),
                )
            )
    Path("examples/moonshot.json").write_text(
        "[\n"
        + ",\n".join(json.dumps(s, separators=(",", ":")) for s in lines)
        + "\n]\n"
    )
