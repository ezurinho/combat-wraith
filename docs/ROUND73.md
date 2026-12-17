# Round 73: drill plan and aim profile (1.3.0)

Date: 2026-12-16

The replay already measured the closest fight, the biggest health drop, the
worst streak and the longest quiet gap, but it stopped at showing those
numbers. It did not turn a recorded mistake into a practice plan, and it had
no local sensitivity or FOV profile for the drills.

## Sources

1. Aimlabs - benchmark tiers, analytics with trends and heatmaps, and a
   creator studio for scenarios and playlists.
   https://store.steampowered.com/app/714010/Aimlabs/
2. Aimlabs and KovaaK's comparison - adaptive tasks, scenario editors,
   playlists and benchmark ecosystems.
   https://onlineaimtrainer.com/aimlabs-vs-kovaaks.html
3. KovaaK's - scenario catalog, editors, playlists and benchmarks.
   https://kovaaks.com/kovaaks/main
4. Offangle - replay-based aim score, crosshair-placement error, time to
   damage and match analysis.
   https://offangle.pro/
5. Combat Master store listing - the game used by the overlay and replay.
   https://play.google.com/store/apps/details?id=com.AlfaBravo.CombatMaster

## What ships

- **Drill plan** (`#drill-plan`): compiles up to four drills from the
  recorded trace, in priority order: largest drop -> `pre-aim first contact`
  (4 min), closest fight -> `close tracking` (3 min), worst streak ->
  `reset after a down` (2 min), quiet gap -> `entry timing` (3 min). Every
  drill carries `data-drill`, `data-frame`, its duration, the recorded reason
  and a `.drill-jump` button that calls the same frame jump as the source
  card. A trace without a supporting metric renders `id="drill-empty"` and
  **Check my setup** reports `missing: no drills`.
- **Aim profile**: `#drill-sens` (1-100, default 30) and `#drill-fov`
  (60-120, default 90) persist in `localStorage` under `cw-aim-profile`;
  invalid stored values fall back to the defaults, the card carries
  `data-sens` and `data-fov`, and the head and `#doctor-drill` show the active
  profile.
- **Copy plan**: `#drill-copy` copies the profile and every drill row as
  plain text with a hidden-textarea fallback, sets `data-copied` and
  `data-drills`, and reports `plan copied · N drills` or `copy failed` in
  `#drill-status`.

## Verification

- Portable C++ suite: 444 checks (`src/replay_test.cpp`), 13 new, covering
  the four compiled drills, their frames and jump labels, the setup row, the
  profile storage code and the empty state.
- Headless Chromium (`tools/replay_browser_test.js`) reads the four drills,
  presses `#drill-jump-0`, edits sensitivity and FOV, reloads to confirm the
  profile persists, checks **Check my setup**, presses `#drill-copy`, and
  verifies the card fits 360 px.
- `tools/render_pages.js` regenerates 1920x1080, 1440x900, 1366x768,
  1280x800, 1024x768 and 390x844 renders; all fit with no sideways scroll.

## Limits

- The plan is compiled from the recorded replay metrics in the trace. It does
  not inspect mouse movement, crosshair placement or live aim, and it does
  not calibrate cm/360 for the user.
- The profile is local to the browser profile that saved it. It is copied in
  the plan text but is not written back into the trace or the exe settings.
- No live game, MuMu session or real Combat Master match was used; the trace
  fixture is synthetic.
