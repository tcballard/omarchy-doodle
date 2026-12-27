# Project instructions

This is Omarchy Whiteboard, an Omarchy app project. Read README.md and ARCHITECTURE.md before changes.

- Run ./tests/run. Follow docs/DEVELOPMENT.md for native checks.
- Use [build-omarchy-apps](https://github.com/tcballard/build-omarchy-apps) guidance and verify current upstream contracts before relying on version-specific APIs.
- Preserve the centered README title, single category badge where applicable, and prominent original-project credit. Do not claim a screenshot, package listing or supported version without evidence.
- Keep settings owned by this project. Removal must preserve user data and unrelated desktop configuration.
- Use focused tests for changed behaviour. Portable checks do not establish live acceptance.
- SHA-pin workflow actions, minimize token permissions, keep authoring files out of installed runtime payloads.
- Keep release notes outcome-focused using Merge and Tell guidance when available.
- Never edit .template/blueprint to change an initialized product; those files retain starter provenance. Edit product files directly.
- Widgets are a future template type. Do not invent widget-core contracts in this project.

# Using the shared pen

When the user asks you to draw on Whiteboard from this checkout, create original stroke commands for the subject they describe. Use the compact grammar in the GUIDE constant in sketch.py. On a running local stage pipe your lines to `./draw --ink - --delay 0 --seconds 10` with a quoted here document. Do not substitute the default rocket or use a background image. For a new local rehearsal use `./whiteboard --stage --open` if needed. Keep existing sessions open unless the user asks to stop. Preserve the user's ink and keep private host links, tokens and keys out of the conversation. If the current board already contains work, use the in-app Add to sketch flow for additions or ask before replacing it. Report the number of confirmed strokes.
