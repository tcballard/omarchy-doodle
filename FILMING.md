# Record a desktop drawing

For a live model demonstration open Doodle, press **D** and select an agent. Review the model, request and drawing duration. Choose **Add to sketch** to preserve existing ink. Press **Draw** and use **P** to hide the tools. **Esc** returns to the board after the drawing finishes. Keep private links, credentials and notifications out of shot.

## Rehearse the sample rocket

The included Moon shot is a prepared stroke sequence. It demonstrates the local pen and animation. Label it as a replay if you show it.

1. From the source folder start a temporary board with `./whiteboard --stage --open`. This needs port 8770 and the default data folder free.
2. In another terminal run `./draw --delay 5`. Return to the board. The 114 strokes take 15 seconds. For a slower take, use `./draw --seconds 25 --delay 8`.
3. Circle the trajectory with the rose pen and undo once. Export the result before closing.
4. Use `./draw --again` to repeat an agent-only take. After manual edits or undo, start a fresh stage. Ctrl+C in the host terminal ends the stage and discards its temporary board.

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

Use the test dependencies in TESTS.md with BROWSER set to your Chromium executable. Run `python3 tests/agent.py` for the real-time CLI and access tests. Run `python3 tests/record.py` with FFmpeg and libx264 available to produce results/Moonshot.mp4. Run tests one at a time with port 8770 free.

The silent 4:3 preview uses real browser screenshots of the local drawing window at 30 frames per second. It advances the drawing schedule frame by frame and waits for rendered ink. A simulated finger adds the final circle and undoes it. Use the real-time test for timing. Physical devices have yet to be tested.
