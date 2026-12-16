# Round 69: longest quiet gap card, PNG snapshot export, aim toggle (1.2.59)

## Sources and gap

- RoundIQ (<https://roundiq.gg/>) and Flashback (<https://flashback.gg/viewer>)
  review tools let a coach jump straight to the stretch of a round that matters
  and export a still image of a moment for the team; the replay had jump cards
  for downs, drops and streaks but nothing that named dead air between events.
- FPS RePlayer (<https://github.com/capycappy/FPS-RePlayer>) treats the timeline
  as the navigation surface and marks quiet and loud stretches; the replay had a
  per-event list but no single number for the longest quiet window.
- External overlay feature lists (Eternal 2 <https://eternal-cheats.com/> and
  vette.wtf <https://vette.wtf/>) treat the aim keybind as a choice of hold or
  toggle alongside smoothing and FOV; combat-wraith only held the aim key.

Missing this round: a pacing metric for the replay, a frame image export, and
an aim key mode option on the overlay side.

## What ships

- **Longest quiet gap card** (`#quiet-gap`): the longest span between the
  trace's first frame, the recorded hit/down events and its last frame that
  holds no event. It exposes `data-seconds`, `data-start`, `data-end`,
  `data-start-frame`, `data-end-frame`, a `gap-jump` button for the first quiet
  frame, the head `N s quiet`, the note with the window, a whole-trace message
  when there are no events, and a `quiet gap` row in **Check my setup**.
- **PNG snapshot export**: the `snapshot` button or `P` downloads
  `combat-wraith-replay-<frames>-frames-frame-<n>.png` from the stage canvas,
  and `#snapshot-status` confirms `snapshot saved · frame N`. The keys card and
  the shortcuts line name `P`.
- **Aim toggle** on the overlay aim page: the aim key latches on and off on
  each press instead of being held. Saved as `aim_toggle`, loaded and clamped
  by the settings loader, carried by export/import and named in the aim page.
- `tests.cpp` now calls `testAccentAndBox` and `testNewSettingsAndConfigIO`,
  which were defined but never run; both suites pass.

## Tests and limits

- Portable C++ suite: 400 checks (`src/replay_test.cpp`), including a late-gap
  fixture (event at 1 s, last frame at 5 s) and the empty trace.
- Headless Chromium (`tools/replay_browser_test.js`) reads the quiet gap,
  presses its jump button, downloads the snapshot with the button and `P`, and
  checks the PNG signature and the keys card count.
- The quiet gap reads recorded times only; a trace with no wall clock beyond
  its frames has no gap outside the recorded span. The snapshot is the stage
  canvas alone, not the surrounding tables. The aim toggle changes the input
  latch only and was not exercised against the live game on this host.
