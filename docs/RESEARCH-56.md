# Round 56: portable build and headless replay CLI

## Sources

- Combat Master ESP listings (EduardoAbaD/CombatMaster-ESP-VisionX and similar
  loaders): free and repackaged tools advertise memory ESP, aim assist and
  loot markers, and wrap everything in a Windows loader. None ships a headless
  replay builder or a build that runs on Linux or macOS.
- Brawl Stars analytics tools (BrawlTools Live, MTADCT stream overlay,
  BattleLogAnalyzer): the useful comparison is not more live ESP but saved
  match review, shareable pages and stream overlays. That is the gap combat
  wraith already fills with its replay, and the reason to make the replay
  reachable without Windows.
- CMake 3.21+ documentation on `if(WIN32)` target grouping and static core
  libraries: platform-only GUI backends belong in a conditional block while
  pure code stays in an unconditional library shared by the GUI and CLI.
- Playwright headless Chromium documentation: `file://` pages can be driven
  with `chromium.launch({ headless: true })` in CI without a display server.

## What changed

- `CMakeLists.txt` builds `combat-wraith-core` (replay builder, page, CSS,
  script and helpers) on every host. The Windows-only block now holds ImGui,
  DirectX 11, `combat-wraith.exe` and the Win32 `combat-wraith-tests`; the
  menu preview stays non-Windows because it uses the software rasterizer.
- New `src/cli_main.cpp` and `combat-wraith-cli`: `--replay`, `--replay-summary`,
  `--version` and `--help` work with no overlay, no GPU and no game. Missing or
  invalid traces exit 5 and write nothing.
- New `tools/check_cli.py` drives the real CLI: version, help, fixture summary
  (`4 frames, 3.0 s, 3 players, 2 teams`), HTML output checks, broken JSON and
  missing file errors. It runs in `ctest` as `cli-replay`.
- `tests/fixtures/trace.json` is the shared fixture for the CLI test and CI.
- `.github/workflows/linux-menu.yml` becomes the `portable build` workflow: it
  builds every portable target, runs all `ctest` tests, writes a replay page
  with the CLI and opens that page in headless Chromium through
  `REPLAY_CLI_HTML` in `tools/replay_browser_test.js`.
- Replay UI polish: primary controls keep 40 px touch targets, small labels
  move from 11 px to 12 px, buttons gain short 140-160 ms colour and transform
  transitions, focus rings use the blue accent and text selection uses the
  accent ink. No gradient and no shadow are added.
- `src/replay_test.cpp` adds three checks for the touch target, label size and
  selection colour; `tools/replay_browser_test.js` reads the computed 40 px and
  12 px values and opens the CLI page at 1366x768.

## Limits

- The overlay still runs on Windows only; the portable build does not read
  game memory or draw the overlay.
- The overlay was not run against a live Combat Master match on this machine.
- Replay stat cards remain computed from the recorded frames; no player ids or
  attacker ids are invented.
