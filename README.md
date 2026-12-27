<h1 align="center">Omarchy Whiteboard</h1>

<p align="center">A shared drawing board for Omarchy and Orchard Linux.</p>

<p align="center"><a href="https://github.com/tcballard/omarchy-badges"><img alt="Built for Omarchy: App" height="20" src="https://raw.githubusercontent.com/tcballard/omarchy-badges/75975e5b5bf75e7ede3764bcd2950046f7abfe2c/badges/v1/omarchy-app.svg"></a></p>

**v0.0.1** · [XPS handoff](XPS-HANDOFF.md) · [Simulated checks](TESTS.md)

Start with [ASK.md](ASK.md) for fresh drawings from spoken and typed requests.
See [FILMING.md](FILMING.md) to run the agent drawing demo in a temporary session.
A self-contained drawing board for an Omarchy XPS and Orchard Linux tablet. The XPS runs the host. The iPad runs a single Chromium tab. All drawing code, icons and the Python WebSocket implementation are in this tree. The core board needs no account or cloud service. Optional drawing requests use the default agent selected in Omarchy.

## Local demo on the XPS

From a terminal run

```sh
git clone https://github.com/tcballard/omarchy-whiteboard.git
cd omarchy-whiteboard
make build
make demo
```

The scripts run directly with Python 3.11 or later on Linux. Make only checks the source. You can run `./whiteboard --open` directly. If no browser opens, use the private host link from the terminal. Keep that link private. Ctrl+C stops the server. Closing a tab leaves it running.

The default bind is 127.0.0.1 on port 8770. The last board reopens from `~/.local/share/omarchy-whiteboard/board.json`. For an independent board, pass `--data "$HOME/.local/share/another-board"`. Stop the previous host first or choose a separate local `--port`. Back up the JSON with the host stopped. The document includes history, cleared ink and any selected background.

## Wireless demo

Use a trusted private Wi-Fi network with client-to-client access. Keep the iPad's usual boot, power, storage, graphics and USB arrangements in place. You can run the test with the cable still attached. Leave existing routes and firewall rules alone. Both devices need Python 3.11+ and OpenSSL. The iPad launcher needs Linux Chromium and NSS certutil. Use a normal account. Check tools on the iPad with `python3 -V` and `command -v chromium certutil openssl`.

**1. XPS.** Stop any local demo with Ctrl+C. In the source folder run

```sh
ip -br -4 addr
read -rp 'Private XPS Wi-Fi IPv4 address: ' IP
./whiteboard --share "$IP" --open
```

Use the specific RFC 1918 address assigned to the XPS Wi-Fi interface. The app creates a 90-day certificate for that IP and listens there on TCP 8771. Binding does not restrict other routes to the address. Never expose it through port forwarding. Network access requires a new explicit launch after Stop sharing.

**2. Transfer.** Use a trusted route for the executable `tablet` and the public `host.pem` printed by the host. Never transfer the private key or the host link. For example, in a second XPS terminal in the same folder, with an already verified SSH destination and a fresh tablet folder, run

```sh
read -rp 'Same XPS Wi-Fi IPv4: ' IP
read -rp 'Verified iPad SSH target (user@address): ' IPAD
ssh "$IPAD" 'mkdir -m 700 ~/Whiteboard' &&
scp ./tablet "$HOME/.local/share/omarchy-whiteboard/$IP/host.pem" "$IPAD:Whiteboard/"
```

**3. iPad.** From a terminal inside the Orchard desktop, run

```sh
cd ~/Whiteboard
chmod u+x tablet
./tablet host.pem
```

Compare the full SHA-256 fingerprint with the one in the XPS terminal. Enter MATCH only if identical. The helper verifies TLS 1.3, checks the exact certificate and imports the leaf into a dedicated Chromium profile. Stop at any certificate warning. Next time run `~/Whiteboard/tablet`. For a connection-only check use `./tablet --check host.pem` and compare the reported source IP against the tablet's Wi-Fi address. This does not verify storage or power independence.

