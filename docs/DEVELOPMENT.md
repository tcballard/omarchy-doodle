# Development

Use Python 3.11+ and Make for the host. The portable suite also needs Node.js 22+ and Git. Run `./tests/run` from a checkout. See [TESTS.md](../TESTS.md) for browser prerequisites. Run `make test`, `python3 tests/agent.py` and `make test-ask` in sequence.

The optional Rust 1.85 checkout launcher uses no third-party crates. Run `cargo fmt --check`, `cargo test --locked --no-default-features`, `cargo clippy --locked --all-targets -- -D warnings`, `cargo build --locked --release` and `target/release/omarchy-whiteboard --smoke-test`. It executes the Python host in the build checkout. Rebuild after moving the source folder. Use `./install-local` to install a per-user desktop launcher.

Record the Omarchy, Chromium and agent versions alongside the results of the desktop checks. Keep private host links and credentials out of logs. See [README.md](../README.md) for startup and removal.
