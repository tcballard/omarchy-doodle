# Development

Use Python 3.11+ and Make for the host. The portable suite also needs Node.js 22+ and Git. Run `./tests/run` from a checkout. See [TESTS.md](../TESTS.md) for browser prerequisites. Run `make test`, `python3 tests/agent.py` and `make test-ask` in sequence.

The optional Rust 1.85 checkout launcher uses no third-party crates. Run `cargo fmt --check`, `cargo test --locked --no-default-features`, `cargo clippy --locked --all-targets -- -D warnings`, `cargo build --locked --release` and `target/release/omarchy-whiteboard --smoke-test`. It executes the Python host in the build checkout. Rebuild after moving the source folder. Use `./install-local` to install a per-user desktop launcher.

Record the Omarchy, Chromium and agent versions alongside the results of the desktop checks. Keep private host links and credentials out of logs. See [README.md](../README.md) for startup and removal.

## Working on v0.2.0

The desktop baseline is `v0.1.0`. Start each feature from `develop/v0.2.0` and target that branch when opening the pull request. Keep `main` on the accepted desktop version until the integrated changes have been tested and approved.

| Feature branch | Scope |
| --- | --- |
| `feature/v0.2.0/orchard-ipad` | Orchard installation and standalone iPad drawing and dictation |
| `feature/v0.2.0/taildrop` | Sending and receiving board exports with Taildrop |
| `feature/v0.2.0/pairing` | Pairing the devices and managing access |
| `feature/v0.2.0/wireless-sharing` | Sharing live ink and reconnecting after interruptions |

For a new feature, branch from the latest integration commit. Replace `my-feature` with a short name.

```sh
git fetch origin
git switch --no-track -c feature/v0.2.0/my-feature origin/develop/v0.2.0
git config branch.feature/v0.2.0/my-feature.gh-merge-base develop/v0.2.0
```

For an existing feature, switch to its branch. On any machine, use `gh pr create --base develop/v0.2.0` to select the integration branch explicitly. After the iPad recording and the checks in the [release checklist](RELEASE.md), open a single pull request from `develop/v0.2.0` into `main`.
