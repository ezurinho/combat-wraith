# Build combat wraith

The overlay is plain C++20 with CMake. The replay builder, the headless CLI, the
help tool, the software menu preview and most tests are portable and build on
Windows, Linux and macOS. The overlay window, DirectX 11 drawing, process memory
reads and the config tests are Windows-only.

## Windows overlay and portable build

Prerequisites:

- Windows 10/11 x64.
- Visual Studio 2022 or newer with the **Desktop development with C++**
  workload (MSVC v143+, Windows 10/11 SDK).
- CMake 3.21 or newer (the copy that ships with Visual Studio works).
- Python 3.9 or newer for the menu preview test, the CLI test and the source
  gates.
- Node 20 or newer, only for `npm ci` in `tools/` (Playwright browser test and
  the docs renders).

```bat
cmake -S . -B build -A x64
cmake --build build --config Release
```

The executable lands in `build\Release\combat-wraith.exe`, beside
`combat-wraith-cli.exe` and the portable test executables. `build.bat` runs the
same two commands with the vcvars environment already loaded.

```bat
ctest --test-dir build -C Release --output-on-failure
```

On Windows `ctest` runs the config and settings tests, the flags parser, the
pattern matcher, the draw list, the replay builder, the repo agent tests, the
update parser, the CLI replay check, the repo agent CLI check and the
settings-check script. The menu preview tests do not exist on Windows because
the preview uses the software rasterizer built for non-Windows hosts.

`tests.bat` compiles the same native suite as CMake's `combat-wraith-tests`
target (`tests.cpp`, `fixture.cpp`, `src\config.cpp`, `src\settings.cpp`,
`src\modes.cpp` and `src\keys.cpp`) with `cl /W4 /permissive-` outside CMake and
runs it, then builds and runs `combat-wraith-agent-test` (`src\agent_test.cpp`,
`src\agent.cpp` and `src\flags.cpp`). Use `ctest` for the portable targets and
the menu preview tests.

## Linux and macOS portable build

CMake only defines the portable targets here. ImGui, DirectX 11, the Win32
overlay and `combat-wraith-tests` are skipped, so the build is clean with the
system compiler and no Windows libraries.

Ubuntu/Debian prerequisites:

```bash
sudo apt-get update && sudo apt-get install -y build-essential cmake zlib1g-dev python3
```

macOS prerequisites (Xcode Command Line Tools include zlib and the compiler):

```bash
xcode-select --install
brew install cmake
```

Configure, build and test:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 2
ctest --test-dir build --output-on-failure
python3 tools/check_readme_truth.py --exe build/combat-wraith-help
```

The portable targets are:

| target | what it is |
| --- | --- |
| `combat-wraith-cli` | headless replay and repo agent CLI: `--replay`, `--replay-summary`, `--agent-run`, `--agent-status`, `--version`, `--help` |
| `combat-wraith-help` | same flags and help text as the overlay, used by the README check |
| `combat-wraith-core` | static library with the replay builder, page, CSS, script and helpers |
| `combat-wraith-replay-test` | replay data tests and the HTML fixtures the browser test uses |
| `combat-wraith-agent-test` | repo agent tests: learning rules, real checks, dry run and the real cycle |
| `combat-wraith-flags-test` | flag parser tests |
| `combat-wraith-drawlist-test` | draw list geometry tests |
| `combat-wraith-pattern-test` | byte-pattern parser tests |
| `combat-wraith-update-test` | version, release JSON, checksum and cache parser tests |
| `combat-wraith-menu` | non-Windows only: software menu renderer and preview CLI |
| `combat-wraith-menu-test` | non-Windows only: menu click-path tests |

The portable CLI writes the same replay page as the overlay:

```bash
build/combat-wraith-cli --replay tests/fixtures/trace.json --out replay.html
build/combat-wraith-cli --replay-summary tests/fixtures/trace.json
```

The summary reads `4 frames, 3.0 s, 3 players, 2 teams`. A missing or invalid
trace exits 5 without writing a page. `tools/check_cli.py` runs those paths,
and the `portable build` workflow (`.github/workflows/linux-menu.yml`) builds and
tests everything on Ubuntu, writes a replay page with the CLI and opens that
page in headless Chromium.

What stays Windows-only: the overlay window (`--preview`, `--menu`,
`--test-overlay`), DirectX 11 rendering, process memory access (`--verify`,
`--dump`, `--trace`), the update downloader, and the config/settings clamp tests
in `tests.cpp`. The ESP geometry, aim math, draw list, flags, replay builder and
update parser are portable and tested on every host.

## Source, docs and workflow gates

The gates that read the source, docs and workflows (the same ones `windows.yml`
runs in its `build` job, plus the `action-pins` job):

```bat
python tools\check_ui_style.py --self-test
python tools\check_ui_style.py
python tools\check_english.py --self-test
python tools\check_english.py
python tools\check_readme_truth.py --exe build\Release\combat-wraith.exe
python tools\test_theme_default.py
python tools\check_action_pins.py --self-test
python tools\check_action_pins.py
python tools\check_workflow_hygiene.py --self-test
python tools\check_workflow_hygiene.py
python tools\check_agent_cli.py --exe build\Release\combat-wraith.exe
python tools\check_agent_cli.py --exe build\Release\combat-wraith-cli.exe
```

`tools/check_workflow_flags.py` checks the compiler flag lists that the
workflows and `cmake/CompilerFlags.cmake` carry; run it when a compiler flag
changes.

The replay test can also be built alone on Windows, without CMake or the game
libraries:

```bat
build-replay-test.bat
```

It writes `build\replay-test.exe` with the version from `.github\version`, then the
browser test and the docs renders use it:

```bat
npm run test:replay -- build\replay-test.exe
node tools/render_pages.js build\replay-test.exe
```

`tools/check_shot.py` renders the menu with the software backend and compares
it against `tests/fixtures/menu-720x680.png`.

## Replay page

The replay builder writes the HTML without the game:

```bat
build\Release\combat-wraith.exe --replay trace.json --out replay.html
```

On Linux and macOS use `build/combat-wraith-cli --replay trace.json --out replay.html`.
Its browser test needs Playwright once:

```bash
npm ci
npm run test:replay
```

## Docs renders

`tools/render_pages.js` writes the full replay page at 1920x1080 and 1366x768
into `docs/renders/`. It fails when the page scrolls sideways or a card leaves
the viewport, so a layout regression cannot reach the docs.

```bash
node tools/render_pages.js
```

## Release

`docs/releasing.md` has the release steps. The `windows-release.yml` workflow
is manual dispatch only: it builds the exe, the zip, `RELEASE_NOTES.txt` and
`SHA256SUMS.txt`, and uploads six assets to a release that the `ezurinho`
account creates first. The build is unsigned; Windows SmartScreen may warn.
