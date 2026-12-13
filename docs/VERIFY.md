# Check Combat Wraith

The current version is `1.2.41`. These steps use a saved trace, so they need no
game and no account.

## Open

1. Make a saved trace with `combat-wraith.exe --trace trace.json`.
2. Make the replay with `combat-wraith.exe --replay trace.json --out replay.html`.
3. Open `replay.html` in the browser.
4. Click **Check my setup**. Then press Left, Right, Home and End on the focused stage. Space must play or pause the replay.
5. Open **Map control data** and compare its last row with the share above the chart.
6. Click **Map cells**. The stage shows a 16 by 16 grid and the bar prints `blue N · red M cells`. Press M on the focused stage to turn it off and on.

## See these numbers

- `installed version`: `1.2.41`.
- `newer release`: `up to date`, or a newer tag.
- `browser`: `this page is open`.
- `account or trace`: `trace loaded, no account needed`.
- `data`: the number of frames and the capture time.
- `alive chart`: `ready: N changes`, or what is missing.
- `last error`: `none`.
- `team spread`: one blue number and one red number, in units.
- `team pressure`: one blue number and one red number, in units. Lower means closer to the enemy.
- `damage lead`: one signed number in hp. A blue plus means blue leads; a red plus means red leads. The peak is on the same line. `No damage in this trace.` means there were no health drops.
- `map control`: one blue share and one red share. The two shares add to 100 percent. The table repeats the value for each sampled second.
- `map cells`: a blue count, a red count and a live total for the current frame. Tied cells are not counted, so the two counts can be less than 256.

The team spread chart shows the average distance between living teammates. A low line means the team holds together. A high line means the team is split.

The damage lead chart shows the running difference between blue and red damage. Read it with the damage share and the team health chart: the lead says who is ahead, the health chart says how much room is left.

## Alive chart

1. Find the **alive players** card under **team health**.
2. The head shows the first and last count, for example `blue 2 → 1 · red 1`. A team with no change shows one number, for example `red 1`.
3. A dashed red line marks each down. A step down in the blue or red line shows the same moment.
4. Open **Alive count data**. The table must start at the first shared frame and end at the last change. The blue and red values must match the lines above.
5. The note must say `Living players in each recorded frame. A dashed line marks a down.` A trace with more than 64 changes adds `Showing 64 of N changes.`
6. A trace with no frames says `No frames in this trace.` A trace with only one team says `Both teams need one living player in one frame.`
7. **Check my setup** must show `ready: N changes` for the same trace.

The chart counts a player as living when the recorded health is above zero. It does not infer a respawn and it does not name an attacker.

## Timeline marks

A mark at the last second must stay fully inside the timeline bar. The bar uses `clamp(6px, N%, calc(100% - 6px))` so the first and last marks are not cut in half.

## If a number is missing

- `missing: this trace has no frames`: record a new trace. The saved file is empty.
- `check failed`: the public release check did not answer. The cause is on the same screen.
- `not checked`: click **Check my setup** again.
- `last error` is not `none`: read the cause below it. The page does not change or send the trace.

## One real-account step

Record one real match with `combat-wraith.exe --trace trace.json`, then open its replay and send the trace to Edward. The doctor needs no account and writes nothing.

## Release check

The page asks the public GitHub release API for the latest tag. It does not log in and does not send the trace.

## What this round tested

- The replay test built with g++ 13.3.0. `ctest` was not installed on this host, so the native test binary ran directly.
- `combat-wraith-replay-test`: 114 checks, including the new alive chart, its table, the down line and the doctor row.
- `tools/replay_browser_test.js` in Chromium 1259 at 1440x900 and 390x844. The page used a mock release response (`v99.0.0` and a 404), so no real network call was made.
- `tools/check_english.py`, `tools/check_ui_style.py`, `tools/check_action_pins.py`, `tools/check_workflow_hygiene.py` and `tools/check_readme_truth.py` against a help CLI built at 1.2.41. The menu test binary also passed.
- The speed result: 20,000 frames with 8 players per frame, best of three runs, 1044 ms after the change and 1290 ms before it.
- The two README screenshots were captured from the test page at 1440x900 and 390x844.

## What this round did not test

- The Windows `.exe` was not run. This machine is Linux, and the release build runs on the Windows workflow.
- No real Combat Master match or real game trace was recorded. The tests use generated traces.
- The real GitHub release call from the page was not made. The browser test replaces `fetch`.
- Windows SmartScreen, the overlay window and the aim path were not touched or tested.
