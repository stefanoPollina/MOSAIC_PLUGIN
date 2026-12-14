# Agents: read this first

This plugin ships with the Mosaic web synth and follows the same protocol:
**https://github.com/stefanoPollina/mosaic_subtractive_fm/blob/main/docs/cross-agent-protocol/README.md**, and its HANDOFF.md for what's in progress.

What's specific to this repository:
- **Every push builds, and a push to `main` publishes a public Release.** A branch named `trial…` publishes a test pre-release. Never push to `main` or tag a release without the owner's OK. Work on a branch and open a PR.
- `ui/index.html` is built from the **live** web page: `python3 tools/build_ui.py <path>/index.html`. Don't hand-edit it.
- Anything the web page hooks on `Engine.prototype.setState` / `noteOn` must also be called from `ui/bridge.js`, because PluginEngine overrides both.
- C++ ports of the engines (`Source/`) must match the browser. Compile DSP with `-ffp-contract=off`, use the engines' own deterministic maths, and run the parity tests in `tests/` (voice, FX, wavetable, ORB, Elements, …) before a PR. Put the numbers in the PR.
- Nothing is allocated on the audio thread.
