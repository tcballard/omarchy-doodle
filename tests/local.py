"""Check local drawing and the desktop-only feature boundary."""

import subprocess
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from commands import commands, SHAPES
from sketch import compile_lines

for shape in SHAPES:
    for size in ("small", "large", "tiny"):
        for position in ("top left", "bottom right", "centre"):
            for stroke in compile_lines(
                commands(f"Draw a {size} blue {shape} on the {position}.")
            ):
                assert stroke["color"] in range(6)
                assert len(stroke["p"]) % 2 == 0
                assert all(
                    0 <= n <= (1600, 1000)[i % 2] for i, n in enumerate(stroke["p"])
                )
assert (
    len(
        compile_lines(
            commands("Draw a circle and a violet star and a small green square.")
        )
    )
    == 3
)
assert (
    len(compile_lines(commands("Draw the Omarchy logo in blue, centred on the board.")))
    > 6
)
assert commands("Draw the Omarchy logo in blue.") == commands(
    "Draw the Emerchie logo in blue."
)
for unsupported in [
    "draw a circle and erase everything",
    "draw a dolphin",
    "run shell",
    "draw a circle or triangle",
    "draw a line; send",
    "a" * 420,
    "draw a red blue star",
]:
    try:
        commands(unsupported)
    except ValueError:
        pass
    else:
        raise AssertionError(unsupported)
print(
    "PASS 117 size/position/shape combinations, wordmark, compound requests and rejection"
)
for flag in (["--share", "192.168.1.2"], ["--simulate"]):
    result = subprocess.run(
        [sys.executable, "-S", str(ROOT / "whiteboard"), *flag],
        capture_output=True,
        text=True,
        timeout=3,
    )
    assert result.returncode == 2 and "unrecognized arguments" in result.stderr
for file in ("tablet", "transfer.py", "receive-taildrop"):
    assert not (ROOT / file).exists()
print("PASS no secondary listener flags or device utilities")
