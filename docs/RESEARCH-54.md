# Round 54 research

Date: 2026-12-14

## Sources

1. W3C, Web Content Accessibility Guidelines (WCAG) 2.2.
   https://www.w3.org/TR/WCAG22/
   The page sets the contrast, focus and resize rules. I used it to keep the
   flat colors readable and to give every control a visible focus ring.

2. U.S. Web Design System, Data visualizations.
   https://designsystem.digital.gov/components/data-visualizations
   It says a chart needs a text summary and, for screen readers, a data table.
   I used it for the health control strip summary and its `aria-label`.

3. Turas Design System, Dashboard layout.
   https://www.turasdesignsystem.nhs.scot/design/data-visualisation/data-dashboards/dashboard-layout
   It asks for a clear hierarchy, summary before detail, related groups and a
   narrow layout that keeps labels readable. I used it for the numbered
   sections and the 360 px check.

4. LHM.gg, How to Design a CS2 Tournament HUD for Esports Broadcasts.
   https://lhm.gg/blog/how-to-design-cs2-tournament-hud
   It says score, timer and alive count must be readable in less than a second,
   and that a HUD must work at small sizes. I used it to keep the new strip
   short and the labels plain.

## Three ideas

### 1. A health control strip

The replay had team health and alive charts. Neither answers "who held the
fight?" in one look. A strip with one segment per second is shorter than a
chart and reads like a score bar. It uses the recorded health, so it needs no
new game read. It is a health signal, not an objective claim.

Built in `src/replay.cpp` and tested in `src/replay_test.cpp` and
`tools/replay_browser_test.js`.

### 2. Numbered sections and a flat summary

The page was a long list of cards with the same weight. Numbered section heads
split it into fight flow, space and damage. The four summary cells now share
one flat surface, and the type scale is 15 px with a 28 px title. A reader can
find the main number before the detail.

Built in the page style block in `src/replay.cpp`.

### 3. A 360 px check and a retry state

Most replay pages were checked at 390 px. A 360 px view is the small phone
case, so the test now loads the page at 360x800 and fails on horizontal
scroll. The doctor also gets a `Retry` button and `aria-busy` after a failed
release check, so an error is a state the user can leave.

Built in `src/replay.cpp` and covered by `tools/replay_browser_test.js`.
