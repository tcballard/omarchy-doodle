# Drawing requests · Doodle v0.1.0

## On this device

Open Doodle and choose **On this device** if the picker is enabled. Tap **Voice draw** or press D. On first use allow microphone access. Select **Dictate** and pause for about 1.4 seconds or tap **Finish**. Review and correct the words, then tap **Draw**. The time shown is the worker's recognition pass, excluding capture, the pause, model loading and animation. Automatic drawing is off each time you open the dialog. It never submits Replace automatically. Clearing requires separate confirmation.

The offline interpreter supports a circle, oval, square, rectangle, triangle, diamond, star, heart, sun, line, arrow, rocket and an outline of the Omarchy wordmark. Use up to three clauses with “and” or “then”. Add a size (tiny, small, large), a colour and a position (top left, centre, bottom right). Try “Draw an amber sun on the left and a blue rocket on the right”. Undo and redo affect individual strokes. Red maps to rose and yellow to amber. The local interpreter rejects unsupported requests. It never forwards them to an agent.

Speech runs in a local Chromium worker using the pinned TinyASR English model. It loads on first microphone use, keeps the model warm and recognises a finished utterance of up to 30 seconds. When the worker is running, audio stays in browser memory. Words go to the local host to draw. Without the voice files the app offers typed requests, or uses whisper.cpp if explicitly configured. No automatic online speech fallback exists.

## Optional agent drawings

For original illustrations, install with `./install-local --agent` and open Doodle, or run `./whiteboard --stage --agent --open` for a temporary browser session. Sign in to your chosen CLI first. Check the default with `omarchy default agent`. The stage discards its board on exit. To start with a copy of a saved board, add `--stage-from /path/to/board.json`.

## Dictate a drawing

Press **D**. Under **Draw with**, check the agent marked **Default** or pick another agent and model. Use your normal desktop dictation shortcut in the focused text box. Try “Draw the Omarchy logo in blue, centred on the board.” Check the words, choose a duration, then press **Draw**. Draw a circle around the result and undo it. Try another request to confirm the agent creates new geometry each time.

For the optional fallback when TinyASR files are absent, install whisper.cpp's `whisper-cli` and obtain a compatible English model on your desktop. Before starting the host, set the model path in the same terminal.

```sh
command -v whisper-cli
read -rep 'Full path to Whisper model: ' WHITEBOARD_WHISPER_MODEL
export WHITEBOARD_WHISPER_MODEL
```

Allow microphone access for the local host. Tap **Dictate**, speak, then pause for 1.4 seconds or tap **Finish**. Check the transcript before drawing. For a hands-free take, enable **Draw automatically after dictation** before speaking. This setting applies to the built-in button. Recording stops after 30 seconds or on hiding the tab. Supply your own Whisper weights.

Press **Stop** to cancel. Completed strokes remain editable. The duration controls pen motion after the model responds. The agent produces line art with paths, curves, shapes, arrows and short uppercase labels. Exact logos, spelling and proportions depend on the model. The agent path does not use the offline wordmark.

## Agent selection and privacy

Only the host can select an agent or send a request. **Draw with** starts on the Omarchy default and lists supported agents from the host’s Agents panel with installed clients. Switching keeps your draft and remembers each model in this tab. It leaves the system default alone. Choose **On this device** for offline shapes.

The **Default** entry follows Omarchy. Doodle rechecks it before sending and asks you to review any change. Other selections stay with the named provider. If the provider becomes unavailable, there is no automatic fallback.

The model list uses Gemini and Grok CLI listings, the Codex model cache, Claude aliases and recent IDs, and OpenCode’s provider lists. Some clients may contact their service to list models. A listed model may still require account access. Gemini uses low effort with **Agent default**. DeepSeek and Fluence use prepaid OpenCode providers and require an explicit model. Type in **Filter models** to narrow a long list. Review the prompt and ink sharing notice before pressing **Draw**.

Built-in adapters cover Gemini (agy), Grok, Claude Code, Codex, Pi, OpenCode and Omarchy's local model via Pi. Start the model in Omarchy Models first for the local option. These adapters need compatible CLI versions. For another agent, a trusted executable at `~/.config/omarchy-whiteboard/agents/<agent-id>` can accept a UTF-8 prompt on stdin and return only a JSON object such as `{"commands":["blue 5 E 800 420 90 55"]}` on stdout. Use a non-interactive client with tools disabled. The default must match its filename.

The selected CLI runs in a temporary directory with your account, configuration and provider limits. It may send prompts to its service or retain history. Only use trusted CLIs and extensions. The board validates the returned JSON as stroke data. It never executes generated code. One retry is allowed for invalid output, with up to 150 seconds per generation attempt. If someone edits during planning, the result is discarded.

The Whisper fallback sends audio to the local host, transcribes a temporary WAV and removes it. Desktop dictation follows your own provider settings. New and Replace send the description with drawing instructions. Add also shares current ink as an 800 × 500 PNG for Codex or a coarse occupancy map for text clients. The slide image and history are excluded. Replace clears the ink only after a valid response.

## Use an existing agent session

Any agent with local terminal access can draw on a fresh stage using [AGENTS.md](AGENTS.md) and `./draw --ink -`. Dictate directly into that session. This route needs `--stage` and works without `--agent`. Bare `./draw` replays the sample rocket.

## Verification

`./tests/run` checks the build and CLI protocols. With [browser prerequisites](TESTS.md), run `make test-ask` to exercise desktop drawing, agent switching, cancellation, voice capture, automatic submission and stale drawing protection. These tests use substitute CLIs and synthetic audio. Verify speech accuracy and model output separately with your microphone and agent.
