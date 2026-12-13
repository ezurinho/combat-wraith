## 1.2.36 - 2026-12-13

- `npm run test:replay` rebuilds a stale replay test with the real version and falls back to an installed Chrome or Edge when Playwright's browser is missing, so the browser check runs headless on a normal Windows machine.

- `--replay` refuses an output path that is the trace it reads, so the page cannot replace its own source and lose the only copy.
- `--settings-check --settings-file <path>` reads a backup or the `settings.json.invalid` copy without moving it over the live file first.
- `--replay-summary` names a recorded `error` field, so a trace cut short by a lost overlay does not look like a quiet match.
- `--replay-summary` measures the span the trace covers rather than printing its last timestamp as the length, and names how many frames have no players.

- `--settings-check` names a `settings` block that is not an object instead of calling the file clean, and names every key this build does not read (a typo such as `radar_sise`). It exits 7 for an unknown key.
- Read a whole number stored as a float (`"trigger_delay_ms": 120.0`) instead of ignoring it. JSON does not tell 120 from 120.0, and the loader used to keep the old value and call the file clean.
- `--replay` prints the frame summary after it writes the page, so a wrong or empty trace is visible before the browser opens.
- `--replay-summary` measures the largest gap between frames in time order and names the time where it ends, so an out-of-order trace reports the real stall.
- `--settings-check` names a value skipped for the wrong type (`radar_size: ignored (string)`) instead of calling the file clean, and prints the three bound keys in hex.
- The HUD names the real number of patches in `offsets.json` (`patches 2/3`), not a fixed `/4`.
- `--settings-check` names the preset the saved sliders match, or `custom`.
- Clamp every saved setting to the range the menu offers. A hand-edited `radar_size` of -100 used to draw the radar off screen, and a `menu_key` of 999 made the menu impossible to open.
- Add `--settings-check`: it prints the stored settings and names each value that was clamped, without opening the game. It also names two actions that share a key and exits 6.
- Skip a target with an infinite distance from a corrupt read, so the HUD cannot print `closest inf m`.

- Read the replay fields by type. A hand-edited trace with a string where a number belongs now loses that field, not the whole page.
- Show the lowest health each team reached, with the time. It reads the same health samples as the team chart.
- Add a **Check my setup** panel to the replay. It shows the installed version, the public latest release, the browser, the loaded trace, the missing data and the last error with its cause. It needs no account and writes nothing.
- Show team spread: the average distance between living teammates, one flat line per team. The C++ and browser tests check both numbers and the empty state.
- Add `docs/VERIFY.md`.

## 1.2.35 - 2026-12-12

- Show the time each team spent with a man advantage. It reads the alive count in each shared frame. A trace with no shared frames says so.
- A real browser test checks the seconds and both teams.

## 1.2.34 - 2026-12-12

- The replay shows the first hit time for each team. It reads the first health
  drop. A team without damage says `none`.
- A real browser test checks the value and the empty state.

## 1.2.33 - 2026-12-12

- The replay shows the first down time for each team. It reads the first
  recorded down or wipe event. A team without a down says `none`.
- A real browser test checks the value, the empty state and the 390 px layout.

## 1.2.32 - 2026-12-12

- The replay shows damage dealt against damage taken for both teams. Two flat
  bars per team share one scale, so the larger number is visible at a glance.
  A real browser test checks the values, the chart and the 390 px layout.

## 1.2.31 - 2026-12-12

- The replay shows team health over time as two flat lines. Each team is a
  share of its opening health, and the final percentages sit above the chart.
  A real browser test checks the line count, the final values and the 390 px
  layout. An empty trace gets a clear empty state instead of a crash.

## 1.2.30 - 2026-12-12

- The replay shows the damage each team dealt as two flat bars. Each bar has
  the exact hp and its share, and a trace without damage says so. A real
  browser test checks the numbers and the 390 px layout.

## 1.2.29 - 2026-12-12

- The replay shows damage per second as a flat histogram below the timeline.
  The peak is written in hp/s. A real browser test checks the strip and the 390
  px layout.
- The replay browser test now runs on Linux. With no binary argument it builds
  the same C++ replay test with g++ and drives it in Chromium, so the check no
  longer waits for a Windows .exe.

