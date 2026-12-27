<h1 align="center">Omarchy Whiteboard</h1>

<p align="center">Sketch and dictate on Orchard Linux. Share a picture or a live board when you choose.</p>

<p align="center"><a href="https://github.com/tcballard/omarchy-badges"><img alt="Built for Omarchy: App" height="20" src="https://raw.githubusercontent.com/tcballard/omarchy-badges/75975e5b5bf75e7ede3764bcd2950046f7abfe2c/badges/v1/omarchy-app.svg"></a></p>

**v0.0.2** · [Hardware handoff](XPS-HANDOFF.md) · [Voice and agent drawing](ASK.md) · [Verification](TESTS.md)

## Start on the iPad

Use the complete folder on Orchard Linux with Python 3.11+ and Chromium. Run as the normal desktop user. No XPS, account, pairing or internet connection is needed to draw. The offline distribution includes the speech engine and English model. For a source checkout, run `./setup-voice` once on a connected machine, then copy the folder including `voice/` to the tablet.

```sh
./setup-voice --check
./install-local
./tablet
```

The installer adds a per-user launcher pointing to this folder. Keep the folder in place. Installation is optional. After setup just tap **Omarchy Whiteboard**. The tablet runs its own Python host at 127.0.0.1:8770 and opens an isolated Chromium window. Use **… → Close Whiteboard → Exit** to stop the app from the touchscreen. Closing the window also stops its host. Your board reopens from `~/.local/share/omarchy-whiteboard/board.json`. Export before changing profiles or removing data. A second host with the same folder or port cannot start.

For a browser tab on a laptop use `./whiteboard --open`. An isolated test board uses `./whiteboard --app --data "$HOME/.local/share/whiteboard-test" --port 8870`. Run `./tablet --agent` to opt in to the Omarchy agent installed **on this device**. See [the recording guide](FILMING.md) for a temporary stage.

## Voice drawing

Tap **Voice draw → Dictate**, allow the microphone, say “Draw the Omarchy logo” and pause or press **Finish**. Review the transcript, then tap **Draw**. Try “Draw a blue circle on the left and a green star on the right”. The local vocabulary and wordmark use editable pen strokes. You can always type. When speech files are missing, **Quick draw** still works.

## Send a picture to your XPS

