# Doodle v0.1.0

Doodle runs a Python host and a dedicated Chromium window on one desktop. The host binds only to 127.0.0.1. It checks Host and Origin, requires the host capability in the URL fragment, serialises edits and saves committed changes atomically. The dedicated Chromium profile lives under the data directory. No agent credential or speech file is written to the board.

The AudioWorklet captures 16 kHz mono input. A local worker loads TinyASR API 10 with the English model, VAD, beam width four and Omarchy as a context hint. Only that worker allows WebAssembly compilation. Speech files are served to same-origin loopback requests. Recognition and rendering are independent. A failed transcription leaves the existing board intact. The default interpreter converts a constrained English request to geometry and passes through the same bounds checks as the optional agent. Both use the existing timed pen and history. The agent is opt-in and runs on the host only.

The host accepts a private board capability or, on a temporary stage, a separate local pen capability. The pen can submit strokes but cannot invoke agents, load images or close the app. Each browser reconnect receives a fresh document snapshot. Unfinished strokes are discarded on disconnect. Agent drawing and manual edits share one history.

Exports are local PNG or SVG downloads. Optional agent CLIs may send the request and an ink preview to a provider. See [agent privacy](ASK.md#agent-selection-and-privacy).
