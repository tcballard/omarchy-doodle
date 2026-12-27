# Prepare a release

The included workflow creates a **draft source release**. It never publishes a marketplace listing or promises a prebuilt installer.

## v0.1.0 · Omarchy desktop

The first target is a desktop source checkout with a per-user launcher, manual drawing, PNG and SVG exports, local speech recognition, optional agents and local rehearsal tools. Keep the private rehearsal archive, voice downloads, browser profiles, credentials and test drawings out of the release. Review matching source, build instructions, licences and attribution separately before distributing any bundled speech engine or models.

1. Test a clean source copy with Python 3.11+ and Chromium. Run `./install-local`, find Doodle and its scribble in the app menu, draw offline, exit and reopen. Reinstall with `--agent` and check the same drawing survives. Verify removal leaves the board in place. Run `./setup-voice` and `./setup-voice --check` for speech.
2. Repeat the checks on another Omarchy installation. Test the actual microphone and at least the default agent. Distinguish live provider results from simulated routing.
3. Once a candidate is agreed, update VERSION, Cargo.toml, Cargo.lock, the CLI, Makefile and current documentation together. Include new tests in the candidate commit. From that clean commit run `./tests/run`, [native checks](DEVELOPMENT.md) and the [browser suite](../TESTS.md). Repeat the relevant desktop checks on those inputs.
4. Record the exact commit, platform, commands, results and limitations in [ACCEPTANCE.json](ACCEPTANCE.json). Mark it passed only after actual acceptance. Commit acceptance evidence separately, with documentation changes only.
5. After approval, tag the accepted commit. The source workflow expects the tag and version to match. Review its draft, checksums and release notes before publication. The optional Rust launcher expects the source checkout to remain in its build location and cannot be distributed as a standalone executable.

## v0.2.0 · after the iPad recording

The maintainer will handle Orchard installation, physical iPad testing, Taildrop, pairing and live wireless sharing separately. These features and their tests are outside v0.1.0. Keep the rehearsal build private. Record the iPad demonstration before preparing a release of v0.2.0. Incorporate the results and retest desktop compatibility before tagging it.
