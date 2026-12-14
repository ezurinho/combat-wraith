# Round 56 research

Date: 2026-12-14

## Sources

1. Government Analysis Function, *Data visualisation: testing dashboards for design and accessibility*.
   https://analysisfunction.civilservice.gov.uk/policy-store/data-visualisation-testing-dashboards-for-design-and-accessibility
   It asks for one clear message, no overlap, a text alternative and a narrow layout that still works. I used it for the share bar and the 360 px check.
2. U.S. Web Design System, *Data visualizations*.
   https://designsystem.digital.gov/components/data-visualizations
   It asks for a text equivalent of the chart, not only colour. I used it for the visible counts beside the bar and the `aria-label`.
3. NSW Digital Design System, *Charts and graphs*.
   https://designsystem.nsw.gov.au/methods/charts-and-graphs.html
   It asks for 3:1 contrast on chart marks and direct labels. I used it for the blue, red and gray segments and the written share.
4. Turas Design System, *Accessible data*.
   https://www.turasdesignsystem.nhs.scot/design/data-visualisation/accessible-data
   It asks for the key point in text, not only in the visual. I used it for the headline number and the doctor row.

## Three ideas

### 1. Time in lead (shipped)

The damage lead chart shows the order of the fight. It does not say how long each
side held the lead. A three-part bar splits the recorded clock into blue, red and
even time, and the head shows the blue share. The numbers are also written under
the bar, so colour is not the only signal. The clock comes from the recorded
sample times, so a pause adds no time to either side. This is a damage signal,
not an objective claim.

Built in `src/replay.cpp`, checked in `src/replay_test.cpp` and
`tools/replay_browser_test.js`.

### 2. Opening exchange (not built)

A small card could compare the damage each side dealt in the first ten seconds.
It would answer "who started better" without reading the full chart. It is not
built because the first-hit row and the damage share already hold the same
recorded events, and a second early-window metric would repeat them.

### 3. Momentum after a down (not built)

A line could show the damage lead change in the five seconds after each down. It
would name the team that won the trade after a kill. It is not built because the
trace does not record who caused a down, so the card could suggest a cause the
data does not hold.

## What the round tested

- The native replay test: 138 checks.
- The Chromium replay test at 1440x900, 390x844 and 360x800, including the new
  card, its three shares, the doctor row and the no-scroll rule.
- The 360x800 capture is `docs/screenshots/replay-360x800.png`.
- The benchmark: a 20,000-frame, 8-player replay builds in 1353 ms, under the
  2000 ms limit.

## What it did not test

- The Windows `.exe` was not run on this Linux host. The Windows workflow builds
  it and runs the native tests, `--version` and `--help`.
- No real Combat Master match or real trace was recorded. The tests use the
  generated trace.
