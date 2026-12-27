<h1 align="center">Doodle</h1>

<p align="center">A whiteboard for Omarchy that takes dictation.</p>

<p align="center"><a href="https://github.com/tcballard/omarchy-badges"><img alt="Built for Omarchy App" height="20" src="https://raw.githubusercontent.com/tcballard/omarchy-badges/75975e5b5bf75e7ede3764bcd2950046f7abfe2c/badges/v1/omarchy-app.svg"></a></p>

Type “Draw the Omarchy logo” or [say it out loud](#voice-drawing). Doodle draws the outline offline in ten pen strokes. Undo the last one, finish it by hand or [ask your agent](#draw-with-an-agent) to add to the sketch. Export the result as a PNG or SVG.

<p align="center">
  <a href="examples/original.svg"><img src="examples/original.svg" width="560" alt="Moon shot sketch with a blue rocket, an orange exhaust plume and a dotted flight path to a violet moon"></a><br>
  <sub><em>Moon shot</em> · <a href="FILMING.md#rehearse-the-sample-rocket">Replay this 114-stroke example</a></sub>
</p>

**[Install Doodle on Omarchy](#start-on-an-omarchy-desktop)** · [v0.1.0 release notes](docs/releases/v0.1.0.md)

**v0.1.0 is desktop only.** The iPad demo is planned for v0.2.0.

## Start on an Omarchy desktop

You’ll need Git, Python 3.11+ and Chromium. The launcher runs Doodle from the cloned folder, so choose a location you’ll keep.

```sh
git clone --branch v0.1.0 https://github.com/tcballard/omarchy-doodle.git
cd omarchy-doodle
./install-local
```

Press **Super + Space** and open **Doodle**. Press **D**, type **Draw the Omarchy logo** and choose **Draw**. Once the pen stops, press **Ctrl + Z** to undo one stroke and **Ctrl + Shift + Z** to put it back. This works without a microphone or an agent account.

If you already have the source or move it later, run `./install-local` from that folder. Upgrading from Whiteboard? Doodle keeps the old launcher name and [board location](#your-board).

## Voice drawing

Close Doodle and run `./setup-voice` once from the source folder. It downloads and verifies the English speech files. Reopen Doodle, press **D** and choose **On this device** if the agent picker is visible.

1. Click **Dictate** and allow microphone access.
2. Say “Draw a blue rocket on the left and an amber sun on the right”.
3. Pause or click **Finish**. Check the transcript, correct any words and click **Draw**.

Built-in dictation runs locally. You can combine up to three [supported shapes and symbols](ASK.md#on-this-device) with colours, sizes and positions. If Doodle can’t draw a request locally, it leaves the board alone and never forwards the request to an agent.

## Draw with an agent

For an original illustration, sign in to a [supported agent CLI](ASK.md#agent-selection-and-privacy), close Doodle and run `./install-local --agent`. Reopen Doodle and press **D**. **Draw with** starts on your Omarchy default. You can switch agents for this session or choose **On this device** without changing your system default.

Try “Draw a sailboat crossing a moonlit bay”. Choose **Add to sketch** to keep existing ink. If you draw while the agent is planning, Doodle keeps your edits and discards the agent’s response. Press **Stop** mid-drawing to keep only the strokes already on the board.

**What leaves your desktop?** An agent may send your words to its provider and incur charges. **Add to sketch** also shares a preview of the ink. Doodle excludes the background image and undo history. [Review what each client receives](ASK.md#agent-selection-and-privacy).

## Drawing and annotation

| Action | Controls |
| --- | --- |
| Draw or point | Drag with the pen, fineliner, highlighter, eraser or laser. Keys **1** through **5** select them in that order. |
| Change ink | Pick a colour and use the dot on the right for width. Each pen remembers its settings for the tab. |
| Move around | Hold **Ctrl** and scroll to zoom, or pan and pinch with two fingers. Press **0** to fit the board. |
| Undo or redo | **Ctrl + Z** and **Ctrl + Shift + Z** work on hand-drawn, dictated and agent strokes. You can also undo **Clear ink**. |
| Present | Press **P** to hide the tools and **Esc** to return. The laser fades after 650 ms. |
| Save a copy | Choose **Export → PNG image** or **SVG drawing**. The dot grid and laser stay out of both. |

To mark up a screenshot or an exported slide, open **… → Choose image…** and pick a PNG, JPEG or WebP up to 20 MB. Doodle fits it to a 1600 × 1000 board and keeps your ink on top.

**Export before replacing the background.** Undo restores ink only. Use **Clear ink** to start fresh on the next slide.

### Colours

The toolbar checks your Omarchy theme when the window gains focus and every five seconds while visible. Switch between **Tokyo Night** and **Light paper** in the **…** menu to change the board and its ink. Changing your desktop theme leaves exported colours alone.

## Your board

Close the window to save your work and stop the local host. Doodle restores the board and undo history from `~/.local/share/omarchy-whiteboard/board.json` next time. Back up that file to keep an editable copy.

For a disposable board, close Doodle and run `./whiteboard --app --windowed --stage --port 8870`. Add `--agent` to enable the picker. Export before closing the window. See the [recording guide](FILMING.md) for rehearsals.

<details>
<summary>Launcher, storage and session limits</summary>

The Python host listens on `127.0.0.1:8772`. The dedicated Chromium window uses `doodle.localhost` so the dock recognises Doodle. The installer colours the scribble icon with your current accent. Rerun it with the same options and reopen Doodle to refresh the icon.

The host waits 90 ms before saving changes and replaces the board file atomically. A crash can lose the latest edits. Plan for short sessions of up to roughly one million point pairs or 15,000 ink operations. The two ink buffers alone use about 12.2 MiB. Actual memory use also depends on the browser, document, compositor and background image.

</details>

## Removal

Close Doodle and remove these three files. The last two paths are relative to `$XDG_DATA_HOME`, normally `~/.local/share`.

- `~/.local/bin/omarchy-whiteboard`
- `applications/io.github.tcballard.omarchy_whiteboard.desktop`
- `icons/hicolor/scalable/apps/io.github.tcballard.omarchy_whiteboard.svg`

This leaves your board and history intact. Back up `board.json` before deleting any app data.

## Development

Run `./tests/run` for portable checks. See [development setup](docs/DEVELOPMENT.md), [architecture](ARCHITECTURE.md), [browser tests](TESTS.md) and the [release checklist](docs/RELEASE.md).

Built with the [Omarchy App Starter](https://github.com/tcballard/omarchy-app-template). [Credits](CREDITS.md) · [Doodle source licence](LICENSE)
