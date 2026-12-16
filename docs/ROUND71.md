# Round 71: movement card and top zone card (1.2.61)

## Sources and gap

- Flashback (<https://flashback.gg/analytics>) lists player analytics beyond
  the scoreboard: the routes a player opens and the zones they own, per round.
- RoundIQ (<https://roundiq.gg/>) replays every round on a 2D map so a coach
  can follow how players move through the space, not only where they end up.
- getreplay.gg (<https://getreplay.gg/en/analyze>) pairs a 2D replay with
  position heatmaps and an event timeline.

The replay already charted team spread, team pressure, map control and the
damage heatmap, and it listed the players in the current frame. It had no
number for how far each side actually moved, no fastest-step moment to jump
to, and no named grid cell for where a side spent its recorded time.

Missing this round: a movement metric with a jump target, and a named top zone
per side on the same 16 by 16 grid the map cells already use.

## What ships

- **Movement card** (`#movement`, space section): total recorded path length
  per side (`data-blue`, `data-red`), average speed while counted
  (`data-blue-speed`, `data-red-speed`) and the fastest single step
  (`data-distance`, `data-side`, `data-slot`, `data-time`, `data-frame`) with a
  **Jump to** button (`#move-jump`) for its frame. The head reads
  `blue 5 · red 2 units`; the note writes the fastest step
  (`Fastest step: blue 1 moved 5 units in 0.5 s (10 units/s) at 0.5 s.`) and
  both averages. Static traces say `No player moved between recorded frames.`;
  a trace with one side per frame says `No side kept the same living players
  across two frames.`; fewer than two frames says `Fewer than two frames in
  this trace.`. **Check my setup** gains a `movement` row.
- **Top zone card** (`#hot-zone`, space section): the same 16 by 16 grid and
  bounds the map cells use, weighted by the recorded time each living player
  spent inside a cell. Each side's busiest cell is named by column letter and
  row number with its seconds (`blue I1 1 s · red P16 1 s`; columns A to P,
  rows 1 to 16) through `data-blue-zone`, `data-blue-seconds`,
  `data-red-zone`, `data-red-seconds` and `data-grid="16"`. A trace with no
  player time reads `no zones`; **Check my setup** gains a `top zone` row.
- `tools/render_pages.js` renders one more size, `docs/renders/replay-1024x768.png`,
  beside the 1920x1080, 1366x768 and 1280x800 renders.

## Rules the numbers follow

- Players are matched by side and recorded order, the same rule the roster,
  heatmap and biggest drop use. A movement step counts only when both frames
  hold the same number of players on that side and the matched slot is alive
  in both, so a join, a death or a reorder cannot read as a teleport. The sum
  is therefore a lower bound on the real path.
- A grid cell takes only the recorded time of living players inside it. It is
  position data, not an objective claim, and the note says the grid bounds.

## Tests and limits

- Portable C++ suite: 422 checks (`src/replay_test.cpp`), 17 new, using a
  four-frame walking fixture (blue 5 units along x, red 2 units along z, then
  both hold still) plus the static and empty states from the existing traces.
- Headless Chromium (`tools/replay_browser_test.js`) opens the new
  `--write-move-html` fixture, reads both cards, presses `#move-jump`, checks
  the setup rows and fits both cards at 360 px.
- Renders regenerated at 1920x1080, 1366x768, 1280x800 and 1024x768; every
  size reports no sideways scroll and no element leaving the viewport.
- The movement card reads recorded frames only; a trace with players missing
  between frames under-counts by design. The zone card does not name players
  and does not know objectives. No live Combat Master capture was used on this
  host.
