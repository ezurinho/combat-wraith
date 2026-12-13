# Round 51 research

Date: 2026-12-13.

## 1. Keyboard playback with a real slider

Source: W3C, WAI-ARIA Authoring Practices, Slider Pattern.
https://www.w3.org/WAI/ARIA/apg/patterns/slider

The pattern asks for arrow keys, Home, End and a visible focus state. The
replay already has a range input, but the canvas and the page have no keyboard
shortcuts. I will add Left and Right to step, Home and End to jump, and Space to
play or pause. The range input will carry a label and a value text with the
frame number and time. The shortcut keys will not fire while a button or the
range input has focus, so the native control still works.

## 2. A text and table equivalent for every new chart

Sources:
- U.S. Web Design System, Data visualizations.
  https://designsystem.digital.gov/components/data-visualizations
- UK Government Analysis Function, Accessible charts: a checklist.
  https://analysisfunction.civilservice.gov.uk/policy-store/charts-a-checklist

Both guides say a chart needs a text summary and an accessible table of the
data. I will add a new **map control** chart. It uses the recorded positions to
show the share of map cells closest to each team. It is a position proxy, not
an objective claim. The block will have a plain text result, an SVG label and a
details table with time, blue share and red share. A trace without both teams
will show a clear empty state.

## 3. Bound the work on long traces

Source: Chart.js, Performance.
https://www.chartjs.org/docs/latest/general/performance.html

Chart.js recommends decimation when a chart has more points than the display
can show. The replay already samples health at 64 points. I will use the same
64-sample cap for map control and compute the grid once per sample, not once
per cell. The browser test will prove that a two-frame trace keeps both lines
and that the page has no horizontal overflow at 390 px.

## Rejected ideas

- A shot accuracy chart: the trace has no shot or attacker event, so it would
  invent data.
- A signed auto-update: the project has no signing certificate, and a fake
  signature check would weaken the setup check.
