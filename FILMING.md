# Moon shot • film a Whiteboard take

The optional v0.0.2 rehearsal mode uses a local drawing client. The agent executes a prepared pen plan, streaming individual strokes through the same board protocol as the tablet. The cursor labelled Agent follows incoming points. No image is pasted onto the canvas. Nothing posts to X.

## On the XPS

Stop a running Whiteboard host first. Use the repository root. For a solo rehearsal start the host in a terminal.

```sh
./whiteboard --stage --open
```

To include the iPad, use this command instead with your actual private Wi-Fi IPv4 address.

```sh
./whiteboard --stage --open --share 192.168.1.34
```

The stage uses the usual certificate folder for the same IP. Pair with the tablet launcher as described in README.md and approve drawing. Keep the host terminal and all codes out of shot. Never pass the private URL or keys into a prompt.

## The take

1. The stage starts blank. Leave the tablet in normal mode for the pens. Press P on the XPS for a clean presenter view.
2. From a second terminal in this folder, run `./draw --delay 5`. Return to the board. The rocket starts five seconds later and the complete drawing takes 15 seconds. To let your agent trigger it, ask it to run the same command on the XPS.
3. When the gold underline lands, use the rose pen on the tablet to circle the trajectory. Tap undo once. Hold the shot on both screens. Export before ending the session if you want the result.
4. To repeat an agent-only take use `./draw --again`. After manual strokes or undo, restart the stage and pair again. The demo blocks automatic replacement of manual edits. Ctrl+C stops the client. Ctrl+C in the host terminal ends the stage and discards its temporary board. The normal saved board stays untouched.

Try `./draw --seconds 25 --delay 8` for a slower live take. Keep the XPS window visible while filming. Use a phone to capture both physical devices in one frame. Real tablet performance still needs testing.

## Direct another drawing

An agent can create its own JSON file and run `./draw path/to/plan.json`. The file is a list of strokes, in drawing order. The first pair in p starts the line. Following pairs are smooth path samples. Coordinates are integers from (0,0) top left to (1600,1000) bottom right. The tools are pen, fine, marker and eraser. Colour indices 0–5 are ink, blue, violet, rose, amber and green. Width is in board units from 1 to 96.

```json
[
  {"tool":"pen","width":6,"color":1,"p":[440,500,680,410,920,500,1160,410]},
  {"tool":"pen","width":6,"color":4,"p":[1100,402,1160,410,1160,410,1125,465]}
]
```

For flowing animation, space samples about four units apart. The sample plan comes from the prior 114-stroke Moon shot SVG. The driver samples its curves and draws the rocket first. No model service runs inside the prototype. An external agent can choose, generate or adapt the stroke file.

## Verification and recording

Use the test dependencies in TESTS.md with BROWSER set to your Chromium executable. Run `python3 tests/agent.py` for the real-time CLI and access tests. Run `python3 tests/record.py` with FFmpeg and libx264 available to produce results/Moonshot.mp4. Run tests one at a time with ports 8770 and 8771 free.

The silent 4:3 preview uses real browser screenshots of the paired tablet view at 30 frames per second. It advances the drawing schedule frame by frame and waits for rendered ink. A simulated finger adds the final circle and undoes it. Use the real-time test for timing. Physical devices have yet to be tested.
