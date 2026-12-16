# Round 68: event-list filters with bookmarks and counts, worst streak card (1.2.58)

## Sources and gap

- Mobalytics / Overwolf replay reviews (e.g. <https://mobalytics.gg/> and
  <https://www.overwolf.com/apps>) show event filters beside a match timeline
  and streaks as a plain takeaway card.
- CS2 demo viewers (Scope.gg <https://scope.gg/>, Leetify
  <https://leetify.com/>) tag events by type and keep bookmarks on the timeline
  so a review can jump between mistakes.
- Warcraft Logs (<https://www.warcraftlogs.com/>) lets players filter events by
  category and report repeated deaths as a run.

The old event list only filtered `all`, `hits` and `downs` with no visible
counts and saved bookmarks lived only in their own row. The replay had no
summary of repeated downs by one side.

## What ships

- **Five event filters with counts**: `all`, `hits`, `downs`, `bookmarks` and
  `other` buttons carry live `<span class="ev-count" id="ev-count-*">` totals,
  `aria-pressed`, and a persisted `cw-event-filter` choice. Saved bookmarks
  join the list as real `bookmark` rows (rebuilt on add/remove); an empty
  result shows a specific message (`no bookmarks yet · press B to save this
  frame`, `no other events in this trace`, `no matching events`). `E` cycles
  all five groups.
- **Worst streak card** (`#worst-streak`): the longest run of consecutive
  recorded downs or wipes by one side without a down by the other side in
  between. It exposes `data-count`, `data-side`, `data-start`, `data-end`,
  `data-start-frame`, `data-end-frame`, a `streak-jump` button and a
  `worst streak` row in **Check my setup**. A trace without downs says
  `No downs in this trace.`.

## Tests and limits

- Portable C++ suite: 378 checks (`src/replay_test.cpp`), including a
  two-down blue streak fixture and the empty trace.
- Headless Chromium (`tools/replay_browser_test.js`) exercises bookmark rows,
  the five filters, counts, empty states, `E`, the streak jump and 360 px fit.
- The trace has no respawns, so a run of downs counts recorded down/wipe
  events only; it does not know who scored the down or why.
