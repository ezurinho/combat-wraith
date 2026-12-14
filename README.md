# combat wraith

combat wraith is an external ESP and aim overlay for Combat Master on Windows, for people who understand that reading another process in an online game carries a ban risk.

It opens a handle, reads memory and draws in its own layered window. It does not inject a DLL, hook the target process or patch game files.

The menu opens dark. The config page has one `dark theme` row that switches to a light palette and writes the choice to `settings.json`; the next start uses it.

The HUD line shows the closest enemy, its distance and its health. It uses the same team filter and maximum distance as the ESP. If there is no target, it says `closest none`.

Release [1.2.48](https://github.com/ezurinho/combat-wraith/releases/tag/v1.2.48) carries `combat-wraith.exe`, `CombatWraith-1.2.48-windows-x64.zip`, `offsets.default.json`, `LICENSE`, `RELEASE_NOTES.txt` and `SHA256SUMS.txt`. Published 2026-12-14. The zip is the recommended download because it carries the default offsets file; the first launch copies it to `offsets.json`. The builds are unsigned, so Windows may warn. The menu has a native **update** page: it shows the installed and latest release, checks the public feed once with a six-hour cache, and downloads the release zip to the local data folder after verifying its SHA-256 against the published checksum list. `--check-updates` prints the same answer in a terminal and exits 0, 1 or 2. The replay adds a **largest 5 s swing** card with a jump button, a **time in lead** card that splits the clock into blue, red and even time, a **half health** card that names the first second a team fell to half of its opening health, a **longest lead** card that names the side that held the damage lead the longest, with its share of the trace, and a **comebacks** card that counts every time a side went behind and then took the lead, with the second of each one. Each card has one large number and a flat bar. The page keeps a warm flat palette, 16 px text and a 30 px title. It fits 360 px.

## Screenshots

These captures come from the replay page built from a real trace. They show the largest 5 s swing, the comeback card, the health control strip, the numbered sections, the warmer flat palette and the 360 px layout. Each capture is a full page at that viewport, not a crop.

| Replay 1440x900 | Replay 390x844 | Replay 360x800 |
|---|---|---|
| ![replay at 1440](docs/screenshots/replay-1440x900.png) | ![replay at 390](docs/screenshots/replay-390x844.png) | ![replay at 360](docs/screenshots/replay-360x800.png) |

## Check your setup

Open `docs/VERIFY.md` for the short check. The replay page has a **Check my setup** button. It shows the installed version, the latest release, the trace, the last error, the team spread, the health control seconds, the largest 5 s swing and the comeback count. It needs no account. The release check has a four-second timeout and keeps its cause on the page. A failed check shows a **Retry** button and sets `aria-busy` while it waits.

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

Unzip the release and double-click `combat-wraith.exe`. The first launch copies `offsets.default.json` to `offsets.json` next to the executable. The menu opens with `INSERT`. Aim and trigger only fire while the menu is closed. Settings save on exit and from the Config tab.

The menu is a plain list of rectangles, lines and text in `src/drawlist.h`; one ImGui backend and one software backend read it. The menu can be rendered without the game: `--shot menu.png` writes the page to a PNG. On Linux the same menu builds as `combat-wraith-menu`, a small software renderer that CI checks against `tests/fixtures/menu-720x680.png`; it needs no Windows API and no GPU.

The warning lists for cl.exe, g++ and clang live in `cmake/CompilerFlags.cmake`. `cmake -P cmake/CheckCompilerFlags.cmake` prints the three lists and fails when a flag is in the wrong one. It needs no compiler and no Windows. `python3 tools/check_workflow_flags.py` compares every cmake step in `.github/workflows` with those lists, so a Windows step that passes a gcc flag fails on Linux. A job that expands a matrix must pass only flags every runner accepts, and every cmake job declares `WRAITH_FLAGS: MSVC` or `GNU`; a new workflow without that line fails the check.

`combat-wraith.exe --replay trace.json --out replay.html` turns a real `--trace` file into a flat HTML fight replay. The page draws the recorded head or body points on a top-down canvas, with team colors, health bars, play/pause, a scrubber, previous/next frame buttons, clickable time marks and a frame counter. It needs no game or Python. The capture time and frame count are in the page.

The timeline marks health drops and player downs. Each mark has the side and the time in its label. Click a mark to jump to that frame. A trace with no health change shows no marks.

The replay works from the keyboard. Focus the stage, then use Left and Right to step, Home and End to jump, Space to play or pause, and M to show the map cells. The scrubber has an accessible name and announces the frame and time. Every chart has a text summary; the map control chart also has a data table. The page uses a 16 px type scale, a 30 px title, a flat four-cell summary with 18 px tabular numbers, amber section indices, numbered section heads for fight flow, space and damage, and 40 px controls. It fits 360 px without horizontal scroll. The largest 5 s swing is a flat card with one large number and a jump button.

The first hit row shows the first second each team took damage. It comes from the same health drops as the timeline. A team with no damage says `none`.

The lowest-health row shows the closest each team came to a wipe, as a share of its opening health, with the time it happened. It needs one frame where both teams are present; a trace without one says `none`.

The team-spread card draws the average distance between living teammates for each side and names the widest split with its time. Playback stops on the last frame instead of looping; pressing play there starts the fight again from the first frame. A trace that ends mid-second does not add an empty bar after it in the damage-per-second strip, and a hand-edited timestamp cannot grow the strip past six hours.

The team health chart plots each side as a share of its opening health. It uses the recorded values, so it needs no new game read. The final percentages are written above the lines, and an empty trace says it has no samples. A second flat chart puts damage dealt beside damage taken for each team, on one shared scale.

The alive chart plots the number of living players on each team as a step line. A dashed line marks each down, and the **Alive count data** table lists every change. The setup check reports how many changes the trace holds. A trace without both teams, or without frames, gets a clear empty state.

The health control strip divides the fight into one segment per recorded second. It colors each second by the team with the larger share of its opening health. The head counts the blue, red and even seconds. It is a health signal, not an objective claim. A trace without a shared frame says so, and the setup check reports the same count. A fight longer than 120 seconds adds `Showing 120 of N recorded seconds.`, so the head is not read as the whole match.

The team pressure chart shows the average distance from each living player to the nearest enemy, one flat line per team. A lower line means that team is closing space; a higher line means it is playing apart. It works with one player on each side, and a trace without both sides says so.

The damage lead chart plots cumulative damage dealt by blue minus red. A line above zero means blue leads; below zero means red leads. It prints the final lead and the largest lead, and a trace without damage gets an empty state.

The **largest 5 s swing** reads the same lead in a rolling five-second window. It names the side and the two times, and its **Jump to** button moves the stage to the end frame. A trace shorter than five seconds uses the whole trace and says so. A trace without damage says so and has no jump button.

The **comebacks** card counts each time a side went behind on damage and then took the lead. It names the second of every comeback and keeps one count per side. The first side to lead is not a comeback, and a move from even back to the same side is not one either. A level count reads `tied 1 each`; a fight where one side led from the first hit says `no lead change`; equal damage on both sides says `even`; a trace without damage says `none`. The setup check repeats the same count.

The map control chart shows the share of recorded map cells closest to each team. It uses the same recorded positions as the stage, caps at 64 samples and does not claim an objective. The final share is above the lines, and the details table keeps every sample. The **Map cells** button draws the same 16 by 16 grid on the stage for the current frame and prints the blue and red cell counts.

Below the timeline, a flat histogram shows damage per second. Each bar is the health both teams lost in one second. The peak is written above the bars as hp/s. A trace with no damage shows a zero peak and no bar height.

The damage lead chart uses the same recorded health drops as the damage share. It adds no game read and no network request. See `docs/RESEARCH.md` for the round 50 ideas, `docs/RESEARCH-R51.md` for round 51, `docs/RESEARCH-54.md` for the round 54 sources and `docs/RESEARCH-55.md` for the round 55 sources.

`combat-wraith.exe --settings-check` prints the stored settings and names every value the loader clamped to the range the menu offers, so a hand-edited file cannot leave the radar or a key outside the UI. A value with the wrong type is named as ignored (`radar_size: ignored (string)`) instead of calling the file clean, and the three bound keys are printed in hex. It names the preset those sliders match (`legit`, `semi-rage`, `rage` or `custom`). It also names a `settings` block that is not an object, names every key this build does not read (a typo such as `radar_sise`), and names two actions that share a key and exits 6, because one press would do both. It exits 7 when it finds an unknown key. It opens no game and writes nothing. `--settings-check --settings-file <path>` reads another file, such as a backup or the `settings.json.invalid` the save path keeps, without replacing the live file.

The replay builder is split by job: `src/replay_page.cpp` assembles the page, `src/replay_css.cpp` holds the stylesheet, `src/replay_script.cpp` holds the client script, `src/replay_util.cpp` formats text and `src/replay.cpp` keeps map control and file I/O. The replay test is portable. `npm run test:replay` builds the plain C++ replay test with `g++` when no binary is given, then drives the page in Chromium on Linux. The Windows job still passes its CMake binary. The test checks the dps strip, the peak, the frame buttons, the keyboard controls, the map cell toggle, the map control table, the alive chart, its table, the health control strip, the largest swing and its jump button, the time in lead shares, the longest lead run, the retry state and the 360 px layout. The native replay test also calls the map grid directly, so a wrong cell owner fails without a browser.

The replay builder is split by job: `src/replay_page.cpp` assembles the page, `src/replay_css.cpp` holds the stylesheet, `src/replay_script.cpp` holds the client script, `src/replay_util.cpp` formats text and `src/replay.cpp` keeps map control and file I/O. The replay test is portable. `npm run test:replay` builds the plain C++ replay test with `g++` when no binary is given, then drives the page in Chromium on Linux. The Windows job still passes its CMake binary. The test checks the dps strip, the peak, the frame buttons, the keyboard controls, the map cell toggle, the map control table, the alive chart, its table, the health control strip, the largest swing and its jump button, the time in lead shares, the longest lead run, the comeback count and its tie, the sampled control note, the retry state and the 360 px layout. The native replay test also calls the map grid directly, so a wrong cell owner fails without a browser.

`combat-wraith.exe --version` prints the packaged version without opening the game or reading another process. The replay test has a benchmark mode that builds a 20,000-frame page and prints its time; the 1.2.48 run took 1587 ms. `combat-wraith.exe --help` lists every flag. `--preview` opens the menu in a plain window with no game attached. `--test-overlay` draws the overlay over a plain full-screen test window, so the layered window can be checked without the game.

## Flags

The executable accepts `--help`, `--version`, `--verify`, `--dump`, `--dump-classes`, `--prepare`, `--calibrate`, `--scan-patches`, `--trace`, `--replay`, `--replay-summary`, `--out`, `--wait`, `--write`, `--menu`, `--preview`, `--test-overlay`, `--capturable`, `--solid`, `--shot`, `--page` and `--check-updates`.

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
