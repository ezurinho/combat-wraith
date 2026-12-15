# Build combat wraith

Windows 10/11 x64. The overlay is plain C++20 with CMake; the replay page is
generated HTML and needs Node only for its browser test and the docs renders.

## Prerequisites

- Visual Studio 2022 or newer with the **Desktop development with C++**
  workload (MSVC v143+, Windows 10/11 SDK).
- CMake 3.21 or newer (the copy that ships with Visual Studio works).
- Node 20 or newer, only for `npm ci` in `tools/` (Playwright browser test and
  the docs renders).

## Build

```bat
cmake -S . -B build -A x64
cmake --build build --config Release
```

The executable lands in `build\Release\combat-wraith.exe`. `build.bat` runs the
same two commands with the vcvars environment already loaded.

## Test

```bat
ctest --test-dir build -C Release --output-on-failure
```

The suite covers the config loader, flags, the pattern matcher, the draw list,
the replay builder and the update parser. `tests.bat` compiles the same tests
with `cl /W4 /permissive-` outside CMake.

The gates that read the source and the docs:

```bat
python tools\check_ui_style.py
python tools\check_english.py
python tools\check_readme_truth.py --exe build\Release\combat-wraith.exe
python tools\test_theme_default.py
python tools\check_workflow_flags.py
```

The replay test can also be built alone, without CMake or the game libraries:

```bat
build-replay-test.bat
```

It writes `build\replay-test.exe` with the version from `.github\version`, then the
browser test and the docs renders use it:

```bat
npm run test:replay -- build\replay-test.exe
node tools\render_pages.js build\replay-test.exe
```

`tools\check_shot.py` renders the menu with the software backend and compares
it against `tests\fixtures\menu-720x680.png`.

## Replay page

The replay builder writes the HTML without the game:

```bat
build\Release\combat-wraith.exe --replay trace.json --out replay.html
```

Its browser test needs Playwright once:

```bat
npm ci
npm run test:replay
```

## Docs renders

`tools\render_pages.js` writes the full replay page at 1920x1080 and 1366x768
into `docs\renders\`. It fails when the page scrolls sideways or a card leaves
the viewport, so a layout regression cannot reach the docs.

```bat
node tools\render_pages.js
```

## Release

`docs\releasing.md` has the release steps. The Windows workflow builds the exe,
the zip, `SHA256SUMS.txt` and the notes, and uploads them to a release that the
`ezurinho` account creates first. The build is unsigned; Windows SmartScreen
may warn.
