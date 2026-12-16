# Round 63: closest fight card and CSV export (1.2.53)

## What shipped

- The replay page has a **closest fight** card in the space section. It walks
  every recorded frame and every living blue and red pair, keeps the smallest
  distance, and names the distance, the second and both players (`blue 2`,
  `red 1`). The card carries `data-distance`, `data-time`, `data-frame`,
  `data-blue-slot` and `data-red-slot`, and a **Jump to** button sets the
  scrubber to that frame. A trace without an opposing living pair shows
  `no shared fight` and the attributes stay `-1`.
- **Check my setup** gains a `closest fight` row with the same numbers and the
  same empty state.
- A player is living when the recorded health is unknown (below 0) or above
  0.01, the same rule the roster uses. Both loops are capped at 64 players per
  frame, so a corrupted trace cannot stall the builder.
- The replay has a **CSV export**: the `csv` button, or `V`, downloads
  `combat-wraith-replay-<frames>-frames.csv` with the header
  `frame,time_s,player,team,slot,x,z,hp` and one row per recorded player per
  frame. Cells that hold a comma, a quote or a newline are quoted and their
  quotes doubled. The bar reports `csv saved · N rows`.
- `src/replay_test.cpp` adds 16 checks (portable suite: 299 checks) for the
  card, its jump button, the empty states, the doctor row, the CSV header, the
  export status, the `V` key and the keys card. `tools/replay_browser_test.js`
  reads the card in Chromium, presses its jump button, downloads the CSV with
  both the button and `V`, compares the header and two rows, and checks the
  new key card entry.
- `docs/renders/replay-1920x1080.png` and `docs/renders/replay-1366x768.png`
  regenerated from the new page with `node tools/render_pages.js`.

## Limits

- The trace carries no player ids, so the pair is named by side plus recorded
  order in that frame, the same numbering the roster uses.
- Distance is the straight-line distance between the recorded head or body
  points in the X/Z plane. The trace has no line of sight, so the card does
  not claim that the two players could see each other.
