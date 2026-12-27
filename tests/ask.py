"""Test the host pipeline using deterministic substitutes for the two external CLIs.
Chromium, WebAudio capture, the board server, permissions and strokes are real.
"""

from verify import *
import wave, math, struct, time, sys

sys.path.insert(0, str(ROOT))
from sketch import compile_lines, Invalid

for bad in [
    [],
    ["rose 5 M 500 500 L 800 2000"],
    ["ink 6 M 2 15 ;rm something"],
    ["blue 6 <script>"],
    ["red 2 L 5 6"],
    ["ink 2 M 20 inf"],
    ["blue 2 M 10 10 L 25"],
]:
    try:
        compile_lines(bad)
    except Invalid:
        pass
    else:
        raise AssertionError(bad)
print("PASS invalid geometry and non-drawing commands blocked")
with tempfile.TemporaryDirectory() as d, sync_playwright() as p:
    tmp = Path(d)
    model = tmp / "model"
    model.touch()
    with wave.open(str(tmp / "test.wav"), "wb") as f:
        f.setparams((1, 2, 16000, 0, "NONE", "NONE"))
        f.writeframes(
            b"".join(
                struct.pack(
                    "<h", int(12000 * math.sin(i * 0.2)) if 8000 < i < 30000 else 0
                )
                for i in range(72000)
            )
        )
    (tmp / "whisper-cli").write_text("""#!/usr/bin/env python3
import wave,pathlib,sys
with wave.open(sys.argv[sys.argv.index('-f')+1]) as f:
 assert f.getframerate()==16000 and f.getnchannels()==1 and f.getnframes()>4000
 assert max(f.readframes(f.getnframes()))>50
pathlib.Path('words.txt').write_text('Add a green arrow.')
""")
    (tmp / "codex").write_text("""#!/usr/bin/env python3
import sys,json,time,pathlib
s=sys.stdin.read()
assert sys.argv[1]=='exec' and 'read-only' in sys.argv and '--ephemeral' in sys.argv and '--output-schema' in sys.argv
assert json.loads(pathlib.Path('schema.json').read_text())['required']==['commands']
if 'cancel me' in s or 'change me' in s:time.sleep(2)
if 'Add a green arrow.' in s:
 assert '--image' in sys.argv and pathlib.Path('ink.png').read_bytes()[1:4]==b'PNG'
 lines=['green 6 A 340 315 645 425']
elif 'invalid response' in s:lines=['invalid 0 broken']
else:
 assert '--image' not in sys.argv
 lines=['blue 7 R 500 340 600 320','amber 5 T 800 500 64 SUN','ink 5 E 250 240 90 90','violet 6 M 400 700 Q 600 820 800 700 C 900 620 1100 850 1200 700']
pathlib.Path('drawing.json').write_text(json.dumps(dict(commands=lines)))
""")
    choice = tmp / "choice"
    choice.write_text("codex")
    (tmp / "omarchy-default-agent").write_text(f'#!/bin/sh\ncat "{choice}"\n')
    (tmp / "claude").write_text("""#!/usr/bin/env python3
import sys,json
s=sys.stdin.read()
assert 'Current ink map' in s and 'Add a star' in s
assert '--tools' in sys.argv and sys.argv[sys.argv.index('--tools')+1]==''
print(json.dumps(dict(commands=['amber 6 E 630 730 20 20'])))
""")
    for f in ["omarchy-default-agent", "claude", "codex", "whisper-cli"]:
        (tmp / f).chmod(0o700)
    os.environ["PATH"] = d + os.pathsep + os.environ["PATH"]
    with server(
        tmp,
        stage=True,
        extras=[
            "--agent",
            "--voice-dir",
            str(tmp / "no-tiny"),
            "--whisper-model",
            str(model),
        ],
    ) as url:
        b = launch(
            p,
            tmp,
            [
                "--use-fake-ui-for-media-stream",
                "--use-fake-device-for-media-stream",
                "--use-file-for-fake-audio-capture=" + str(tmp / "test.wav"),
            ],
        )
        h = page(b, 1440, 900, url)
        t = page(b, 1024, 768, LAN, True)
        wait(h, "connected")
        pair(h, t)
        assert t.locator("#ask").is_hidden()
        t.evaluate(
            "()=>{window.errors=[];socket.addEventListener('message',e=>{if(JSON.parse(e.data).op==='error')errors.push(e.data)});for(const op of ['ask','dictate','interrupt','identify','targets','send_png','networks','start_share'])send({op});}"
        )
        wait(t, "errors.length===8")
        print("PASS remote requests and mic commands rejected")

        def ask(text):
            if not h.locator("#askBox").is_visible():
                h.click("#ask")
            h.fill("#description", text)
            h.select_option("#speed", "5")
            h.click("#go")

        h.keyboard.press("d")
        h.fill(
            "#description",
            "Draw a sailboat crossing a moonlit bay, with mountains and reflections.",
        )
        h.wait_for_timeout(200)
        (ROOT / "results").mkdir(exist_ok=True)
        h.screenshot(path=ROOT / "results/Ask-Agent.png")
        ask("cancel me")
        h.click("#stop")
        wait(h, "!job")
        assert h.evaluate("doc.index===0")
        ask("invalid response")
        wait(h, "$('micStatus').textContent.includes('Invalid drawing')")
        assert h.evaluate("doc.index===0")
        ask("Draw a diagram of the sun")
        wait(t, "live.size>0")
        h.wait_for_timeout(5400)
        before = synced(h, t)
        assert before["index"] > 5 and all(s.get("agent") for s in before["items"])
        print(
            "PASS typed command, pen animation, cancellation and invalid output recovery"
        )
        h.click("#ask")
        h.check("#autoDraw")
        h.click("#record")
        h.wait_for_timeout(1200)
        print("mic status", h.locator("#micStatus").inner_text())
        wait(h, "job && !transcribing")
        h.wait_for_timeout(5400)
        after = synced(h, t)
        assert (
            after["index"] == before["index"] + 2 and after["items"][-1]["color"] == 5
        )
        print(
            "PASS synthetic microphone via browser, PCM WAV, transcript, hands-free drawing and follow-up thumbnail using test CLIs"
        )
        h.click("#ask")
        h.select_option("#mode", "replace")
        ask("change me")
        t.touchscreen.tap(320, 360)
        wait(h, "$('micStatus').textContent.includes('Board changed')")
        assert h.evaluate("doc.index") == after["index"] + 1
        ask("New scene")
        wait(t, "live.size>0")
        h.wait_for_timeout(5500)
        assert t.evaluate("items().length") == before["index"]
        print("PASS board revision guard, explicit replacement")
        h.click("#ask")
        wait(h, "backend==='codex'")
        choice.write_text("claude")
        h.select_option("#mode", "add")
        ask("Add a star")
        wait(
            h,
            "backend==='claude' && $('micStatus').textContent.includes('Default agent changed')",
        )
        assert t.evaluate("items().length") == before["index"]
        ask("Add a star")
        wait(t, "live.size>0")
        h.wait_for_timeout(5300)
        synced(h, t)
        assert t.evaluate("items().length") == before["index"] + 1
        choice.write_text("")
        h.click("#ask")
        wait(
            h,
            "$('go').disabled && $('micStatus').textContent.includes('Choose a default')",
        )
        print(
            "PASS live agent change, confirmation, text ink map, no implicit fallback"
        )
        b.close()
