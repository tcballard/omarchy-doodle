<h1 align="center">Doodle</h1>

<p align="center">Draw by hand, dictate shapes offline or ask an agent to sketch on your Omarchy desktop.</p>

<p align="center"><a href="https://github.com/tcballard/omarchy-badges"><img alt="Built for Omarchy: App" height="20" src="https://raw.githubusercontent.com/tcballard/omarchy-badges/75975e5b5bf75e7ede3764bcd2950046f7abfe2c/badges/v1/omarchy-app.svg"></a></p>

**v0.1.0 candidate** · [Desktop setup](#start-on-an-omarchy-desktop) · [Voice and agent drawing](ASK.md) · [Verification](TESTS.md)

## Start on an Omarchy desktop

Doodle runs a local Python host and a Chromium app window. Install Python 3.11+ and Chromium, then run these commands from the source folder.

```sh
./setup-voice
./install-local --agent
```

Open the app menu with **Super + Space** and search for **Doodle**. The scribble uses the desktop accent at install time. Rerun the installer after moving the folder or to update the icon colour. The desktop launcher opens a regular window on 127.0.0.1:8772. Chromium uses the local name `doodle.localhost` so the dock can identify Doodle separately from other local apps. After updating from an older launcher, reopen the window to refresh its icon. Your board and undo history reopen from `~/.local/share/omarchy-whiteboard/board.json`. Temporary filming stages have their own boards.

Omit `./setup-voice` for typed requests and manual drawing. Omit `--agent` to keep only the offline interpreter. With agents enabled, press **D** to choose a provider or **On this device**. A provider may charge for use. See [agent selection and privacy](ASK.md#agent-selection-and-privacy).

Keep the source folder in place. Close the Doodle window to save and stop the local host. For a disposable board, use `./whiteboard --app --windowed --stage --agent --port 8870` with the regular app closed. Export anything you want to keep before closing a stage. See the [recording guide](FILMING.md).

## Colours

The toolbar and controls follow the local Omarchy palette. Doodle checks for changes when focused and every five seconds while visible. The browser supplies a fallback on other desktops. Paper and ink colours are independent of the desktop theme, so exports stay consistent.

## Voice drawing

Tap **Voice draw → Dictate**, allow the microphone, say “Draw the Omarchy logo” and pause or press **Finish**. Review the transcript, then tap **Draw**. Try “Draw a blue circle on the left and a green star on the right”. The local vocabulary and wordmark use editable pen strokes. You can always type. When speech files are missing, **Quick draw** still works.

## Drawing and annotation

- Drag to draw. Use the scroll wheel to zoom, or use two fingers to pan and pinch on a touchscreen. Tap the fit icon to reset. The dot grid guides drawing and stays out of exports.
- The tray holds a pen, fineliner, translucent highlighter, eraser and temporary laser. Select a colour or use the dot at the right for widths. Each pen remembers its own settings for the tab. Keys 1–5 select tools. Use Ctrl+Z and Ctrl+Shift+Z for undo and redo. Clear ink is reversible. Use 0 to fit.
- The … menu switches between Tokyo Night and light paper. Existing ink follows the palette. Choose a PNG, JPEG or WebP screenshot or slide image under 20 MB. It is scaled to fit at most 1600 × 1000. Replacing the background keeps the ink. Clear first for a clean slide. Image changes have no undo. Export before replacing a background.
- Presentation hides tools. The board uses a fixed 1600 × 1000 canvas without aspect distortion. Laser marks expire after 650 ms without movement. Only committed strokes export. There is no live desktop overlay or presentation-file reader.
- Click **Export** for a PNG image or SVG drawing. Press **P** for presentation and **Esc** to return.
- Host saves are debounced by 90 ms and atomically replace the JSON file. A sudden crash can lose the latest changes. The prototype targets short sessions, with a limit of roughly one million point pairs or 15,000 operations for ink history. The two fixed ink buffers use about 12.2 MiB together before browser overhead, document, compositor and image memory. No device RAM measurement is implied.

## Removal

Close the app. Remove the generated launcher `~/.local/bin/omarchy-whiteboard`, the desktop entry `applications/io.github.tcballard.omarchy_whiteboard.desktop` and the icon `icons/hicolor/scalable/apps/io.github.tcballard.omarchy_whiteboard.svg`. The last two paths are relative to `$XDG_DATA_HOME`, normally `~/.local/share`. This leaves the board and its history intact. Keep a backup of that file before removing any app data.

## Development

Run `./tests/run` for portable checks. See [development](docs/DEVELOPMENT.md), [architecture](ARCHITECTURE.md) and the [release checklist](docs/RELEASE.md).

Built with the [Omarchy App Starter](https://github.com/tcballard/omarchy-app-template). [Credits](CREDITS.md) · [Doodle source licence](LICENSE)
