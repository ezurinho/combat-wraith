# Round 62: per-frame player roster (1.2.52)

## What shipped

- The replay page has a **player roster** card under the controls. It lists
  every recorded player in the current frame, numbered per side in recorded
  order (`blue 1`, `blue 2`, `red 1` ...), with the recorded health value and
  the distance to the nearest living enemy.
- The card exposes `data-rows`, `data-blue` and `data-red` on the section and
  `data-team`, `data-slot`, `data-hp` and `data-nearest` on each row. A player
  that is down (health at or below 0.01) and a side with no living enemy report
  `none` instead of a number. A frame with no players shows
  `no players in this frame`.
- `paintRoster(f)` runs from `draw()`, the same path as the bookmark button and
  the event list, so the roster follows the scrubber, the arrow keys and
  playback without a second update path.
- **Check my setup** gains a `roster` row with the row count and the current
  frame number.
- `src/replay_test.cpp` adds 10 checks (portable suite: 283 checks) for the
  markup, the counters, the nearest-enemy attribute, the empty row, the doctor
  row and the flat style. `tools/replay_browser_test.js` reads the roster in
  Chromium at frame 1, steps to frame 2, jumps to the last frame where a player
  is down and checks the card stays inside the viewport.
- `docs/renders/replay-1920x1080.png` and `docs/renders/replay-1366x768.png`
  regenerated from the new page with `node tools/render_pages.js`.

## Limits

- The trace carries no player ids, so a row is a side plus the recorded order
  of that player in the frame. A trace that reorders players between frames can
  make `blue 1` and `blue 2` swap; the note on the card says so.
- Health is shown as the recorded value, not a percentage of an opening total,
  because the trace does not label the health scale.
