# Ask agent · Whiteboard v0.0.1

## Start on the XPS

Choose your default agent in Omarchy. Check the name with `omarchy-default-agent` or `omarchy default agent`. Sign in to the selected CLI if needed. Launch from the repository root on a trusted network.

```sh
make build
ip -br -4 addr
read -rp 'XPS Wi-Fi IPv4: ' IP
./whiteboard --stage --agent --share "$IP" --open
```

Follow [the wireless setup](README.md#wireless-demo) from step 2 to verify the certificate and pair the Orchard tablet. Use **Allow drawing**. The stage discards its board on exit. Export first. Omit `--stage` to use your persistent document. Omit `--share "$IP"` for a solo rehearsal. Plain `./whiteboard --open` keeps agent access off.

## Dictate a drawing

Press **D** on the XPS or choose **Ask agent**. Check the agent name. Use your normal desktop dictation shortcut in the focused text box. Try “Draw the Omarchy logo in blue, centred on the board.” Check the words, choose a duration, then press **Draw**. Watch the first marks arrive on both devices. Draw a circle by hand on the tablet and undo it. Try another request to confirm the agent creates new geometry each time.

For a built-in microphone button, install whisper.cpp's `whisper-cli` and obtain a compatible English model on the XPS. Before starting the host, set the model path in the same terminal.

```sh
command -v whisper-cli
read -rep 'Full path to Whisper model: ' WHITEBOARD_WHISPER_MODEL
export WHITEBOARD_WHISPER_MODEL
```

Allow microphone access for the local host. Tap **Dictate**, speak, then pause for 1.4 seconds or tap **Finish**. Check the transcript before drawing. For a hands-free take, enable **Draw automatically after dictation** before speaking. This setting applies to the built-in button. Recording stops after 30 seconds or on hiding the tab. No model weights are bundled.

Press **Stop** to cancel. Completed strokes remain editable. The duration controls pen motion after the model responds. The agent produces line art with paths, curves, shapes, arrows and short uppercase labels. Exact logos, spelling and proportions depend on the model. No logo template is included.

## Agent selection and privacy

Only the XPS host can send requests. The app checks the Omarchy selection when opening the dialog and again before generation. If the agent changes, review the new name and resubmit. There is no automatic fallback. With neither selector command installed the app reads `~/.config/omarchy/defaults/agent`.

Built-in adapters cover Grok, Claude Code, Codex, Pi, OpenCode and Omarchy's local model via Pi. Start the model in Omarchy Models first for the local option. These adapters need compatible CLI versions. For another agent, a trusted executable at `~/.config/omarchy-whiteboard/agents/<agent-id>` can accept a UTF-8 prompt on stdin and return only a JSON object such as `{"commands":["blue 5 E 800 420 90 55"]}` on stdout. Use a non-interactive client with tools disabled. The default must match its filename.

The selected CLI runs in a temporary directory with your account, configuration and provider limits. It may send prompts to its service or retain history. Only use trusted CLIs and extensions. The board validates the returned JSON as stroke data. It never executes generated code. One retry is allowed for invalid output, with up to 150 seconds per generation attempt. If someone edits during planning, the result is discarded.

Built-in dictation sends audio to the local XPS host, transcribes a temporary WAV and removes it. Desktop dictation follows your own provider settings. New and Replace send the description with drawing instructions. Add also shares current ink as an 800 × 500 PNG for Codex or a coarse occupancy map for text clients. The slide image, history and pairing details are excluded. Replace clears the ink only after a valid response.

## Use an existing agent session

Any agent with local terminal access can draw on a fresh stage using [AGENTS.md](AGENTS.md) and `./draw --ink -`. Dictate directly into that session. This route needs `--stage` and works without `--agent`. Bare `./draw` replays the sample rocket.

## Verification

`./tests/run` checks the build and CLI protocols. With [browser prerequisites](TESTS.md), run `make test-ask` to exercise a host and paired touch client, agent switching, cancellation, voice capture, automatic submission and stale drawing protection. These tests use substitute CLIs and synthetic audio. Speech accuracy, model output and real Wi-Fi still require device testing.
