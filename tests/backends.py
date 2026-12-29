"""Exercise CLI protocols without user credentials, external models or the network."""

import asyncio
import os
from pathlib import Path
import sys
import tempfile
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "reference/python"))
import sketch

FAKE = """#!/usr/bin/env python3
import json, os, pathlib, sys
cmd = pathlib.Path(sys.argv[0]).name
args = sys.argv[1:]
if cmd == "omarchy-models":
    assert args == ["overlay", "pi", "my-model"]
    print("extension.js", "provider", "my-model", sep=chr(10))
    sys.exit()
if cmd == "grok":
    text = pathlib.Path(args[args.index("--prompt-file")+1]).read_text()
    assert "--no-subagents" in args and "--disable-web-search" in args
else:
    text = sys.stdin.read()
assert "draw a test" in text and "commands" in text
if cmd == "pi":
    assert "--no-tools" in args
    assert ("--extension" in args) == (os.environ["CHOICE"]=="local")
s = json.dumps({"commands":["green 5 E 200 200 75 75"]})
if cmd == "opencode":
    assert json.loads(os.environ["OPENCODE_CONFIG_CONTENT"])["permission"]["*"]=="deny"
    print(json.dumps({"type":"step_start"}))
    print(json.dumps({"type":"text", "part":{"text":s}}))
else:
    print(s)
"""


async def check(tmp):
    for exe in ["pi", "grok", "opencode", "omarchy-models", "other"]:
        (tmp / exe).write_text(FAKE)
        (tmp / exe).chmod(0o700)
    (tmp / "local-model").write_text("my-model")
    (tmp / "python3").symlink_to(sys.executable)
    with (
        patch.dict(os.environ, PATH=str(tmp)),
        patch.object(sketch, "DEFAULTS", tmp),
        patch.object(sketch, "ADAPTERS", tmp),
    ):
        for name in ["pi", "local", "grok", "opencode", "other"]:
            (tmp / "agent").write_text(name)
            os.environ["CHOICE"] = name
            assert await sketch.selected() == name
            strokes = await sketch.compose(name, "draw a test")
            assert len(strokes) == 1 and strokes[0]["color"] == 5
            print("PASS", name, "CLI protocol")
        for name in ["no-such-agent", "../other", "", "other --shell"]:
            (tmp / "agent").write_text(name)
            try:
                await sketch.selected()
            except sketch.Invalid:
                continue
            raise AssertionError(name)
        print("PASS missing and invalid selections rejected")


with tempfile.TemporaryDirectory() as folder:
    asyncio.run(check(Path(folder)))