## 1.2.28 - 2026-12-12

- The replay timeline marks health drops and player downs. Each mark names the
  side and the time, and a click jumps to that frame. A test checks the hit and
  down cases and the empty trace.

## 1.2.27 - 2026-12-12

- The HUD shows the closest enemy, its distance and its health. It follows the
  team filter and the maximum distance of the ESP. A test covers the pick and
  the text for a known, unknown and empty target.

## 1.2.26 - 2026-12-11

- Add previous and next frame buttons and a visible frame counter to the
  replay page. A test checks both buttons and the counter.

# Changelog

## 1.2.24 - 2026-12-11

- The replay page escapes the captured text. A trace cannot close the
  paragraph or add a script. The test uses a real injection string.

## 1.2.23 - 2026-12-11

- `--replay <trace> --out <html>` writes a flat fight page from a real trace.
  It shows recorded positions, teams and health, with play, pause and scrub.

## 1.2.22 - 2026-12-11

- A malformed byte-pattern token now rejects the whole pattern. Before, the
  parser kept the valid prefix, so a patch with a typo could change the wrong
  bytes. The test `combat-wraith-pattern-test` covers a bad first token, a bad
  tail, an odd token and the existing `?` / `??` wildcards.

## 1.2.21 - 2026-12-11

- The real overlay uses the same fit as the preview. At 390 px the whole menu
  stays inside the frame; the old renderer still drew it at -91 px.
- `--width` and `--height` set the menu render size.
- The README shows the real desktop and narrow menu screenshots.

## 1.2.19 - 2026-12-11

- A 390 px window shows the whole menu. The 572 px menu is scaled down instead of cut at both sides.

## 1.2.17 - 2026-12-11

- Show the maker line in the panel and in `--help`.
- Publish the product executable only.

## 1.2.16 - 2026-12-11

- A click on the line between two menu rows changed only one row. The line was
  inside both rows, so one click could flip two settings or two patches.
- The Method row on the aim page is one click area. Only the 24 px combo used
  to answer, so a click on the label did nothing. Menu clicks now convert the
  window point back to list space, so a 150% window hits the row it shows.
- The menu cards are flatter, the selected rail row is quieter and a whole
  toggle row is clickable.
- The patch page shows a real applied/total bar, and the header names the game
  state with an ASCII separator.

## 1.2.15 - 2026-12-09

- `--page` accepts only a whole number from 0 to 5. `--page abc` used to be
  read as page 0 and wrote a valid-looking screenshot of the wrong page.
- A shot that cannot be written now says the folder is missing or the path is a
  directory, instead of only repeating the path.


## 1.2.14 - 2026-12-09

- The README truth check now runs the built exe with `--help` and `--version`,
  then compares every flag, command and release version. Linux runs the same
  parser through the help CLI, and the Windows smoke runs the released exe.
- The first run found 11 accepted flags missing from the README and two flags
  from `cmake` that are not part of the executable.


## 1.2.13 - 2026-12-09

- `SHA256SUMS.txt` covers every published asset, including the licence and the
  release notes. The Windows smoke verifies the downloaded exe and offsets file
  before it runs them.


## 1.2.12 - 2026-12-09

- The Info page shows the live aim target instead of a placeholder.
- The Windows smoke downloads the released exe and drives `--test-overlay`.


## 1.2.11 - 2026-12-09

- `--preview` opens the menu in a plain window with no game process. It is the
  same overlay window and menu, so users can inspect the UI and the Windows
  smoke job can capture it.


## 1.2.10 - 2026-12-09

- The PNG preview now rasterizes the plain draw list itself with the embedded
  Poppins bytes. It creates no ImGui context and links no ImGui code, so the
  list really has two independent backends.
- Smoothing and pixel radius show whole numbers.
- Linux CI builds and runs both the shot check and the click test.


## 1.2.9 - 2026-12-09

- The menu is a plain draw list of rectangles, lines, circles and text. The
  overlay replays it into ImGui and the PNG preview rasterizes it, so no menu
  code includes ImGui, Windows or D3D11.
- A click test drives the close button, the page rail and the quit button
  without a window.
- The limits note no longer runs under its slider.

