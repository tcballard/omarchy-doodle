"""Check host-only agent and model selection without credentials or provider calls."""

from verify import *

FAKE = r"""#!/usr/bin/env python3
import json, os, sys
from pathlib import Path
cmd = Path(sys.argv[0]).name
args = sys.argv[1:]
if args == ['models']:
    if cmd == 'opencode':
        print('deepseek/v4')
        print('fluence/vendor/large')
        for i in range(30): print('fluence/test-'+str(i))
    elif cmd == 'agy':
        print('gemini-alpha\tGemini Alpha')
    elif cmd == 'grok':
        print('  * grok-first (default)')
    sys.exit()
model = args[args.index('--model')+1]
if cmd == 'opencode':
    assert '--standalone' in args and args[args.index('--title')+1]=='Doodle'
    assert json.loads(os.environ['OPENCODE_CONFIG_CONTENT'])['permission']['*']=='deny'
prompt = Path('prompt.txt').read_text() if cmd == 'grok' else sys.stdin.read()
assert 'a heron' in prompt
with open(os.environ['TEST_LOG'], 'a') as f:
    print(cmd,model,file=f)
data = {'commands':['green 5 E 800 420 90 55']}
if cmd == 'agy':
    assert '--effort' not in args and '--disable-slash-commands' in args
    assert 'command(*)' in json.loads(args[args.index('--settings')+1])['permissions']['deny']
    print(json.dumps({'event':'result','result':{'status':'SUCCESS','structured_output':data}}))
elif cmd == 'codex':
    Path('drawing.json').write_text(json.dumps(data))
elif cmd == 'opencode':
    print(json.dumps({'type':'text','part':{'text':json.dumps(data)}}))
else:
    print(json.dumps(data))
"""

with tempfile.TemporaryDirectory() as d, sync_playwright() as p:
    tmp = Path(d)
    usage = tmp / "omarchy/agents/usage"
    usage.mkdir(parents=True)
    names = ["agy", "claude", "codex", "deepseek", "grok", "fluence"]
    for name in names + ["unknown"]:
        (usage / (name + ".json")).write_text(
            json.dumps(dict(id=name, tierLabel="Pro"))
        )
    for cmd in ["agy", "claude", "codex", "grok", "opencode", "omarchy-default-agent"]:
        path = tmp / cmd
        path.write_text(
            FAKE if cmd != "omarchy-default-agent" else "#!/bin/sh\necho agy\n"
        )
        path.chmod(0o700)
    (tmp / "models_cache.json").write_text(
        json.dumps({"models": [{"visibility": "list", "slug": "codex-test"}]})
    )
    log = tmp / "requests"
    os.environ.update(
        HOME=d,
        XDG_STATE_HOME=d,
        CODEX_HOME=d,
        TEST_LOG=str(log),
        PATH=d + os.pathsep + os.environ["PATH"],
    )
    source = tmp / "copy.json"
    original = dict(
        format=1, name="Model test", paper="night", image="", items=[], index=0
    )
    source.write_text(json.dumps(original))
    with server(
        tmp, stage=True, extras=["--agent", "--stage-from", str(source)]
    ) as url:
        b = launch(p, tmp)
        h = page(b, 729, 861, url)
        wait(h, "connected")
        assert h.evaluate("doc") == original
        h.click("#ask")
        wait(h, "backend==='agy'&&loaded")
        assert h.locator("#engine option").all_text_contents() == [
            "On this device",
            "Gemini · Default",
            "Claude",
            "Codex",
            "DeepSeek",
            "Grok",
            "Fluence",
        ]
        h.fill("#description", "Draw a heron")
        h.select_option("#engine", "fluence")
        wait(h, "loaded")
        assert h.is_disabled("#go")
        h.fill("#modelFilter", "large")
        assert h.locator("#model option").count() == 2
        h.press("#modelFilter", "Enter")
        assert h.is_visible("#askBox") and not log.exists()
        h.select_option("#model", "vendor/large")
        # Typed agent prompts also work in a fresh checkout before setup-voice.
        voice = h.evaluate("$('ask').dataset.voice === 'on'")
        assert h.is_visible("#autoDraw") == h.is_visible("#record") == voice
        if voice:
            h.check("#autoDraw")
        else:
            assert h.is_hidden("#hands") and h.is_enabled("#go")
        print("PASS agent picker", "with speech" if voice else "in text-only mode")
        h.select_option("#engine", "offline")
        assert h.is_hidden("#model") and not h.is_checked("#autoDraw")
        assert h.input_value("#description") == "Draw a heron"
        assert not log.exists()
        h.select_option("#engine", "fluence")
        wait(h, "loaded")
        assert h.input_value("#model") == "vendor/large"
        h.evaluate("""()=>send({op:'ask',pinned:true,backend:'fluence',model:'deepseek/v4',
            mode:'new',text:'Draw a heron',seconds:3,rev:boardRev})""")
        wait(h, "$('micStatus').textContent.includes('Model unavailable') && loaded")
        assert not log.exists()
        h.select_option("#engine", "codex")
        wait(h, "loaded")
        h.select_option("#model", "codex-test")
        cache = tmp / "models_cache.json"
        catalog = cache.read_bytes()
        cache.write_text("{}")
        h.select_option("#engine", "offline")
        h.select_option("#engine", "codex")
        wait(h, "loaded")
        assert h.is_disabled("#go")
        assert "unavailable" in h.inner_text("#modelNote")
        h.select_option("#model", label="Agent default")
        assert h.is_enabled("#go")
        cache.write_bytes(catalog)
        print("PASS picker, model filter, choice retention, invalid model rejection")
        expected = []
        for engine, model, cli in [
            ("fluence", "vendor/large", "opencode"),
            ("deepseek", "v4", "opencode"),
            ("codex", "codex-test", "codex"),
            ("grok", "grok-first", "grok"),
            ("claude", "opus", "claude"),
            ("agent", "gemini-alpha", "agy"),
        ]:
            if not h.is_visible("#askBox"):
                h.click("#ask")
                wait(h, "loaded && !engine.disabled")
            h.select_option("#engine", engine)
            wait(h, "loaded")
            h.select_option("#model", model)
            h.fill("#description", "Draw a heron")
            h.select_option("#speed", "3")
            h.click("#go")
            routed = engine + "/" + model if cli == "opencode" else model
            expected.append(cli + " " + routed)
            wait(h, "n=>!job && doc.index===n", len(expected), timeout=7)
            assert log.read_text().splitlines() == expected
            assert synced(h)["index"] == len(expected)
            print("PASS", engine, "routed once to", routed)
        b.close()
    assert json.loads(source.read_text()) == original
    print("PASS stage kept the original document intact")
