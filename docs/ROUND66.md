# Round 66: replay HTML report (1.2.56)

## Sources and gap

- Ballchasing (<https://ballchasing.com/>) and calculated.gg
  (<https://calculated.gg/>) export readable replay reports that can be shared
  without the replay viewer.
- CS2 demos review tools such as csgostats.gg (<https://csgostats.gg/>) and
  Leetify (<https://leetify.com/>) offer a match report with the event timeline
  and the key totals so a coach can read it without scrubbing frames.
- The replay already exported a JSON manifest and a full roster CSV, but a
  reader had to parse either file to see the events and bookmarks. The trace
  records health and positions, with no attacker ids, so the honest report
  states per-side health lost and downs rather than inventing sources.

## What ships

- **HTML report** (`report` button, or `R`): downloads
  `combat-wraith-replay-N-frames-report.html`, a standalone dark document
  with frames, duration, event count, bookmark count, blue/red health lost,
  blue/red downs, the event table, the saved bookmark table and the trace
  limits. The status line `#report-status` announces `report saved` or the
  refused save, and the layout fits 360 px with flat colours and no shadow.
- The key list and shortcuts line name `R`; the label stays lowercase.

## Tests and limits

- The portable replay suite reports 355 checks (up from 346).
- `src/replay_test.cpp` checks the report button, status line, report summary
  and text functions, standalone HTML, `R` key, key-list row, shortcuts line
  and lowercase label; `tools/replay_browser_test.js` downloads the report
  with the button and with `R` and checks its content and 360 px fit.
- Health lost is the sum of drops between recorded frames; the trace has no
  attacker ids, heals or damage sources, and those limits are printed in the
  report.
