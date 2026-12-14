# combat wraith

combat wraith is an external ESP and aim overlay for Combat Master on Windows, for people who understand that reading another process in an online game carries a ban risk.

It opens a handle, reads memory and draws in its own layered window. It does not inject a DLL, hook the target process or patch game files.

The HUD line shows the closest enemy, its distance and its health. It uses the same team filter and maximum distance as the ESP. If there is no target, it says `closest none`.

Release [1.2.36](https://github.com/ezurinho/combat-wraith/releases/tag/v1.2.36) carries `combat-wraith.exe`, `CombatWraith-1.2.36-windows-x64.zip`, `offsets.default.json`, `LICENSE`, `RELEASE_NOTES.txt` and `SHA256SUMS.txt`. Published 2026-12-13. The zip is the recommended download because it carries the default offsets file; the first launch copies it to `offsets.json`. The builds are unsigned, so Windows may warn.

## Screenshots

The Linux software backend writes these files with the same draw list as the Windows menu. The renderer takes a window size.

| Desktop 1440x900 | Narrow 390x844 |
|---|---|
| ![combat wraith desktop](docs/screenshots/combat-wraith-1440x900.png) | ![combat wraith narrow](docs/screenshots/combat-wraith-390x844.png) |

## Check your setup

Open `docs/VERIFY.md` for the short check. The replay page has a **Check my setup** button. It shows the installed version, the latest release, the trace, the last error and the team spread. It needs no account.

## Build

```bat
build.bat
build\combat-wraith.exe
```

Or with CMake:

```bat
cmake -B build -A x64
cmake --build build --config Release
```

The build copies `offsets.json` next to the exe, so `build\` is self-contained. Visual Studio with the C++ desktop workload is required; the project is Windows-only.

## Run the release zip

Unzip the release and double-click `combat-wraith.exe`. The first launch copies `offsets.default.json` to `offsets.json` next to the executable. The menu opens with `INSERT`. Aim and trigger only fire while the menu is closed. Settings save on exit and from the Config tab. The game live/offline pill in the header opens the process page from any tab. The two arrows beside it move one page at a time and wrap at the ends.

The menu is a plain list of rectangles, lines and text in `src/drawlist.h`; one ImGui backend and one software backend read it. The menu can be rendered without the game: `--shot menu.png` writes the page to a PNG. On Linux the same menu builds as `combat-wraith-menu`, a small software renderer that CI checks against `tests/fixtures/menu-720x680.png`; it needs no Windows API and no GPU.

The warning lists for cl.exe, g++ and clang live in `cmake/CompilerFlags.cmake`. `cmake -P cmake/CheckCompilerFlags.cmake` prints the three lists and fails when a flag is in the wrong one. It needs no compiler and no Windows. `python3 tools/check_workflow_flags.py` compares every cmake step in `.github/workflows` with those lists, so a Windows step that passes a gcc flag fails on Linux. A job that expands a matrix must pass only flags every runner accepts, and every cmake job declares `WRAITH_FLAGS: MSVC` or `GNU`; a new workflow without that line fails the check.

`combat-wraith.exe --replay trace.json --out replay.html` turns a real `--trace` file into a flat HTML fight replay, and prints the same one-line summary after it writes the page. It refuses an output path that is the trace itself: the page is renamed over its target, so that write would destroy the only copy of the source. `--replay-summary trace.json` prints the frame count, the length, the frames with both teams and the largest gap between frames in time order, with the time where the gap ends, so a trace can be checked before a page is written. An out-of-order trace names the real stall, not the first jump in the file. The page draws the recorded head or body points on a top-down canvas, with team colors, health bars, play/pause, a scrubber, previous/next frame buttons, clickable time marks and a frame counter. It needs no game or Python. The capture time and frame count are in the page.

The timeline marks health drops and player downs. Each mark has the side and the time in its label. Click a mark to jump to that frame. A trace with no health change shows no marks.

The first hit row shows the first second each team took damage. It comes from the same health drops as the timeline. A team with no damage says `none`.

The lowest-health row shows the closest each team came to a wipe, as a share of its opening health, with the time it happened. It needs one frame where both teams are present; a trace without one says `none`.

The team health chart plots each side as a share of its opening health. It uses the recorded values, so it needs no new game read. The final percentages are written above the lines, and an empty trace says it has no samples. A second flat chart puts damage dealt beside damage taken for each team, on one shared scale.

Below the timeline, a flat histogram shows damage per second. Each bar is the health both teams lost in one second. The peak is written above the bars as hp/s. A trace with no damage shows a zero peak and no bar height. The last bar is the second of the last frame; a trace that ends mid-second does not add an empty bar after it.

The team-spread card draws the average distance between living teammates for each side and names the widest split with its time. Playback stops on the last frame instead of looping; pressing play there starts the fight again from the first frame.

The replay test is portable. `npm run test:replay` uses `build\replay-test.exe` on Windows and rebuilds it with `build-replay-test.bat` when the binary is missing or older than its sources; Linux and macOS build the same test with `g++`. The page runs headless in Playwright's Chromium, or in an installed Chrome or Edge when Playwright's browser is not downloaded. The test checks the dps strip, the peak, the frame buttons and the 390 px layout.

`combat-wraith.exe --settings-check` prints the stored settings and names every value the loader clamped to the range the menu offers, so a hand-edited file cannot leave the radar or a key outside the UI. A value with the wrong type is named as ignored (`radar_size: ignored (string)`) instead of calling the file clean, and the three bound keys are printed in hex. It names the preset those sliders match (`legit`, `semi-rage`, `rage` or `custom`). It also names a `settings` block that is not an object, names every key this build does not read (a typo such as `radar_sise`), and names two actions that share a key and exits 6, because one press would do both. It exits 7 when it finds an unknown key. It opens no game and writes nothing. `--settings-check --settings-file <path>` reads another file, such as a backup or the `settings.json.invalid` the save path keeps, without replacing the live file.

`combat-wraith.exe --version` prints the packaged version without opening the game or reading another process. `combat-wraith.exe --help` lists every flag. `--preview` opens the menu in a plain window with no game attached. `--test-overlay` draws the overlay over a plain full-screen test window, so the layered window can be checked without the game.

## Flags

The executable accepts `--help`, `--version`, `--verify`, `--dump`, `--dump-classes`, `--prepare`, `--calibrate`, `--scan-patches`, `--trace`, `--replay`, `--replay-summary`, `--settings-check`, `--settings-file`, `--out`, `--wait`, `--write`, `--menu`, `--preview`, `--test-overlay`, `--capturable`, `--solid`, `--shot` and `--page`.

The menu's `release` page reads the latest GitHub release only when you press `check github`, shows a short changelog line, and `open page` hands the release to your browser. It never replaces the running exe by itself.

## Run from a source checkout

`run.bat`, `build.bat` and `prepare.bat` are checkout helpers; they are not in the release zip. From a checkout:

```bat
run.bat
```

`prepare.bat` waits for a match, calibrates the offsets and writes them to `offsets.json`.

## Remove it

Close the overlay and delete the extracted folder. There is no installer, service or registry entry; `offsets.json` and settings live in that folder.

## What it does not do

- It does not inject into the game, load a DLL or hook the target process.
- It does not bypass the anti-cheat, and it does not promise that an account will avoid a ban.
- It does not run on Linux or macOS, and it does not include a signed installer.
- It does not ship calibrated offsets for every game update; `prepare.bat` exists because those values move.

Using this tool can get the account banned and may carry legal exposure. The license grants no reuse and no use against an account you do not own or control.

The CI job declares `WRAITH_FLAGS` (`MSVC` or `GNU`). The build reads that line and stops at configure time when it names another compiler, so the workflow and the flags cannot drift.

Releases before round 47 were published by GitHub Actions. From round 47, ezurinho publishes each release.