**4. Pair.** On the laptop, tap **Pair device** or the connected count, then **New pairing code**. Enter the eight digits within 90 seconds. Compare the six-character request ID on both screens before selecting **Allow drawing** or **View only**. Each code is single use with at most six attempts. Grants last up to eight hours and live only in host memory and browser session storage. Restarting the host requires fresh approval.

**5. Show it.** On the XPS, press P or use the expand icon. Draw a diagram with one finger, circle a mistake in rose, then undo on the tablet. Tap the laptop canvas or press Esc to leave presentation mode. Choose Export → PNG image or SVG drawing, then open the downloaded file. For a projector, use the browser's full-screen command or choose Full screen in the … menu. To keep the host controls available, open the private link in a separate local window and present there.

**6. End access.** On the XPS click the connected count and revoke a device, or choose Stop sharing for everyone. Stop the process with Ctrl+C when finished. End sharing before leaving the XPS unattended. This standalone prototype has no session-lock integration. Revocation blocks further actions and updates. A recipient may retain data already received, including history.

## Drawing and annotation

- One finger draws immediately. Two pan or pinch from 1× to 5×. Tap the fit icon to reset. The dot grid guides drawing and stays out of exports.
- The tray holds a pen, fineliner, translucent highlighter, eraser and temporary laser. Select a colour or use the dot at the right for widths. Each pen remembers its own settings for the tab. Keys 1–5 select tools. Use Ctrl+Z and Ctrl+Shift+Z for shared undo and redo. Clear ink is reversible. Use 0 to fit.
- The … menu switches between Tokyo Night and light paper. Existing ink follows the palette. The host can choose a PNG, JPEG or WebP screenshot or slide image under 20 MB. It is scaled to fit at most 1600 × 1000 and shared with all approved sessions. Replacing the background keeps the ink. Clear first for a clean slide. Image changes have no undo. Export before replacing a background.
- Presentation hides tools. The board uses a fixed 1600 × 1000 canvas without aspect distortion. Laser marks expire after 650 ms without movement. Only committed strokes export. There is no live desktop overlay or presentation-file reader.
- The XPS serialises actions, checks per-stroke offsets and sends a snapshot plus in-progress strokes on join, followed by ordered changes. On connection loss the tablet pauses drawing. A stroke interrupted before the host receives its end is discarded. Reconnect replaces local state with the host's current document. Completed host edits during the gap are included once. There is no offline tablet queue.
- Host saves are debounced by 90 ms and atomically replace the JSON file. A sudden crash can lose the latest changes. The prototype targets short sessions, with a limit of roughly one million point pairs or 15,000 operations for ink history. The two fixed ink buffers use about 12.2 MiB together before browser overhead, document, compositor and image memory. No device RAM measurement is implied.

## Troubleshooting and removal

If pairing fails, verify both private addresses and the Wi-Fi route, check access point isolation and use the connection-only check. Never bypass warnings. If the host address changes, the new address gets its own certificate. For an expired certificate stop the host, move its IP-specific folder aside, restart and transfer the new public certificate. Close tablet Chromium and move its dedicated profile aside before approving a different certificate. Keep backups private.

No persistent service is installed. After stopping the host and preserving any local changes, remove the checkout from its parent directory with

```sh
rm -ri -- omarchy-whiteboard
```

This preserves the board. For optional complete data removal after backing up, close the dedicated browser and run the appropriate command on each device. Check paths before confirming, especially if you used custom folders.

```sh
# XPS, deletes saved work, history and TLS keys
rm -ri -- "$HOME/.local/share/omarchy-whiteboard"
# Tablet, removes its profile, trust and transferred files
rm -ri -- "$HOME/.local/share/whiteboard-tablet" "$HOME/Whiteboard"
```

## Development

The vendored websockets 16.0 licence is in `vendor/websockets/LICENSE`. See TESTS.md for the original simulated checks.

Run `./tests/run` for portable checks. See [development](docs/DEVELOPMENT.md) and [architecture](ARCHITECTURE.md). Physical device acceptance is pending.

Built with the [Omarchy App Starter](https://github.com/tcballard/omarchy-app-template). [Credits](CREDITS.md) · [MIT licence](LICENSE)
