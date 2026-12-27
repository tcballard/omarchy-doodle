# Doodle desktop verification

Run `./tests/run` from the source directory for the portable build, JavaScript, adapter and local drawing checks. This also checks that the retired network flags are rejected. See [development](docs/DEVELOPMENT.md) for the optional Rust launcher.

## Browser checks

Use Python 3.11 or newer, Playwright, Chromium and Pillow. Set `BROWSER` to the Chromium executable if needed. The offline voice test needs the files installed by `./setup-voice` and an FFmpeg build with the flite filter. Run the checks in sequence with local ports 8770, 8772 and 8887 free.

```sh
export PYTHONPATH="$PWD:$PWD/vendor:$PWD/tests"
python3 tests/smoke.py
python3 tests/launcher.py
python3 tests/theme.py
make test
make test-standalone
make test-ask
python3 tests/picker.py
python3 tests/agent.py
```

- The launcher test uses a temporary home, a window process stand-in and a real Chromium page. It checks the launcher identity, icon, saved ink and normal exit with and without agents.
- The drawing suite opens local browser contexts on the same computer. It exercises stroke input, compact window layouts, gestures, undo, exports, reconnects and restart. The theme check compares exported PNG bytes before and after the accent changes.
- The speech test sends synthetic speech through Chromium and TinyASR, checks the transcript before drawing and verifies the resulting editable strokes. Repeat with a real microphone for acceptance.
- Agent tests use replacement CLIs for routing, cancellation and bad responses. The local pen replays the 114-stroke sample in real time and checks that manual edits are preserved. Test the actual default agent separately.

## Manual desktop acceptance

From a clean source copy, install with `./install-local --agent`, open Doodle through the menu and check the scribble in the dock. Draw, export and reopen the app. Dictate a local request and review the words, then try a freeform request with the selected agent. Record observations against the exact candidate commit as described in [the release checklist](docs/RELEASE.md).