This is independent of live pairing. Both machines need signed-in Tailscale clients under the same user, with [Taildrop](https://tailscale.com/docs/features/taildrop) enabled and eligible devices. On Linux the receiving machine may leave files in its Taildrop inbox. For automatic collection, run this in a terminal on your XPS and leave it running during the transfer.

```sh
./receive-taildrop
```

This runs `tailscale file get --loop --conflict=rename` into `~/Downloads/Taildrop`. It collects **all** incoming Taildrop files without opening them. Stop with Ctrl+C. For a one-time collection use `mkdir -p ~/Downloads/Taildrop && tailscale file get --conflict=rename ~/Downloads/Taildrop` instead. There is no background service installed.

Tap **Send**, choose the online XPS, check the name, address and image, then tap **Send PNG**. The 1600 × 1000 PNG includes the visible background and committed marks. Hidden history, grid, cursor, speech and login information are excluded. It is a flattened image. Success means the local CLI completed. Check the XPS inbox before discarding your board. The app never changes Tailscale settings.

## Live editing from the iPad

Tap **Local → Start live sharing** and choose your trusted private Wi-Fi address. This starts a TLS listener on port 8771. Under **Connect another screen** compare the fingerprint with the one shown by the joining device. From the iPad's `~/.local/share/omarchy-whiteboard/<address>/` transfer only **host.pem** to the XPS using an existing trusted route. Run `./tablet /path/to/host.pem` from the XPS checkout to open its isolated client. The client requires Chromium, OpenSSL and NSS certutil. Verify the fingerprint and type MATCH before continuing. Request an eight-digit code on the iPad, enter it on the XPS, compare request IDs and approve drawing or viewing on the iPad. **Stop sharing** revokes access and keeps the board local. The next launch is private.

The live session shares the whole document, including the background and undo history. The microphone, agent, pairing controls and Taildrop remain on the host. Close access before leaving the host unattended. Live sharing does not provide a remote agent or send a copy automatically.

## Wireless demo

The reverse arrangement still works if you prefer the XPS to own a live session. Use a trusted private Wi-Fi network with client-to-client access. Keep the iPad's usual boot, power, storage, graphics and USB arrangements in place. You can run the test with the cable still attached. Leave existing routes and firewall rules alone. Both devices need Python 3.11+ and OpenSSL. The iPad launcher needs Linux Chromium and NSS certutil. Use a normal account. Check tools on the iPad with `python3 -V` and `command -v chromium certutil openssl`.

**1. XPS.** Stop any local demo with Ctrl+C. In the source folder run

```sh
ip -br -4 addr
read -rp 'Private XPS Wi-Fi IPv4 address: ' IP
./whiteboard --share "$IP" --open
```

Use the specific RFC 1918 address assigned to the XPS Wi-Fi interface. The app creates a 90-day certificate for that IP and listens there on TCP 8771. Binding does not restrict other routes to the address. Never expose it through port forwarding. After Stop sharing, start sharing again explicitly from Local.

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

Compare the full SHA-256 fingerprint with the one in the XPS terminal. Enter MATCH only if identical. The helper verifies TLS 1.3, checks the exact certificate and imports the leaf into a dedicated Chromium profile. Stop at any certificate warning. Next time run `~/Whiteboard/tablet --join`. For a connection-only check use `./tablet --check host.pem` and compare the reported source IP against the tablet's Wi-Fi address. This does not verify storage or power independence.

**4. Pair.** On the laptop, tap **Pair device** or the connected count, then **New pairing code**. Enter the eight digits within 90 seconds. Compare the six-character request ID on both screens before selecting **Allow drawing** or **View only**. Each code is single use with at most six attempts. Grants last up to eight hours and live only in host memory and browser session storage. Restarting the host requires fresh approval.

**5. Show it.** On the XPS, press P or use the expand icon. Draw a diagram with one finger, circle a mistake in rose, then undo on the tablet. Tap the laptop canvas or press Esc to leave presentation mode. Choose Export → PNG image or SVG drawing, then open the downloaded file. For a projector, use the browser's full-screen command or choose Full screen in the … menu. To keep the host controls available, open the private link in a separate local window and present there.

**6. End access.** On the XPS click the connected count and revoke a device, or choose Stop sharing for everyone. Stop the process with Ctrl+C when finished. End sharing before leaving the XPS unattended. This standalone prototype has no session-lock integration. Revocation blocks further actions and updates. A recipient may retain data already received, including history.

## Drawing and annotation

- One finger draws immediately. Two pan or pinch from 1× to 5×. Tap the fit icon to reset. The dot grid guides drawing and stays out of exports.
- The tray holds a pen, fineliner, translucent highlighter, eraser and temporary laser. Select a colour or use the dot at the right for widths. Each pen remembers its own settings for the tab. Keys 1–5 select tools. Use Ctrl+Z and Ctrl+Shift+Z for shared undo and redo. Clear ink is reversible. Use 0 to fit.
- The … menu switches between Tokyo Night and light paper. Existing ink follows the palette. The host can choose a PNG, JPEG or WebP screenshot or slide image under 20 MB. It is scaled to fit at most 1600 × 1000 and shared with all approved sessions. Replacing the background keeps the ink. Clear first for a clean slide. Image changes have no undo. Export before replacing a background.
- Presentation hides tools. The board uses a fixed 1600 × 1000 canvas without aspect distortion. Laser marks expire after 650 ms without movement. Only committed strokes export. There is no live desktop overlay or presentation-file reader.
- The host serialises actions, checks per-stroke offsets and sends a snapshot plus in-progress strokes on join, followed by ordered changes. On connection loss the tablet pauses drawing. A stroke interrupted before the host receives its end is discarded. Reconnect replaces local state with the host's current document. Completed host edits during the gap are included once. There is no offline tablet queue.
- Host saves are debounced by 90 ms and atomically replace the JSON file. A sudden crash can lose the latest changes. The prototype targets short sessions, with a limit of roughly one million point pairs or 15,000 operations for ink history. The two fixed ink buffers use about 12.2 MiB together before browser overhead, document, compositor and image memory. No device RAM measurement is implied.

## Troubleshooting and removal

If you installed the desktop entry, remove the generated launcher at `~/.local/bin/omarchy-whiteboard` and the matching `io.github.tcballard.omarchy_whiteboard` desktop and SVG files under your XDG applications and hicolor/scalable/apps folders when uninstalling. Leave your saved board in place unless you want to remove it too.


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

Built with the [Omarchy App Starter](https://github.com/tcballard/omarchy-app-template). [Credits](CREDITS.md) · [Whiteboard source licence](LICENSE)
