# Credits and provenance

Omarchy Whiteboard is an original drawing application built on the Omarchy App Starter.

Template authorship: Tom Ballard, 2026, MIT. Preserve this attribution when adapting the starter.
Project author: Tom Ballard.

- app conventions: [build-omarchy-apps](https://github.com/tcballard/build-omarchy-apps).
- Community badge artwork: [omarchy-badges](https://github.com/tcballard/omarchy-badges), pinned to 75975e5b5bf75e7ede3764bcd2950046f7abfe2c. No badge artwork is bundled.
- The pure Python websockets 16.0 implementation is bundled under its [BSD licence](vendor/websockets/LICENSE).

- The offline drawing command uses an outline derived from [Omarchy logo.svg](https://github.com/omacom/omarchy/blob/quattro/logo.svg) by David Heinemeier Hansson. See [the licence](assets/OMARCHY-LICENSE). The drawing is an outline of the wordmark.
- [TinyASR](https://github.com/dkaraush/tinyasr/tree/39021c5372df3d311c9968583c60331e03ab097b) by Dmytro Karaush and contributors, GPL-3.0-or-later. The offline distribution contains the unmodified WebAssembly build and English-capable model, the matching Rust source, web build script, README and GPL text under voice/source. Model training attribution is in the upstream README. The source checkout installs optional speech assets separately with setup-voice.
- [Silero VAD](https://github.com/snakers4/silero-vad) by Silero Team, MIT. The compressed voice activity model is from the same TinyASR revision. The offline kit includes its licence.
- The Whiteboard sources retain their MIT terms. The combined offline distribution is supplied under GPL-3.0-or-later with the component notices preserved.
