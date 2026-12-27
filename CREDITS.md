# Credits and provenance

Doodle is an original drawing application built on the Omarchy App Starter.

Template authorship: Tom Ballard, 2026, MIT. Preserve this attribution when adapting the starter.
Project author: Tom Ballard.

- app conventions: [build-omarchy-apps](https://github.com/tcballard/build-omarchy-apps).
- Community badge artwork: [omarchy-badges](https://github.com/tcballard/omarchy-badges), pinned to 75975e5b5bf75e7ede3764bcd2950046f7abfe2c. No badge artwork is bundled.
- The pure Python websockets 16.0 implementation is bundled under its [BSD licence](vendor/websockets/LICENSE).

- The offline drawing command uses an outline derived from [Omarchy logo.svg](https://github.com/omacom/omarchy/blob/quattro/logo.svg) by David Heinemeier Hansson. See [the licence](assets/OMARCHY-LICENSE). The drawing is an outline of the wordmark.
- [TinyASR](https://github.com/dkaraush/tinyasr/tree/39021c5372df3d311c9968583c60331e03ab097b) by Dmytro Karaush and contributors, GPL-3.0-or-later. The optional `./setup-voice` step downloads the WebAssembly build and English-capable model. See the pinned upstream revision for the source, build instructions, licence and training attribution.
- [Silero VAD](https://github.com/snakers4/silero-vad) by Silero Team, MIT. The compressed voice activity model is from the same TinyASR revision. See the [upstream licence](https://github.com/snakers4/silero-vad/blob/master/LICENSE).
- The Doodle sources retain their MIT terms. The source tree excludes the downloaded `voice/` files. The private rehearsal kit is for local device testing only.
