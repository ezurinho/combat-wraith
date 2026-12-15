# Round 61: portable CLI and replay polish (1.2.50)

## What shipped

- `combat-wraith-cli` is a portable executable built from `src/cli_main.cpp`
  and `combat-wraith-core`. It turns a saved trace into the same replay HTML on
  Windows, Linux and macOS, prints the one-line summary and never touches
  process memory or opens a window. Flags: `--replay`, `--replay-summary`,
  `--out`, `--version`, `--help`.
- `CMakeLists.txt` guards every Windows-only target (`imgui_lib`,
  `combat-wraith`, `combat-wraith-tests`) behind `if(WIN32)` and builds the
  replay HTML modules as `combat-wraith-core` for all hosts. Linux/macOS only
  need a C++20 compiler, CMake, zlib for the menu preview and Python for tests.
- `docs/BUILD.md` now has separate Windows and Linux/macOS instructions, the
  target table and the list of what stays Windows-only.
- `.github/workflows/linux-menu.yml` is now `portable build`: full configure,
  build of every portable target, all `ctest` tests, CLI replay output and a
  headless Chromium pass over both the test fixtures and the CLI-written page.
- `tools/check_cli.py` and `tests/fixtures/trace.json` cover summary, HTML
  output, broken JSON (exit 5), missing file (exit 5) and no mode (exit 2).
- Replay CSS polish: 40 px primary button targets, 12 px minimum labels, blue
  focus ring, accent text selection and short colour/transform transitions;
  reduce-motion still stops every animation. Tests in `src/replay_test.cpp` and
  `tools/replay_browser_test.js` check the computed values.

## Limits

- The overlay and live memory reads stay Windows-only.
- No live Combat Master match was run; the replay builder was tested with saved
  traces and fixtures only.
