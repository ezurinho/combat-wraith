# Check Combat Wraith

## Open

1. Make a saved trace with `combat-wraith.exe --trace trace.json`.
2. Make the replay with `combat-wraith.exe --replay trace.json --out replay.html`.
3. Open `replay.html` in the browser.
4. Click **Check my setup**. Then press Left, Right, Home and End on the focused stage. Space must play or pause the replay.
5. Open **Map control data** and compare its last row with the share above the chart.
6. Click **Map cells**. The stage shows a 16 by 16 grid and the bar prints `blue N · red M cells`. Press M on the focused stage to turn it off and on.

## See these numbers

- `installed version`: `1.2.40`.
- `newer release`: `up to date`, or a newer tag.
- `browser`: `this page is open`.
- `account or trace`: `trace loaded, no account needed`.
- `data`: the number of frames and the capture time.
- `last error`: `none`.
- `team spread`: one blue number and one red number, in units.
- `team pressure`: one blue number and one red number, in units. Lower means closer to the enemy.
- `damage lead`: one signed number in hp. A blue plus means blue leads; a red plus means red leads. The peak is on the same line. `No damage in this trace.` means there were no health drops.
- `map control`: one blue share and one red share. The two shares add to 100 percent. The table repeats the value for each sampled second.
- `map cells`: a blue count, a red count and a live total for the current frame. Tied cells are not counted, so the two counts can be less than 256.

The team spread chart shows the average distance between living teammates. A low line means the team holds together. A high line means the team is split.

The damage lead chart shows the running difference between blue and red damage. Read it with the damage share and the team health chart: the lead says who is ahead, the health chart says how much room is left.

## If a number is missing

- `missing: this trace has no frames`: record a new trace. The saved file is empty.
- `check failed`: the public release check did not answer. The cause is on the same screen.
- `not checked`: click **Check my setup** again.
- `last error` is not `none`: read the cause below it. The page does not change or send the trace.

## One real-account step

Record one real match with `combat-wraith.exe --trace trace.json`, then open its replay and send the trace to Edward. The doctor needs no account and writes nothing.

## Release check

The page asks the public GitHub release API for the latest tag. It does not log in and does not send the trace.
