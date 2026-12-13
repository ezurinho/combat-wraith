# Round 52 research

Date: 2026-12-13. Three short ideas, all built this round.

## 1. Fallback text inside the canvas

Source: MDN, Basic usage of canvas, Accessible content.
https://developer.mozilla.org/en-US/docs/Web/API/Canvas_API/Tutorial/Basic_usage

MDN says a canvas needs fallback content for readers and tools that cannot
use the bitmap. The replay stage had an aria-label but an empty element. It now
carries a short text fallback: the charts and data tables below give the same
values.

## 2. A text count for the visual layer

Source: U.S. Web Design System, Data visualizations.
https://designsystem.digital.gov/components/data-visualizations

USWDS asks for a text summary and an equivalent table for a chart. The new map
cell overlay is visual, so the bar prints `blue N · red M cells` on every
frame, and the page says when a team is missing. The existing map share table
stays the full-data equivalent.

## 3. Test the spatial math, not the HTML string

Source: Google Testing Blog, Test Behavior, Not Implementation.
https://testing.googleblog.com/2013/08/testing-on-toilet-test-behavior-not.html

The grid math used to live inside a long HTML builder, so a test could only
search the output. It is now `mapControl()`, a pure function. Tests pass known
points and check the cell owner directly: equal halves, a tie, one team, a
zero-size map, points outside the bounds and a one-cell grid.

## Not built

- A real minimap image: the trace has coordinates but no map name or texture,
  so a picture would invent a layout.
- Shot markers: the trace has no attacker or shot event.
