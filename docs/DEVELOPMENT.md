# Development

Use Python 3.11+ and Make for the host. The portable suite also needs Node.js 22+ and Git. Run `./tests/run` from a checkout. See [TESTS.md](../TESTS.md) for browser prerequisites. Run `make test`, `python3 tests/agent.py` and `make test-ask` in sequence.

The optional Rust 1.85 checkout launcher uses no third-party crates. Run `cargo fmt --check`, `cargo test --locked --no-default-features`, `cargo clippy --locked --all-targets -- -D warnings`, `cargo build --locked --release` and `target/release/omarchy-whiteboard --smoke-test`. It executes the Python host in the build checkout. Rebuild after moving the source folder. The desktop entry is for development. No system install is required.

For hardware acceptance record actual Omarchy and Orchard versions, browser and agent versions, Wi-Fi path, live drawing and voice results. Keep private host links and pairing material out of logs. See [README.md](../README.md) for startup and removal.
