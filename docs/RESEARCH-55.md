# Round 55 research

Date: 2026-12-14

## Sources

1. Government Analysis Function, *Data visualisation: testing dashboards for design and accessibility*.
   https://analysisfunction.civilservice.gov.uk/policy-store/data-visualisation-testing-dashboards-for-design-and-accessibility
   It asks for a clear headline, no horizontal scroll, a stable layout and a dashboards check for loading, empty and error states. I used it for the single new number and the 360 px test.

2. Wandr Studio, *Fintech trading dashboard design guide*.
   https://www.wandr.studio/blog/fintech-trading-dashboard-design
   It says one number must lead and the supporting data must recede. I used it to make the swing the only large number in its card and keep the note quiet.

3. Pixel Show, *Designing data-dense dashboards: 8 lessons from building a trading journal*.
   https://pixel-show.com/blog/designing-data-dense-dashboards
   It recommends tabular figures and a second, heavier voice for numbers. I used tabular figures in the summary and the swing.

4. ArcByte, *Dashboard design best practices*.
   https://blogs.arcbyte.co/dashboard-design-best-practices
   It asks for skeleton or busy states, empty states that explain the next step, and colour used with text. I used the doctor busy state and the swing empty state; the side is written as a word, not only a colour.

## Three ideas

### 1. Largest 5 s swing

The damage lead chart shows the whole line. It does not answer "when did the
fight turn?" A rolling five-second window finds the biggest change in the lead,
names the side and the two times, and adds a button to the end frame. A trace
shorter than five seconds uses the whole trace and says so. The number comes
from the recorded health, so it needs no new game read.

Built in `src/replay.cpp` and checked in `src/replay_test.cpp` and
`tools/replay_browser_test.js`.

### 2. One clear number and a quieter frame

The page had many cards with the same weight. This round gives the title more
space (30 px), the body a 16 px measure, the summary 18 px tabular numbers and
the section index a warm amber. The palette is a flat warm charcoal with only
solid fills. No gradient and no shadow. The goal is to read the swing, the
health control or the damage lead before the labels.

Built in the page style block in `src/replay.cpp`.

### 3. An error state that can be left

The setup check already has a busy state and a Retry button after a failed
release call. This round adds the swing to the same check. A trace without
damage says `missing: no damage`; a short trace still gets a window. The 360 px
check now also looks at the swing card and its button, so the new feature
cannot disappear on a phone.

Built in `src/replay.cpp` and covered by `tools/replay_browser_test.js`.
