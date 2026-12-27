# XPS and Orchard hardware check · v0.0.2

Use the normal desktop account and preserve the existing Orchard boot, storage, network settings and saved board. Test on a spare profile first.

## Prepare on the XPS

Clone https://github.com/tcballard/omarchy-whiteboard or use a clean, up-to-date checkout of main. Check VERSION before continuing. From the repository root on the connected XPS run

```sh
make build
./setup-voice
./setup-voice --check
```

The speech files are downloaded once and verified against pinned hashes. An existing offline kit can go straight to the check. Through the existing trusted connection, copy the checkout including the ignored `voice/` directory into a stable folder on the iPad. Exclude `.git/`, test results and build caches. A plain git archive omits the speech files. On the iPad run `./setup-voice --check` again. No Cargo, npm or cloud key is needed.

## Test on the iPad

1. Check Python 3.11+, Chromium and the PipeWire internal microphone. From the Orchard desktop run `./whiteboard --app --data "$HOME/.local/share/whiteboard-test" --port 8870`. Verify standalone finger drawing, undo, rotation, PNG/SVG export and persistence after closing and reopening the same profile. Leave the SSH route intact.
2. Use **Voice draw → Dictate**. Let me say “Draw the Omarchy logo”. Check the transcript, confirm the drawing and undo a stroke. Try a blue circle on the left, a green arrow and a rocket. Time the first and five warm requests, separating recognition from end-of-speech to first ink. Note memory pressure, dropped input and any recognition errors. The offline wordmark is predefined.
3. If both devices already have eligible Tailscale accounts and Taildrop enabled, send a non-sensitive test image to the verified XPS. Compare the received PNG with a local export. Run `./receive-taildrop` only if ready to collect the entire inbox. Stop collection after testing.
4. Test [live sharing](README.md#live-editing-from-the-ipad) on the spare profile. Use the public certificate under that profile, verify the fingerprint and compare pairing IDs. Check view-only and drawing access, stop sharing and reopen offline. Close the test profile, run `./install-local` on the tablet and check the launcher.

## Test freeform drawing on the XPS

Follow [ASK.md](ASK.md#start-on-the-xps) to start an XPS-hosted stage with `--agent` and pair the tablet as a drawing client. Keep the current Omarchy default agent. Select **Omarchy agent** on the XPS and dictate a new subject outside the offline vocabulary. Verify original strokes appear on both screens, then circle the result with a finger on the iPad and undo the circle. Leave this session running for filming. Export anything worth keeping before closing the temporary stage.

Report passes, failures and skipped checks separately. Keep host links and keys private. No release or marketplace submission.
