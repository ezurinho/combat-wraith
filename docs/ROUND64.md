# Round 64: damage heatmap (1.2.54)

## Sources and gap

Compared replay analyzers and trackers: cs2d (heatmaps for deaths, presence and
utility; clickable moments), CS2 Demo Analysis Tool (kill/death/damage heatmaps
with 2D replay) and Warcraft III replay analyzers (APM and match timeline).
Brawl Stars trackers (BrawlVision, BrawlScope) chart trophies and win rate rather
than a recorded trace. The repo's replay already had movement trails, map cells
(position proxy), roster, closest fight, CSV and manifest export, but no spatial
view of where health was lost. The heatmap fills that gap without claiming
line-of-sight or objective data the trace does not carry.

## What ships

- `heatmap` button in the replay bar and `H` key toggle it. The button starts
  `aria-pressed="false"`; the stage exposes `data-heat`, `data-heat-cells` and
  `data-heat-downs`; `#heat-status` is announced and reads
  `heatmap · 5 hits on 2 cells · 1 down` on the fixture trace, or
  `heatmap · no damage recorded` when the trace has no health drop.
- Weight per cell: recorded health drop / 100, plus 2 for a lethal drop (down).
  Samples are matched between consecutive frames by side and recorded order.
  The cell is filled flat, blue when blue took more damage and red when red did;
  alpha scales from 0.14 to 0.64 by the busiest cell. No gradient, no shadow.
- The active button takes the RGB accent hue; the key list and shortcuts line
  include `H`; the key list now has 16 entries.

## Tests

- `src/replay_test.cpp`: 10 new checks (button, status, toggle handler, `H`
  handler, key list, shortcuts, RGB pressed rule, flat fill, no shadow or
  gradient, status wording), portable suite 309 checks.
- `tools/replay_browser_test.js`: opens the generated page in headless Chromium,
  checks the off state, clicks the button, reads the three data attributes and
  the status, compares the canvas data URL before/after, toggles with `H` twice,
  and checks the 16-row key list.
- `ctest` on Windows and the Ubuntu `portable build` workflow run the same
  portable targets; the workflow also opens the CLI-generated replay page.

## Limits

- The trace has no player ids or damage source. The heatmap shows where a
  player's health dropped in recorded space, not who shot or from where.
- Positions are snapped to a 16x16 grid over the padded trace bounds, so small
  moves inside one cell merge. The grid is a summary, not a hit marker.
