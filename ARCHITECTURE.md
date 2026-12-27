# Architecture

The XPS owns a single 1600 × 1000 document. The Python host in `whiteboard` serialises mutations, persists committed ink and enforces capabilities. The browser renders local input immediately. Static UI files and the pure Python WebSocket implementation ship in the checkout. The optional Rust launcher in `src/main.rs` starts the same host from its original checkout. The tablet needs only the `tablet` launcher, the host's public certificate and system prerequisites.

The loopback host link grants control. The separate TLS listener admits tablet clients through expiring codes and a host approval step. Only the local host can ask for generated drawings. The temporary stage grants a separate local pen access to draw. Credentials stay outside the repository.

The microphone sends short PCM samples to the XPS for optional local transcription. The selected agent receives a visual request after submission. Its output must pass the bounded grammar in `sketch.py` and match the board revision before replay. The agent never receives a Whiteboard session key from the prompt. External agent permissions and data policies depend on the user's installed CLI. See [ASK.md](ASK.md).
