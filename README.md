# combat wraith

combat wraith is an external ESP and aim overlay for Combat Master on Windows.
It opens a handle, reads memory and draws in its own layered window. It writes to game memory only when you apply a patch from `offsets.json` or turn on the `angle write` aim method; it does not inject a DLL, hook the target process or patch game files on disk.

[![Download the latest release](https://img.shields.io/github/v/release/ezurinho/combat-wraith?style=for-the-badge&label=Download&color=2ea44f&logo=github)](https://github.com/ezurinho/combat-wraith/releases/latest)

Release [1.30.0](https://github.com/ezurinho/combat-wraith/releases/tag/v1.30.0) carries `combat-wraith.exe`, `CombatWraith-1.30.0-windows-x64.zip`, `offsets.default.json`, `LICENSE`, `RELEASE_NOTES.txt` and `SHA256SUMS.txt`. The zip carries `combat-wraith.exe` plus `offsets.default.json`; the single exe also works alone because the default offsets are built in.

- **Offscreen arrows, aim priority and crosshair preview 1.30.0**: the visuals page (advanced mode) gains `offscreen arrows` (saved as `offscreen`): an enemy outside the view draws a small arrow on the screen edge in the direction to turn, with its distance; enemies behind you sit on the bottom edge on their side, and the nearest eight show. The aim page gains a `priority` segment (`crosshair`, `nearest`, `health`) in simple and advanced mode (saved as `aim_priority`): the pick also skips downed players when health reads and aims at the body point when a player has no head point. The crosshair preview draws the real sight (shape, colour, rgb speed, outline edge, shadow, opacity and breathe) in a panel under the simple visuals crosshair card and in the crosshair page header, over a bright band in the middle; a sight that does not fit scales down and the label reads `preview · scaled to fit`. Research in `docs/RESEARCH-R78.md`.

- **Auto-update 1.29.0**: the app checks the latest GitHub release at start, every ten minutes and when its window regains focus (six-hour cache), downloads the zip on its own, checks its SHA-256 against `SHA256SUMS.txt` and the GitHub asset digest, unpacks it, checks the new exe hash and runs `combat-wraith.exe --version` before staging it. A staged build installs on the next start with a hidden helper that keeps the old exe as `combat-wraith.exe.bak`, swaps the exe and data files, checks `--version` again and restores the backup when the new exe fails; `offsets.json` and `settings.json` are never touched. The update page has an `Install now and restart` button, and a version that fails to install is skipped for a day. Research in `docs/RESEARCH-R77.md`.

- **UI refresh**: the menu, the overlay and the replay page share one ink palette with paper text. The menu gains accent-filled selected cells and primary buttons, a W brand mark, a top accent strip, a 24 px page title, ring slider knobs, keycap footer binds and a rail bar that slides between pages. The overlay HUD, ESP boxes, health bars, aim FOV ring, radar and clip toast get dark edges and the same palette. The replay page gets a section nav, a skip link, grouped button rows, a sticky scrubber bar, sentence-case card heads and a back-to-top link; research in `docs/RESEARCH-R76.md`.

- **Crosshair opacity 1.28.0**: the shape card on the crosshair page (advanced mode) gains a tenth row, `opacity` (20..100 %, default 100). One slider scales the fill, the outline and the drop shadow together (`xhair::clampOpacity`, `xhair::opacityAlpha`), so the sight can sit quieter without changing its shape or colour; presets leave it alone. Rows are 28 px high so the ten-row card still ends at 620 px, above the footer hints. Saved as `crosshair_opacity`, carried by export/import and known to `--settings-check`; research in `docs/RESEARCH-R75.md`.

- **RGB speed in simple mode and same-frame hint 1.27.0**: the simple visuals crosshair card now cycles the hue speed too when `rgb` is pressed again (normal 6 s -> fast 3 s -> slow 12 s) and names it in the card hint (`rgb speed: fast (click rgb)`); fixed colours leave the speed alone and hide the hint. Both cards build the hint from the colour and speed the click of the same frame leaves armed, so the new state shows on the press frame; this also fixes the Linux `menu-clicks` check that failed on 1.26.0. `src/menu_test.cpp` adds 10 checks, including the RGB cell presses and hints in simple mode; rendering and settings are unchanged (`crosshair_rgb_speed`).

- **RGB speed 1.26.0**: with the `rgb` colour armed, pressing the `rgb` cell again cycles the hue cycle normal (6 s) -> fast (3 s) -> slow (12 s); the look card hint reads `rgb speed: fast (click rgb)`. Saved as `crosshair_rgb_speed` (`xhair::huePeriod`, `xhair::colorAt`).

- **Crosshair shadow 1.25.0**: a `shadow` switch in the shape card on the crosshair page (advanced mode) draws a soft dark copy of the sight 1.5 px down-right under the arms, the ring and the dot, two pixels wider per side than the outline and lighter than it (`xhair::shadowWidth`, `xhair::shadowShift`, `xhair::shadowSpread`, `xhair::shadowAlpha`). It sits under the outline so the crisp edge stays on top. Saved as `crosshair_shadow` (off by default), carried by export/import and known to `--settings-check`; presets leave it alone.

- **Outline edge 1.24.0**: an `outline px` slider in the shape card on the crosshair page (advanced mode), 1..6 px with default 2 (the old fixed width). The dark outline around the arms and the ring follows it (`xhair::outlineWidth(thickness, edge)`), junk values clamp to 1..6, and it is saved as `crosshair_edge` (carried by export/import and known to `--settings-check`).

- **Breathe crosshair 1.23.0**: a `breathe` switch in the shape card on the crosshair page (advanced mode). The arms breathe between 86% and 100% of their length once every 1.6 seconds (`xhair::breatheScale`, `xhair::breathed`); the gap and the centre dot keep their size. Saved as `crosshair_breathe` (off by default) and known to `--settings-check`.

- **RGB crosshair colour 1.22.0**: a seventh colour, `rgb`, in the colour segment on the crosshair page and the simple visuals card. Its hue turns once every 6 seconds (`xhair::colorAt`, `xhair::wheel`) while the fixed colours stay still; `crosshair_color` clamps to 0..6.

- **Crosshair presets 1.21.0**: the shape card on the crosshair page (advanced mode) gains a `preset` segment with four built-in looks: `classic` (white cross, 8 px arms, 4 px gap, dot and outline on), `precision` (white centre dot), `ring` (cyan circle with a dot) and `speed` (red cross, 14 px arms, no dot). One click sets style, length, gap, thickness, dot, outline and colour together; the pure table lives in `src/xhair.hpp` and saved settings keep working.

- **Crosshair overlay 1.20.0**: a custom crosshair drawn at the centre of the screen on top of the game, independent of the ESP switches. Four styles (`cross`, `dot`, `circle`, `T`), arm `length` 2..30 px, `gap` 0..20 px, `thickness` 1..6 px, a centre dot, a dark outline and six colours (`white`, `green`, `cyan`, `red`, `pink`, `yellow`). It sits on the foreground layer, above boxes and radar. The new `crosshair` page in advanced mode holds the on/off card and the shape card; simple mode keeps one crosshair card on the visuals page with the switch, the style and the colour. Saved as `crosshair`, `crosshair_style`, `crosshair_length`, `crosshair_gap`, `crosshair_thickness`, `crosshair_dot`, `crosshair_outline` and `crosshair_color`, carried by export/import and known to `--settings-check`. `--page` accepts 0..8, and `--shot-size 1920x1080` (or `1440x900`, `390x844`) renders any page at that size.
- **Standalone exe 1.19.1**: the default offsets are built into `combat-wraith.exe`, so the single-file download starts without `offsets.default.json` next to it (a lone exe used to print one line and close at once). Every launch writes `%LOCALAPPDATA%\combat-wraith\startup.log`; `--selftest` reports `embedded_offsets readable`.
- **Startup fix 1.19.0**: double-clicking `combat-wraith.exe` with no game running no longer flashes a console and closes. The console window of a double-click is hidden at once, a missing game opens the menu in a plain window instead of exiting, `--selftest` writes `%LOCALAPPDATA%\combat-wraith\selftest.log`, and an unhandled exception appends its code and address to `crash.log` there.
- Replay **first blood**: a card (`#first-blood`) names the earliest recorded down or wipe with its side, time and frame (`blue · 1 s`), and a `first blood` row in **Check my setup** (`#doctor-firstblood`). A trace with no downs reads `no downs` / `missing: no downs`.
- Replay **down pace**: a card (`#down-pace`) averages the time between recorded down and wipe events and names the fastest pair (`2 s avg · fastest 1 s`), with a `down pace` row in **Check my setup** (`#doctor-downpace`). A single down reads `1 down · no pair yet`.
- Updater **resumable download**: the asset download keeps a `.part` file and resumes with an HTTP `Range` request after a dropped connection or a short body, retries transient failures up to 4 times (429 and 5xx included), fails at once on 400/403/404/410, and only accepts the file when its SHA-256 matches the release `SHA256SUMS.txt` and the GitHub asset digest; a wrong hash drops the part and retries from zero once. The zip entries are checked against a short allowlist before unpacking, so `offsets.json`, `settings.json` and `../` paths are rejected.
- Replay **damage rhythm**: a card (`#damage-rhythm`) shows the hit rate between the first and the last recorded hit (`0.5 hits/s`), the busiest side, the average gap per side and the longest same-side gap, with a `damage rhythm` row in **Check my setup** (`#doctor-damagerhythm`). A single hit reads `1 hit · single` and a trace without hits reads `no hits`.
- Replay **time alive**: a card (`#time-alive`) adds the seconds each side had at least one living player over the recorded frames (`blue 3 s · red 3 s`), their share of recorded time, the wiped seconds per side, and a `time alive` row in **Check my setup** (`#doctor-timealive`). An interval counts for the side alive at its end frame.
- Replay **session stats**: a card (`#session-stats`) sums the whole trace — seconds, frames, hits, downs — and reads the K/D per side (`blue 2 · red 0.5`), counted as downs caused divided by downs suffered. A side that never went down reads `no deaths`; a trace without downs reads `no downs`. It sits after the hit streak card and is listed in **Check my setup** as `session stats` (`#doctor-session`).
- Overlay **binds page**: the `binds` page (advanced mode only) lists the four overlay keys saved in `settings.json` and the replay keys a viewer reaches for first (`Space`, `Left / Right`, `Home / End`, `E`, `M`, `H`); `?` in the replay opens the full key list. `--page` accepts 0..8.

- Replay **time to first hit**: a card (`#time-to-first-hit`) shows how long after the first recorded frame the first hit lands, which side lands it and how long the other side takes to answer, with a **Jump to** button (`#first-jump`) to that hit; it sits after the hit burst card and is listed in **Check my setup**.
- Overlay **simple / advanced mode**: the rail ends with a two-cell switch (`simple` is the default, saved as `ui_mode`). Simple lists only visuals, aimbot and config: the visuals page keeps `esp master`, `boxes`, `health bars` and `distance`; the aim page keeps `aimbot`, `fov`, `smooth x` and `aim toggle`; the config page keeps the keys, `dark theme`, `accent` and `save settings`. Advanced lists every page and every row, including presets, the trigger card, radar, patches, info, update, binds, crosshair and export/import. A page change fades and rises in 180 ms with `transform` and `opacity` only; a host with no clock (previews, tests, reduced motion) snaps to the end state.
- Overlay **update button only when newer**: the header button and the `what's new` changelog line appear only when a newer release truly exists; a staged build reads `update ready`. Up to date, checking or a failed check draw no button; the update page in advanced mode still offers `Check now` and `Open release page`.
- Replay **hit burst**: a card (`#hit-burst`) counts the most recorded hits inside any 5 s window (`4 hits in 5 s`), names the window start and the side split (`blue 2, red 2`) and has a **Jump to** button (`#burst-jump`) to the first hit of that window. It sits after the hit rhythm card and is listed in **Check my setup** as `hit burst` (`#doctor-burst`).
- Replay **hit rhythm**: a card (`#hit-rhythm`) reads the average time between consecutive recorded hits per side (`blue 1.5 s avg · red 2 s avg`) and the closest pair of hits on one side, with a **Jump to** button (`#rhythm-jump`); a side with one hit reads `blue 1 hit` and a trace without hits reads `no hits`.

- Replay **drill plan**: compiles the recorded replay metrics into up to four drills (`pre-aim first contact`, `close tracking`, `reset after a down`, `entry timing`), each with its duration, reason and **Jump to** button to the frame that produced it. It saves sensitivity (1-100) and FOV (60-120) locally under `cw-aim-profile`, shows the profile in the card head and **Check my setup**, and **copy plan** copies the plan (`plan copied · N drills`). A trace with no metric shows an empty state.
- Replay **movement** card: total recorded path length per side, average speed while counted and the fastest single step (`blue 1 moved 5 units in 0.5 s (10 units/s) at 0.5 s`) with a **Jump to** button for that frame; a step counts only when both frames hold the same number of players on that side and the matched slot is alive in both, and **Check my setup** reports the totals.
- Replay **top zone** card: the 16 by 16 grid over the recorded play area, weighted by the recorded time each living player spent in a cell, naming one cell per side with its seconds (`blue I1 1 s · red P16 1 s`; columns A to P, rows 1 to 16) and a `top zone` row in **Check my setup**.
- Replay **bookmark labels**: every bookmark chip has a `label` button with a 40-character inline editor (Enter/blur saves, Escape cancels, empty clears); the label shows on the chip, on the bookmark's event row, in the manifest and in the report's label column, and persists across reloads.
- Replay **down navigation**: `Prev down` and `Next down` buttons (or `,` and `.`) jump between recorded down and wipe frames, skipping hits, and disable at the ends.
- Replay **event search**: the `search` box filters the event list by text on top of the type filters (time, kind, label), `/` focuses it, `Escape` or `clear` empties it, the count reads `shown of total` and an empty result explains `no events match "<query>"`.
- Replay **copy shown**: the `copy shown` button copies only the visible event rows (time, kind, label) to the clipboard with a textarea fallback, stays disabled when no row shows and reports `events copied · N event(s)`.
- Overlay **aim toggle**: the `aim toggle` row on the aim page makes the aim key an on/off switch instead of hold-to-aim; saved as `aim_toggle`, carried by export/import and known to `--settings-check`.
- Replay **longest quiet gap** card: the longest span between the trace's first frame, the recorded hits and downs and its last frame that holds no hit or down, with the window in the note and a **Jump to** button; a trace without events calls the whole trace quiet and **Check my setup** reports the row.
- Replay **snapshot export**: the `snapshot` button (or `P`) downloads `combat-wraith-replay-<frames>-frames-frame-<n>.png`, the current stage as a PNG, and `#snapshot-status` confirms the save.
- Overlay **toggle key** (`overlay key` on the config page, default `F8`): hides the ESP boxes, the radar, the HUD and the test targets without closing the overlay; press it again to bring them back. It is bindable, clamped to 1..255, saved as `overlay_key`, carried by export/import and named in the shared-key report of `--settings-check`.
- Replay **worst streak** card: the longest run of consecutive recorded downs or wipes by one side without a down by the other side in between, with the side, count, time window, start frame and a **Jump to** button; a trace without downs explains itself and **Check my setup** reports the row.
- Replay **biggest drop** card: the largest recorded health loss of one player between two consecutive frames, named by side and recorded slot (`blue 2 -90 hp`) with the window in the note and a **Jump to** button for that frame; **Check my setup** reports the same row.
- Overlay **accent picker**: `carbon` (default), `amber`, `lime`, `sky`, `rose` or `rgb`, applied to the ImGui overlay and the menu.
- **Per-axis aim smoothing** (`smooth x`, `smooth y`), **box style** (`full` / `corners`) and **box fill** on the visuals page.
- **Export config** and **import config** on the config page (`settings.export.json` beside the exe; corrupt or missing files are refused with a reason).
- Replay **HTML report**: the `report` button (or `R`) downloads `combat-wraith-replay-<frames>-frames-report.html`, a standalone dark report with frames, duration, event and bookmark counts, health lost and downs per side, the event list, saved bookmarks and the trace limits; a flat layout that fits 360 px.
- Replay **death recap**: every recorded down or wipe is a row under the damage section with its time, the side that went down, the health each side lost in the five seconds before it and a **jump** button for that frame; the card caps at 64 rows and **Check my setup** reports the last window.
- Replay **themes panel**: the `themes` button opens accents `carbon`, `amber`, `lime`, `sky`, `rose` and `rgb`; a named accent sets a static edge and ink colour, `rgb` keeps the animated hue, the choice survives a reload and Escape, the close button or the backdrop closes the panel.
- Replay **side scoreboard**: hits taken, damage dealt, downs and k/d per side from the recorded frames.
- Replay **Share frame**: copies a link to the current second; pressing `S` does the same.
- Replay **event stepping and speed**: Prev event / Next event (or `[` and `]`) jump between the recorded hits and downs, the speed select plays at 0.5x, 1x, 2x or 4x, and the RGB toggle (or `C`) animates the accent hue.
- Replay **bookmarks and keys**: the `bookmark` button (or `B`) saves or removes the current frame, saved frames show as chips that jump or remove on click, and the list survives a reload. The `keys` button (or `?`) opens the full key list.
- Replay **event list**: every recorded hit and down is a row under the timeline, and saved bookmarks join as `bookmark` rows; a row jumps to that frame, five filters with live counts (`all`, `hits`, `downs`, `bookmarks`, `other`) narrow the list (`E` cycles them), empty results explain themselves, and the chosen filter survives a reload. **Check my setup** shows how many rows are listed and shown.
- Replay **movement trails**: the `trails` button (or `T`) draws each player's path from the first frame to the current one, one colour per side, and the stage reports how many trail points it drew. The button takes the RGB accent hue while trails are on.
- Replay **manifest export**: the `export` button (or `X`) downloads `combat-wraith-replay-<frames>-frames.json` with the app version, frame count, duration, current frame, bookmarks and events, and the bar reports `manifest saved · N bookmarks`.
- Replay **loop and remembered speed**: the `loop` button (or `L`) wraps playback from the last frame back to the first instead of stopping, the speed select (0.5x, 1x, 2x, 4x) and the loop switch are remembered across reloads, and both buttons take the RGB accent hue when active.
- Replay **damage heatmap**: the `heatmap` button (or `H`) overlays a flat 16x16 grid weighted by recorded health drops and downs, with `data-heat`, `data-heat-cells` and `data-heat-downs` and a status line; no player ids are invented.
- Replay **closest fight**: a card in the space section names the smallest recorded distance between a living blue and a living red player, the second it happened and the two players (`blue 2`, `red 1`), with a **Jump to** button for that frame and a `closest fight` row in **Check my setup**.
- Replay **CSV export**: the `csv` button (or `V`) downloads `combat-wraith-replay-<frames>-frames.csv` with one row per recorded player per frame (`frame,time_s,player,team,slot,x,z,hp`), and the bar reports `csv saved · N rows`.
- Replay **player roster**: a table under the controls lists the recorded players in the current frame (`blue 1`, `blue 2`, `red 1` ...) with their recorded health and the distance to the nearest living enemy, follows the scrubber and playback, and **Check my setup** reports the row count for the current frame.

## Build

`docs/BUILD.md` has the prerequisites, the Windows overlay build and the Linux/macOS portable build, the test gates and the docs renders.

## Install

Unzip the release and double-click `combat-wraith.exe`. The first launch copies `offsets.default.json` to `offsets.json` next to the executable. If the game is not running yet, the menu opens in a plain window instead of closing, and the console window of a double-click is hidden at once. The app updates itself from GitHub releases: it checks, downloads, verifies the hashes and installs the new build on the next start, or right away from the update page. No manual download or copy is needed. `--selftest` checks the install (offsets, settings, write access) and writes `%LOCALAPPDATA%\combat-wraith\selftest.log`; an unhandled crash appends the code and address to `crash.log` in the same folder.
The builds are unsigned, so Windows may warn. From a checkout, Visual Studio with the C++ desktop workload builds it:

```bat
build.bat
```

The executable lands at `build\combat-wraith.exe`.

Or with CMake:

```bat
cmake -B build -A x64
cmake --build build --config Release
```

## Use

Open the menu with `INSERT`. Aim and trigger only fire while the menu is closed. Press the overlay key (default `F8`) to hide or show the whole overlay draw while it stays attached. Settings save on exit and from the Config tab.
The menu has an update page. It reads the public release feed once with a six-hour cache, shows the first two bullets of the release body as a short changelog and downloads a newer zip on its own. The zip is checked against `SHA256SUMS.txt` and the GitHub asset digest (resuming a partial `.part` with `Range` and retrying transient failures up to 4 times), unpacked, and the new exe must match its hash and report the new version with `--version`. A staged build installs on the next start; the hidden helper keeps `combat-wraith.exe.bak`, swaps the exe and data files, and rolls back when the new exe fails. The update page also has `Install now and restart`. `--check-updates` prints the same answer and exits 0, 1 or 2. `--settings-check` prints the saved values, the four keys and every clamped field, and exits 0 on a clean file (6 for a shared key, 7 for an unknown key).
The replay reads a recorded trace and needs no game:

```bat
combat-wraith.exe --replay trace.json --out replay.html
```

The page draws a top-down map, health bars, a timeline, an event list, a per-frame player roster, a scrubber, a death recap, a biggest drop card, a worst streak card, a longest quiet gap card, a movement card, a top zone card and a comeback card. Keys: Left and Right step one frame, Home and End jump to the ends, `[` and `]` jump between events, Space plays or pauses, L toggles loop playback, E cycles the event filter (all, hits, downs, bookmarks, other), M shows map cells, C toggles the RGB accent, S copies a link to this frame, B saves or removes a bookmark, T shows movement trails, X downloads a replay manifest, `V` downloads the roster as CSV, `R` downloads an HTML report, `P` downloads this frame as a PNG, `?` opens the key list and Escape closes it. The themes button opens the accent panel and its choice is remembered. The dark theme opens with the RGB accent on and the hue animation pauses under reduced motion. It fits 360 px. Full-page renders at 1920x1080, 1366x768, 1280x800 and 1024x768 live in `docs/renders/` and come from `node tools/render_pages.js`.

## Features

- ESP boxes with health, distance, a team filter and a radar.
- A custom crosshair overlay with four shapes, six colours plus an RGB wheel (three speeds), length, gap, thickness, centre dot, outline px, shadow, breathe and opacity.
- Aim and trigger with presets, bindable keys, a menu key, an overlay toggle key, an aim key toggle mode and a saved config. The `angle write` aim method writes the yaw and pitch chains named by `write_yaw_chain` and `write_pitch_chain` in `offsets.json`; while either chain is empty it falls back to mouse movement and the aim card reads `needs write chains`.
- A patch table read from `patches` in `offsets.json`: a patch applies only after its signature matches exactly once and its original bytes still match. The shipped `offsets.json` carries an empty list because the four 2024-dump signatures no longer resolve on the current build; add your own entries there.
- A closest-enemy HUD line.
- A replay page with cards for damage, lead, half health, time in lead, longest lead, comebacks, death recap, biggest drop, worst streak, longest quiet gap, event stepping, playback speed, a filtered event list, a per-frame player roster, loop playback, bookmarks, movement trails, a JSON manifest export, a CSV roster export, a PNG snapshot export, a closest-fight card, a movement card, a top zone card, a themes panel, a key list and an animated RGB accent.
- A setup check that names the trace, the release and the last error.
- A portable headless CLI (`combat-wraith-cli`) that builds on Windows, Linux and macOS and turns a saved trace into the replay page with no overlay or GPU.

## Flags

`--help`, `--version`, `--verify`, `--dump`, `--dump-classes`, `--prepare`, `--calibrate`, `--scan-patches`, `--trace`, `--replay`, `--replay-summary`, `--out`, `--wait`, `--write`, `--menu`, `--preview`, `--test-overlay`, `--capturable`, `--solid`, `--shot`, `--page`, `--shot-size`, `--check-updates`, `--selftest`, `--settings-check`, `--settings-file`.

`--shot menu.png` renders the menu without the game. `--preview` opens it in a plain window and `--test-overlay` draws over a test screen. `--settings-check` prints the saved settings and names every value the loader clamped or ignored.

## Usage notice

This tool can get the account banned and may carry legal exposure. Use it only on an account you own and control, and only where the rules allow it.
It does not bypass the anti-cheat and does not promise that an account avoids a ban. The overlay runs on Windows only; the portable CLI and the replay builder build on Linux and macOS.
Close the overlay and delete the folder to remove it; there is no installer, service or registry entry.
