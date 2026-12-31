# Check Combat Wraith

The current version is `1.73.0`. These steps use a saved trace, so they need no
game and no account.

## Repo agent round 5 1.73.0

1. Run `combat-wraith.exe --agent-run` on a clean repo: the agent observes 21 checks (`workflow_pins` is new), picks `record_observation` (`nothing to do`) and records the cycle in `agent-memory.json`. The line keeps the shared format.
2. Change `actions/checkout@<40-char SHA>` in `.github/workflows/ci.yml` to `actions/checkout@v4`: `workflow_pins` fails and names the file and action; `--agent-run` picks `fix_workflow_pin` (base 0.75), copies the pinned SHA used by another workflow and keeps the rest of the line. `--agent-run --agent-dry-run` prints the action without writing the file. Run it again: it is idempotent.
3. Add an action with no pinned SHA anywhere (for example `some/action@v1`): `workflow_pins` fails and `fix_workflow_pin` refuses honestly and says no pinned SHA exists to copy. If two workflows pin the same action to different SHAs, it also refuses and says to pin it by hand.
4. Confidence-weighted context: give one `kind|context` pair one win and another pair several wins, with the same kind stats. `--agent-status --agent-json` shows the context confidence; the score trusts the context more as `tries / (tries + 2)` rises, and a pair with no context stats uses the kind rate only.
5. `combat-wraith-agent-test` covers `workflow_pins` and `fix_workflow_pin` and confidence-weighted context learning. `tools/check_agent_cli.py` checks the CLI flags end to end on the built exe and on the portable CLI.

## Repo agent round 4 1.72.0

1. Run `combat-wraith.exe --agent-run` on a clean repo: the agent observes 20 checks (`workflow_permissions` is new), picks `record_observation` (`nothing to do`) and records the cycle in `agent-memory.json`. The line keeps the shared format.
2. Remove the top-level `permissions:` block from `.github/workflows/ci.yml`: `workflow_permissions` fails and names `.github/workflows/ci.yml`; `--agent-run` picks `fix_workflow_permissions` (base 0.7), adds `permissions:` with `contents: read` before `jobs:` and leaves the rest of the file alone. `--agent-run --agent-dry-run` prints the action without writing the file. Run it again: it is idempotent.
3. Add `gh release upload` or `contents: write` to a workflow without top-level permissions: `fix_workflow_permissions` refuses honestly and says to add permissions by hand, so it never weakens a release job.
4. Recent context learning: keep recent wins for one `kind|context` pair and recent losses for another pair of the same kind, with old opposite results from 90 days ago. `--agent-status --agent-json` shows the context stats; the recent context rate halves every 7 days, so the pair that just worked is picked again. A pair with no history falls back to its Laplace context rate.
5. `--agent-status` text shows `confidence NN%` on each context row, like the kind rows. `combat-wraith-agent-test` covers `workflow_permissions` and `fix_workflow_permissions` and recent context learning. `tools/check_agent_cli.py` checks the CLI flags end to end on the built exe and on the portable CLI.

## Repo agent round 3 1.71.0

1. Run `combat-wraith.exe --agent-run` on a clean repo: the agent observes 19 checks (`readme_assets` and `release_workflow_assets` are new), picks `record_observation` (`nothing to do`) and records the cycle in `agent-memory.json`. The line keeps the shared format.
2. Remove `LICENSE` from the README release line: `readme_assets` fails and names `LICENSE`; `--agent-run` picks `fix_readme_assets` (base 0.65), rewrites the asset list with all six assets and keeps the rest of the line. `--agent-run --agent-dry-run` prints the action without writing README.md. Run it again: it is idempotent.
3. Remove `dist/SHA256SUMS.txt` from `.github/workflows/windows-release.yml`: `release_workflow_assets` fails and names `SHA256SUMS.txt`. The agent offers no auto fix and reports `review failing checks`. Put the line back: the check passes again.
4. Time-aware recency: in `agent-memory.json`, keep four losses with a timestamp 90 days old and three wins with a timestamp one hour old for the same kind. `--agent-status --agent-json` shows the kind rate; the recent rate used in the score treats the old losses as almost gone (half-life 14 days), so the fresh wins pull the rate up. A history stamp that does not parse keeps the old step decay.
5. `combat-wraith-agent-test` covers `readme_assets` and `fix_readme_assets`, `release_workflow_assets` and the 14-day time decay. `tools/check_agent_cli.py` checks the CLI flags end to end on the built exe and on the portable CLI.

## Repo agent round 2 1.70.0

1. Run `combat-wraith.exe --agent-status`: the text adds `confidence: NN% (tries / (tries + 2))`, a `contexts:` list and a `streak` plus `confidence` on each kind row. `--agent-status --agent-json` adds top-level `confidence`, per-kind `streak` and `confidence`, and a `contexts` object keyed `kind|context`. The shared line is unchanged.
2. Run `combat-wraith.exe --agent-run` on a clean repo: the agent observes 17 checks (`offsets_embedded` and `doc_links` are new), picks `record_observation` (`nothing to do`) and saves a `contexts` object and `streak: 0` fields in `agent-memory.json`. A 1.69 memory file without those fields loads and runs fine.
3. Edit `offsets.json` without touching `src/offsets_default_embedded.hpp`: `offsets_embedded` fails and `--agent-run` picks `fix_offsets_embedded`, rewrites the `R"WRAITH_OFFSETS(` block to match `offsets.json`, and the next cycle reports `nothing to do`. `--agent-run --agent-dry-run` prints the action without writing the header.
4. Add a line to `docs/VERIFY.md` that names a file under `docs/` that does not exist: `doc_links` fails and names the missing path. The agent offers no auto fix and reports `review failing checks`. Create that file: `doc_links` passes again.
5. Remove `persist-credentials: false` from a checkout step in `.github/workflows/windows-release.yml` (or delete its `with:` block): `workflow_hygiene` fails with `checkout keeps the token` and `--agent-run` picks `fix_workflow_token` for that file. It adds `persist-credentials: false` under the existing `with:` block, or adds `with:` first when there is none, then `workflow_hygiene` passes. Run it again: it is idempotent.
6. Block pruning: block an action by failing it twice for the same kind and context (for example a README flag the CLI rejects), then remove the bad text so the check passes. The next `--agent-run` clears the stale entry from `blocked` in `agent-memory.json` while the check stays clean; while the check still fails, the block stays and the action is skipped.
7. `combat-wraith-agent-test` covers context-aware choice, recency weighting with decay 0.8, streak and confidence in text and JSON, stale block pruning, both token-fix shapes, `fix_offsets_embedded`, `doc_links` and 1.69 memory compatibility. `tools/check_agent_cli.py` checks the new status fields on the built exe and on the portable CLI.

## Repo agent 1.69.0

1. Run `combat-wraith.exe --agent-status`: it prints the shared line (`agent: nothing to do · hit rate 0% (0/0) · 0 blocked` on a fresh memory), the kinds, the blocked list and the last history entry. `--agent-status --agent-json` prints the same summary as JSON.
2. Run `combat-wraith.exe --agent-run --agent-dry-run`: it observes the repo, ranks the candidates and prints the chosen line without writing a file or changing `agent-memory.json`.
3. Change `.github/version` to `9.9.9` and run `combat-wraith.exe --agent-run --agent-json`: the chosen action is `fix_version_docs` for `version_readme`, the result says `changed: true`, README.md names `9.9.9` and `agent-memory.json` gets one history entry with `ok: true`. Run it twice more: it fixes `docs/VERIFY.md` and `CHANGELOG.md`, then reports `nothing to do`. Restore the version and the three files after the test.
4. Run `combat-wraith.exe --agent-run --agent-dry-run` on a clean repo: the chosen action is `record_observation` with the title `nothing to do` and the report line reads `agent: nothing to do · hit rate 100% (1/1) · 0 blocked` after one real run.
5. Open the info page (advanced mode, page 5): one row under the copy report buttons reads `agent: <last decision> · hit rate NN% (wins/tries) · N blocked`. Turn `dark theme` off on the config page: the row uses the light palette too. `docs/renders/agent-info-720x680.png`, `agent-info-light-720x680.png` and `agent-info-1440x900.png` show the row in dark and light mode.
6. `--agent-reset-memory` archives the file as `agent-memory.archive-<stamp>.json` and starts from an empty memory.
7. `combat-wraith-agent-test` covers the learning rules (0.5 initial rate, score formula, choice change, block after two failures, skip, clear on success), persistence, dry run, the 200-entry cap, repair and reset, status text and JSON, the real checks on temp fixtures and one real cycle on this repo. `tools/check_agent_cli.py` runs the flags end to end on the built exe and on the portable CLI.

## Alerts page 1.68.0

1. Open the alerts page (advanced mode, page 30). It holds three cards: `low hp`, `hit look` and `session`, with twelve rows in total.
2. Set `self hp alert` to 30 %: when your health is at or below 30 %, four thin bars sit on the screen edges and a small pill near the top centre reads `low hp 23%`. The pill sits below the watermark and the compass when they are at the top.
3. Turn `alert frame` off: only the pill shows. Turn `alert pill` off: only the bars show. Pick `alert color` (`red`, `amber`, `white` or `cyan`): the bars and the pill follow the tint. The event log gets one `low hp 23%` line per low health episode.
4. Pick `hit color` (`white`, `red`, `green`, `cyan` or `gold`): the hit marker follows the tint. Set `fade start` (0..100 %): 100 keeps the mark and the damage number solid until their life ends, 50 keeps the old half solid rule. Set `damage rise` (0..40 px): the damage number rises that far. Turn `feedback outline` off: the dark edge behind the hit marker and the damage number hides.
5. Click `reset key` and press a key (for example F7): one press clears the hits, damage, downs, locks, shots and the session clock, and the toast and the event log name the reset.
6. Turn `session clock` off: the clock line hides and the panel shrinks to two lines. Set `session opacity` (20..100 %) and `session scale` (80..140 %): the session panel fades and scales.
7. Save and run `combat-wraith.exe --settings-check`: the file carries the twelve keys and the check names no clamped value. A file with `"self_hp_alert": 999` clamps to 100, `"alert_color": 9` to 3, `"hit_color": 9` to 4, `"feedback_fade": 500` to 100, `"damage_rise": 99` to 40, `"reset_key": 999` to 255, `"session_opacity": 999` to 100 and `"session_scale": 999` to 140. Two keys on one action are named in the key report.
8. Run `combat-wraith.exe --shot alerts.png --page 30` and `--shot search.png --page 31 --query reset_key`. The first shot shows the alerts page; the second shows the reset key row in the search results.
9. `combat-wraith-tests` covers the shared feedback fade, hit and alert colours, low hp threshold and text, session panel height, reset key edge, reset key conflict, twelve settings and defaults helpers.
10. Check the rail: the top line shows `pages` and the page counter (`31 / 32` on the alerts page). The pager at the bottom reads `prev` and `next` next to the arrows.

## Feedback page 1.67.0

1. Open the feedback page (advanced mode, page 29). It holds three cards: `hit marker`, `damage numbers` and `session`, with twelve rows in total.
2. Turn on `hit marker`. Pick `hit style` (`x`, `cross` or `ring`), set `hit size` (6..24 px) and `hit time` (100..1000 ms). When an enemy loses health, a short white mark appears at the crosshair, solid for the first half of its life and then fading.
3. Turn on `damage numbers`. Set `damage size` (10..24 px), `damage time` (200..2000 ms) and pick `damage color` (`white`, `red`, `green`, `cyan` or `gold`). The health drop shows near the enemy and rises fast at first and slow at the end.
4. Turn on `session stats`. A small panel in the chosen corner shows `hits N  dmg N`, `downs N  locks N  shots N` and `session MM:SS`. Pick `session corner` (`top` / `bottom` and `left` / `right`). When the event log or the active list sits in the same corner, the panel moves below it (top corners) or above it (bottom corners).
5. Turn on `down alert`. When an enemy drops to zero health, the event log adds `enemy down 12 m` (the distance of that enemy).
6. Click `reset stats`: the hits, damage, downs, locks, shots and the session clock go back to 0.
7. Save and run `combat-wraith.exe --settings-check`: the file carries the eleven keys and the check names no clamped value. A file with `"hit_marker_size": 999` clamps to 24, `"hit_marker_time": 9999` to 1000, `"damage_size": 999` to 24, `"damage_time": 9999` to 2000, `"damage_color": 9` to 4 and `"session_corner": 9` to 3.
8. Run `combat-wraith.exe --shot feedback.png --page 29` and `--shot search.png --page 30 --query hit_marker`. The first shot shows the feedback page; the second shows the hit marker row in the search results.
9. `combat-wraith-tests` covers the health drop, hit marker, damage number, down alert, colour, shape, session origin, session line, eleven settings and session reset helpers.
10. Check the rail: the top line shows `pages` and the page counter (`30 / 31` on the feedback page). The pager at the bottom reads `prev` and `next` next to the arrows.

## Aim path preview, trigger key 2 and recoil return 1.66.0

1. Open the human page (advanced mode, page 27). The `keys` card now has two rows: `aim key 2` and `trigger key 2`. Under the cards sits the `aim path preview` panel.
2. Click `trigger key 2` and press a key (for example MOUSE4). Holding either trigger key fires the trigger, and in toggle mode either key flips the latch. The aim `either` activation also uses it.
3. Change `smooth x`, `smooth y`, `smoothing`, `ease curve`, `aim curve`, `aim strength`, `vertical scale`, `aim spring`, `max step` or `max speed`: the preview path changes with the settings. With `aim curve` above 0 the path bends; with `aim spring` on and `damping` under 100 it overshoots and settles.
4. Open the more page (advanced mode, page 14). The `trigger and look` card now has seven rows and ends at 591.
5. Set `recoil pull` to 60 % and `recoil return` to 80 %: while the left button is held the mouse moves down; after the button goes up the mouse moves back up by the pulled amount, fast at first and slow at the end. 0 keeps the crosshair where the pull left it.
6. Turn on `event log` (look page) and `active list` (lock page) in the same corner: the active list moves below the log in top corners and above it in bottom corners, so the two panels never overlap. The list names the 1.65 aim modifiers and the recoil rows when they are on.
7. Save and run `combat-wraith.exe --settings-check`: the file carries `trigger_key2` and `recoil_return` and the check names no clamped value. A file with `"trigger_key2": 999` clamps to 255 and `"recoil_return": 999` to 100. Two keys on one action are named in the key report.
8. Run `combat-wraith.exe --shot human.png --page 27` and `--shot search.png --page 29 --query trigger_key2`. The first shot shows the human page with the preview panel; the second shows the trigger key 2 row in the search results.
9. `combat-wraith-tests` covers the recoil return, aim path preview, active list corner, two settings and key report helpers.
10. Check the rail: the top line shows `pages` and the page counter (`28 / 30` on the human page). The pager at the bottom reads `prev` and `next` next to the arrows. In simple mode the rail shows `1 / 3` and a small note under the three pages; click the note to switch to advanced mode.
11. The aim path preview marks `start` and `target`, draws a faint straight line from start to target, and names the settings in one line at the bottom (`ease out · curve 70% · strength 70% · 600 px/s`, or `spring on · settle 200 ms · damping 70%` when spring is on).

## Lock page 1.65.0

1. Open the lock page (advanced mode, page 28). It holds three cards: `hold`, `limit` and `overlay`, with nine rows in total.
2. Turn `aim once` on: the aim moves to the target and stops there. Release the aim key and press it again to aim at the next target.
3. Turn `lock one` on: the aim keeps the first target of the key press and ignores other enemies until the key is released.
4. Turn `mouse blend` on: the aim only moves while you move the mouse. Stop moving the hand and the aim holds still.
5. Set `loss grace` to 400 ms: when the target leaves the screen the aim keeps it for 400 ms and blocks other targets during that time.
6. Set `max speed` to 600 px/s: the aim step never moves faster than 600 px/s. Set `aim time` to 500 ms: the aim stops correcting 500 ms after the key goes down.
7. Turn `hide unfocused` on: the overlay and the menu hide when the game window is not the front window. Turn `active list` on: a small panel lists the enabled features; `list corner` and `list side` move it.
8. On the aim page, pick the fourth priority cell `combined`: the aim picks the enemy with the lowest screen distance times distance.
9. Save and run `combat-wraith.exe --settings-check`: the file carries the nine keys and the check names no clamped value. A file with `"loss_grace": 5000` clamps to 1000, `"aim_speed": 9999` to 2000, `"aim_time": 9999` to 2000 and `"active_corner": 9` to 3.
10. Run `combat-wraith.exe --shot lock.png --page 28` and `--shot search.png --page 29 --query aim_once`. The first shot shows the lock page; the second shows the aim once row in the search results.
11. `combat-wraith-tests` covers the aim once, lock one, loss grace, max speed, aim time, mouse blend, active corner, combined priority and nine settings helpers.

## Human page 1.64.0

1. Open the human page (advanced mode, page 27). It holds three cards: `ease`, `precision` and `keys`, with six rows in total.
2. Pick `ease curve` `out`: the first aim step is bigger and the last steps are smaller, like a human flick. `in` starts slow and finishes fast; `in-out` is slow at both ends; `off` keeps the smoothing mode.
3. Set `bone blend` to 150 ms with `bone cycle` on (filters page): the aim point glides from the old bone to the new one over 150 ms, and the target marker, the aim line and the prediction dot follow it. 0 jumps at once.
4. Click `precision key` and press a key (for example MOUSE4). Set `precision fov` to 80 px. While the key is held the FOV ring shrinks to 80 px and the aim pick uses the same fov; releasing the key brings the old fov back.
5. Set `close lock` to 12 m: an enemy closer than 12 m is picked even when it sits outside the FOV circle. 0 keeps the FOV rule.
6. Click `aim key 2` and press a second key (for example LSHIFT). Holding either aim key aims, and in toggle mode either key flips the latch.
7. Save and run `combat-wraith.exe --settings-check`: the file carries the six keys and the check names no clamped value. A file with `"aim_ease": 9` clamps to 3, `"precision_fov": 999` to 600 and `"close_lock": 999` to 50. Two keys on one action are named in the key report.
8. Run `combat-wraith.exe --shot human.png --page 27` and `--shot search.png --page 28 --query aim_ease`. The first shot shows the human page; the second shows the ease curve row in the search results.
9. `combat-wraith-tests` covers the ease curve, precision fov, effective fov, bone blend, close lock, six settings and key report helpers.

## Filters page 1.63.0

1. Open the filters page (advanced mode, page 26). It holds three cards: `target`, `dynamic fov` and `aim marks`, with nine rows in total.
2. Turn on `focus downed`: the aim and the trigger can now pick a downed enemy. Set `min distance` to 15 m: enemies closer than 15 m are skipped. Pick `health filter` `low` with `filter health` 50 %: only enemies at or below 50 % health are picked; `high` keeps enemies at or above it.
3. Turn on `dynamic fov` with `dynamic range` 40 m and `dynamic max` 200 %. The FOV ring grows when the nearest enemy is closer than 40 m and reaches twice the base fov at zero distance; the aim pick uses the same fov.
4. Turn on `deadzone ring`: a small circle at the crosshair shows the aim deadzone radius while the aimbot is on.
5. Set `bone cycle` to 400 ms: the aim bone steps through head, neck and chest every 400 ms, and the target marker, the aim line, the prediction dot and the trigger mark follow the same bone. 0 keeps the picked bone.
6. Save and run `combat-wraith.exe --settings-check`: the file carries the nine keys and the check names no clamped value. A file with `"min_distance": 999` clamps to 200, `"health_filter": 9` to 2 and `"bone_cycle": 99999` to 2000.
7. Run `combat-wraith.exe --shot filters.png --page 26` and `--shot search.png --page 27 --query focus_downed`. The first shot shows the filters page; the second shows the focus downed row in the search results.
8. `combat-wraith-tests` covers the target filter, nearest enemy, dynamic fov and bone cycle helpers plus the nine settings.

## Colors page 1.62.0

1. Open the colors page (advanced mode, page 25). It holds three cards: `box and lines`, `marks` and `world`, with nine rows in total.
2. Pick `box color`, `snapline color` and `text color` (`enemy`, `white`, `cyan`, `gold` or `pink`). The box lines and fill, the snapline and the distance text each take their own tint; the locked target keeps the target colour and mates keep the team colour.
3. Pick `head color`, `radar dot color` and `offscreen color`. The head dot and ring, the radar dots, radar trail and heading arrow, and the offscreen arrows with their distance text follow their own tint.
4. Pick `trail color` and `compass color`. The ESP trail and the compass marks follow their own tint. Set `rgb speed` to 200 % with `enemy color` on `rgb`: the rainbow turns twice as fast; 100 % keeps the old 6 second cycle.
5. Open the feel page (page 24) and turn on `trigger mark` in the `trigger target` card. With the triggerbot on, a green ring sits on the trigger target point (or the green box outline in box mode) when the trigger sees a target.
6. Save and run `combat-wraith.exe --settings-check`: the file carries the ten keys and the check names no clamped value. A file with `"box_color": 9` clamps to 4, `"rgb_speed": 1` to 10 and `"rgb_speed": 9999` to 400.
7. Run `combat-wraith.exe --shot colors.png --page 25` and `--shot search.png --page 26 --query box_color`. The first shot shows the colors page; the second shows the box color row in the search results.
8. `combat-wraith-tests` covers the element colour, rgb speed and scaled spring helpers plus the ten settings.

## Feel page 1.61.0

1. Open the feel page (advanced mode, page 24). It holds three cards: `aim pull`, `aim spring` and `trigger target`, with nine rows in total.
2. Set `aim strength` to 60 % and `vertical scale` to 140 %. The aim step gets softer and the vertical step grows. Pick `edge curve` (`soft`, `linear` or `sharp`): the aim edge fade changes shape, and `soft` keeps the old rule.
3. Turn on `spring`. Set `settle time` to 160 ms and `damping` to 100 %: the aim glides to the target and lands clean. Lower the damping to 70 % for a small overshoot or raise it to 130 % for a slower arrival.
4. Pick `trigger target` (`aim`, `head`, `chest` or `box`). With `box` the trigger fires while the crosshair sits inside the box the ESP draws. Set `box slack` to 8 px to add a small margin, and `react var` to 90 ms so each entry waits a random extra time on top of the react delay.
5. Save and run `combat-wraith.exe --settings-check`: the file carries the nine keys and the check names no clamped value. A file with `"aim_strength": 1` clamps to 10, `"aim_vertical": 999` to 200, `"aim_edge_curve": 9` to 2, `"aim_settle": 10` to 60, `"aim_damping": 999` to 150, `"trigger_target": 9` to 3, `"trigger_slack": 999` to 20 and `"trigger_react_var": 999` to 200.
6. Run `combat-wraith.exe --shot feel.png --page 24` and `--shot search.png --page 25 --query aim_strength`. The first shot shows the feel page; the second shows the aim strength row in the search results.
7. `combat-wraith-tests` covers the aim strength, vertical scale, edge curve, aim spring, trigger react variance, trigger target, box rect and trigger pick helpers plus the nine settings.

## Trail page 1.60.0

1. Open the trail page (advanced mode, page 23). It holds three cards: `esp trail`, `move arrow` and `radar color`, with ten rows in total.
2. Turn on `esp trail`. Set `trail dots` to 8, `trail time` to 2.0 s and `trail width` to 3 px. Each enemy leaves a fading trail of dots on the ESP that spans the last 2 seconds.
3. Turn on `move arrow`. Set `arrow length` to 14 px and pick `arrow color` (`enemy`, `white`, `cyan` or `gold`). A small arrow at the feet points where the enemy walks; turn off `arrow only moving` to keep the arrow when the enemy stands still.
4. Pick `radar color` (`slate`, `teal`, `gold`, `white`, `red` or `green`). The radar frame, grid, ticks, rings, labels, north mark, crosshair and sweep follow it. Turn off `radar frame`: the frame, the ticks and the grid lines hide and the dots stay.
5. Save and run `combat-wraith.exe --settings-check`: the file carries the ten keys and the check names no clamped value. A file with `"trail_dots": 99` clamps to 12, `"trail_time": 9` to 4, `"trail_width": 0` to 1, `"move_arrow_len": 99` to 20, `"move_arrow_color": 9` to 3 and `"radar_color": 9` to 5.
6. Run `combat-wraith.exe --shot trail.png --page 23` and `--shot search.png --page 24 --query radar_color`. The first shot shows the trail page; the second shows the radar color row in the search results.
7. `combat-wraith-tests` covers the trail dots, trail time, trail width, trail alpha, trail sample, move arrow length, move arrow direction, move arrow colour and radar colour helpers plus the ten settings.

## Fov page 1.59.0

1. Open the fov page (advanced mode, page 22). It holds three cards: `fov circle`, `aim line` and `markers`, with twelve rows in total.
2. Move `fov offset x` and `fov offset y`. The fov ring moves from the screen centre and the aim pick uses the same centre. Set `fov height` to 130 %: the ring becomes a taller ellipse and the aim pick uses the same shape.
3. Set `aim edge` to 40 %. The aim step fades near the ring and keeps full strength at the centre; 100 keeps full strength everywhere.
4. Pick `line color` (`target`, `enemy`, `white` or `cyan`), set `line opacity` and turn on `line dot`. The aim line changes colour, fades and ends with a dot on the target point.
5. Set `marker size`, `marker thickness` and `arrow scale`. Turn off `arrow filled`: the edge arrows draw as an outline only. Turn off `radar self`: the own facing mark on the radar hides.
6. Open the view page (page 21) and set `menu opacity` to 80 %. The menu surfaces fade as one piece.
7. Save and run `combat-wraith.exe --settings-check`: the file carries the thirteen keys and the check names no clamped value. A file with `"fov_offset_x": 999` clamps to 400, `"fov_offset_y": -999` to -300, `"fov_height": 200` to 150, `"aim_edge": 200` to 100, `"aim_line_color": 9` to 3, `"aim_line_opacity": 5` to 20, `"marker_size": 99` to 20, `"marker_thickness": 0` to 1, `"arrow_scale": 300` to 150 and `"menu_opacity": 10` to 60.
8. Run `combat-wraith.exe --shot fov.png --page 22` and `--shot search.png --page 23 --query aim_edge`. The first shot shows the fov page; the second shows the aim edge row in the search results.
9. `combat-wraith-tests` covers the fov height, fov norm distance, aim edge, aim line colour, marker size, marker thickness and arrow scale helpers, the aim pick with a moved centre and an ellipse ring, the sticky pick and the thirteen settings.

## View page 1.58.0

1. Open the view page (advanced mode, page 21). It holds three cards: `tracking`, `readouts` and `look extras`, with eleven rows in total.
2. Turn on `radar last seen` and `death mark`. Set `mark time` to 4 s. An enemy that leaves the shown list keeps a fading ring on the radar, and an enemy that dies or leaves keeps a fading cross on the ESP; both fade out after 4 s.
3. Turn on `target speed` and `hud fov`. The target pill adds `spd 4.2` (or `spd ?` when the speed is not known) and the HUD pill adds a `fov 60` line from the camera field of view.
4. Move `hud offset x` and `hud offset y`. The HUD pill moves from its corner and stops at the screen edge.
5. Set `watermark scale` to 120 %. Turn on `menu dim`. The watermark pill grows and a dark scrim sits behind the menu.
6. Turn on `aim fov scale`. The aim FOV in pixels follows the camera field of view so the angle stays the same. Set `trigger distance` to 30 m: the trigger never fires past 30 m; 0 keeps the aim range.
7. Save and run `combat-wraith.exe --settings-check`: the file carries the eleven keys and the check names no clamped value. A file with `"mark_seconds": 99` clamps to 10, `"hud_offset_x": 999` to 400, `"hud_offset_y": -999` to -300, `"watermark_scale": 50` to 80 and `"trigger_distance": 999` to 200.
8. Run `combat-wraith.exe --shot view.png --page 21` and `--shot search.png --page 22 --query mark_seconds`. The first shot shows the view page; the second shows the mark time row in the search results.
9. `combat-wraith-tests` covers the mark time clamp, mark fade, radar last seen and death mark alpha, target speed line, HUD fov line, watermark scale, HUD offset, aim fov scale and trigger range helpers plus the eleven settings.

## Fixes 1.32.0

1. Open the config page (advanced mode). The keys card has five chips: menu,
   aim, trigger, overlay and `panic key` (default `END`). Click the panic chip
   and press a key; the chip shows the new key.
2. Run `combat-wraith.exe --settings-check`. The key line names `panic 0x23`
   (or the key you picked). A file with `"panic_key": 45` exits 6 and prints
   `menu_key and panic_key share 0x2D`.
3. Start the overlay and press the panic key. The window hides, the menu
   closes and aim and trigger stop. Press it again: the window comes back and
   the overlay draw returns to the state it had before.
4. Open the aim page (advanced mode). The aim card has nine rows, including
   `max step` (0..200 px) and `deadzone` (0..20 px). Both start at 0, which
   keeps the old rule: each axis moves the error divided by its smoothing.
5. Set `max step` to 40 and `deadzone` to 4. Save and run
   `--settings-check`: the file carries `aim_max_step` and `aim_deadzone` and
   the check names no clamped value.
6. Open the binds page (advanced mode). The overlay card lists `panic hide`.
7. Open the simple visuals page and click `save settings`. The status toast
   sits below the crosshair preview panel and does not cover it.
8. `combat-wraith-tests` covers `aimStepPixels` (smoothing, max step, deadzone,
   junk input), the panic state machine, the panic key conflict pairs and the
   three new settings.

## Fixes 1.31.0

1. Run `combat-wraith.exe --check-updates`. It prints the installed and latest
   versions. The exit code is 0 when the build is current, 1 when a newer
   release exists and 2 when the answer is unknown.
2. Run `combat-wraith.exe --calibrate --write` in a match. `offsets.json` keeps
   its unknown keys and is replaced in one step. A file whose root is not a JSON
   object is refused and left alone.
3. Run `combat-wraith.exe --trace 10 --wait` on a fresh install before
   calibration. Recording starts when two raw player roots appear, not only
   after the transform offsets resolve.
4. Set `write_yaw_chain` and `write_pitch_chain` in `offsets.json` and pick the
   `angle write` aim method. Both chains must resolve before the handle asks
   for write access; a bad chain writes nothing and the aim falls back to the
   mouse.
5. `combat-wraith-tests` covers the new exit codes, the calibration write, the
   match rule, the paired angle write, the skewed matrix rejection and a real
   patch resolve, apply, refuse and restore against the fixture process.

## Open

1. Make a saved trace with `combat-wraith.exe --trace trace.json`.
2. Make the replay with `combat-wraith.exe --replay trace.json --out replay.html`.
3. Open `replay.html` in the browser.
4. Click **Check my setup**. Then press Left, Right, Home and End on the focused stage. Space must play or pause the replay.
5. Open **Map control data** and compare its last row with the share above the chart.
6. Click **Map cells**. The stage shows a 16 by 16 grid and the bar prints `blue N · red M cells`. Press M on the focused stage to turn it off and on.
7. Find **largest 5 s swing** under **damage lead**. Read the side and the two times. Click **Jump to** and check that the frame and clock move to the end of the swing. Open **Check my setup** and read the `5 s swing` row.

## See these numbers

- `installed version`: `1.32.0`.
- `newer release`: `up to date`, or a newer tag.
- `browser`: `this page is open`.
- `account or trace`: `trace loaded, no account needed`.
- `data`: the number of frames and the capture time.
- `alive chart`: `ready: N changes`, or what is missing.
- `health control`: `ready: N seconds`, or what is missing.
- `5 s swing`: `ready: red +110 hp from 0 s to 3 s`, `missing: no damage`, or `missing: no five-second window`.
- `time in lead`: `ready: blue 0% · red 67% · even 33%`, or `missing: no damage`.
- `half health`: `ready: red at 2 s`, or `missing: no team at half health`.
- `longest lead`: `ready: blue 7 s`, or `missing: no damage`.
- `comebacks`: `ready: blue 2 · red 1`, `ready: tied 1 each`, `ready: no lead change`, `ready: damage stayed even`, or `missing: no damage`.
- `last error`: `none`.
- `team spread`: one blue number and one red number, in units.
- `team pressure`: one blue number and one red number, in units. Lower means closer to the enemy.
- `damage lead`: one signed number in hp. A blue plus means blue leads; a red plus means red leads. The peak is on the same line. `No damage in this trace.` means there were no health drops.
- `map control`: one blue share and one red share. The two shares add to 100 percent. The table repeats the value for each sampled second.
- `map cells`: a blue count, a red count and a live total for the current frame. Tied cells are not counted, so the two counts can be less than 256.

The team spread chart shows the average distance between living teammates. A low line means the team holds together. A high line means the team is split.

The damage lead chart shows the running difference between blue and red damage. Read it with the damage share and the team health chart: the lead says who is ahead, the health chart says how much room is left.

## Alive chart

1. Find the **alive players** card under **team health**.
2. The head shows the first and last count, for example `blue 2 → 1 · red 1`. A team with no change shows one number, for example `red 1`.
3. A dashed red line marks each down. A step down in the blue or red line shows the same moment.
4. Open **Alive count data**. The table must start at the first shared frame and end at the last change. The blue and red values must match the lines above.
5. The note must say `Living players in each recorded frame. A dashed line marks a down.` A trace with more than 64 changes adds `Showing 64 of N changes.`
6. A trace with no frames says `No frames in this trace.` A trace with only one team says `Both teams need one living player in one frame.`
7. **Check my setup** must show `ready: N changes` for the same trace.

The chart counts a player as living when the recorded health is above zero. It does not infer a respawn and it does not name an attacker.

## Health control

1. Open the replay and find the **health control** strip under **damage per second**.
2. The strip has one segment for each recorded second. Blue means blue had the larger share of its opening health in that second; red means red had it; gray means the shares were even.
3. Read the head: `blue N s · red M s · even E s`. The three counts add to the number of shared seconds.
4. Hover a segment. Its title gives the second and both health shares.
5. **Check my setup** must show `ready: N seconds` for the same trace.
6. A trace without a frame with both teams says `Both teams need one shared frame.` It does not invent a control value.

The strip is a health signal. It is not an objective, a round win or a player advantage. A team with one player at full health can hold a second against two hurt players.

## Largest swing

1. Find the **largest 5 s swing** card under **damage lead**.
2. The head names the side and the hp. The note names the start and end seconds. The card uses the recorded health, not an estimate.
3. Click **Jump to ... s**. The stage, the frame counter and the clock move to the end frame of the swing.
4. A trace shorter than five seconds uses the whole trace and says so in the note. A trace without damage says `No damage in this trace.` and has no jump button.
5. **Check my setup** must show `ready: ...` with the same side, hp and times, or `missing: no damage`.
6. The card and the jump button must stay visible at 360 px.

## Time in lead

1. Find the **time in lead** card under **largest 5 s swing**.
2. The head is the blue share, for example `blue 62%`. The note writes the blue, red and even shares and the recorded seconds.
3. The three shares add to 100 percent. The bar has one segment for each share. A segment with zero share has no width.
4. The clock uses the recorded sample times, so a pause does not add time to a side.
5. A trace without damage says `No damage in this trace.` and has no bar.
6. **Check my setup** must show `time in lead` with the same three shares, or `missing: no damage`.
7. At 360 px the card and its bar stay inside the screen.

## Half health

1. Find the **half health** card under **time in lead**.
2. The head names the first side and the second in which that team fell to half of its opening total, for example `red 2 s`.
3. The note says the number comes from the first recorded second. A trace where no team gets there says `No team fell to half health in this trace.` and shows `none`.
4. **Check my setup** must show the same side and time, or `missing: no team at half health`.
5. The card stays inside 360 px and uses the same flat surface as the other cards.

## 360 px and retry

1. Set the browser window to 360 px wide. The page must not scroll sideways.
2. The summary, the health control strip, the largest swing card, its jump button, the playback buttons and **Check my setup** must stay visible.
3. Open **Check my setup** with the network offline or the API blocked. The row says `check failed`, the cause is shown and **Retry** appears.
4. Restore the network and press **Retry**. The row leaves `check failed` and **Retry** hides again. The section sets `aria-busy` while it waits.

## Timeline marks

A mark at the last second must stay fully inside the timeline bar. The bar uses `clamp(6px, N%, calc(100% - 6px))` so the first and last marks are not cut in half.

## If a number is missing

- `missing: this trace has no frames`: record a new trace. The saved file is empty.
- `check failed`: the public release check did not answer. The cause is on the same screen. Press **Retry** after the network returns.
- `not checked`: click **Check my setup** again.
- `last error` is not `none`: read the cause below it. The page does not change or send the trace.

## One real-account step

Record one real match with `combat-wraith.exe --trace trace.json`, then open its replay and send the trace to Edward. The doctor needs no account and writes nothing.

## Release check

The page asks the public GitHub release API for the latest tag. It does not log in and does not send the trace.

## Comebacks (1.2.48)

1. Open a replay where the damage lead changes hands.
2. Find **comebacks** under **longest lead** in section 03.
3. The head is `blue N · red M` or `tied N each`. The note names the second of
   every comeback, for example `Blue came back at 2 s and 4 s. Red came back
   at 3 s.`
4. A fight where one side led from its first hit says `no lead change`. A
   fight with equal damage on both sides says `even`. A trace without damage
   says `none` and has no count.
5. Open **Check my setup**. The `comebacks` row shows the same count, `tied N
   each`, `ready: no lead change`, `ready: damage stayed even`, or `missing: no
   damage`.
6. Set the window to 360 px. The card stays inside the screen and the page does
   not scroll sideways.

The count reads the recorded damage lead. The first side to lead is not a
comeback, and a move from even back to the same side is not one either. The
card does not predict a winner and does not read the game.

## Accent, aim axes, box style, export/import and scoreboard (1.2.50)

1. Open the menu config page. The appearance card has the `accent` row with `carbon`, `amber`, `lime`, `sky`, `rose` and `rgb`; picking `amber` changes the accent tokens in the menu and the overlay, and `rgb` moves the hue while the clock runs.
2. Open the aim page. `smooth x` and `smooth y` can differ; changing one marks the preset row `custom: the sliders match no preset`.
3. Open the visuals page. `box style` switches between `full` and `corners`; `box fill` adds a faint fill in the ESP draw.
4. Press `export config` on the config page. `settings.export.json` appears beside the exe and the status reads `exported config`.
5. Edit the export (set `accent` to 3), press `import config`. The status starts with `imported`, the accent row changes and the file is saved. Break the JSON and press `import config`: the status reads `import failed: not valid JSON` and nothing changes.
6. Open a replay with damage. Under **damage dealt vs taken** the **side scoreboard** shows one row per side with `hits taken`, `damage dealt`, `downs` and `k/d`, plus the note that the trace has no player ids. At 360 px the table stays inside the screen.

`combat-wraith-tests` covers the accent palettes, rgb clock and hold, the box geometry, clamps for the new keys and export/import for good, missing, corrupt, blockless and out-of-range files. `combat-wraith-replay-test` adds 11 scoreboard checks (270 total). `tools/replay_browser_test.js` checks the scoreboard at desktop and 360 px. `tools/test_theme_default.py` guards the accent picker, the rgb clock and both buttons. The real game and a live trace were not run on this host.

## Overlay toggle key and biggest drop (1.2.57)

1. Open the config page. The keys card has four chips: `menu key`, `aim key`, `trigger key` and `overlay key`; the last one starts as `F8`.
2. Click `overlay key`, press a key, and the chip shows that key. Press `save settings`; `settings.json` carries `overlay_key`.
3. Press the overlay key in the overlay: the ESP boxes, the radar, the HUD and the test targets disappear and the overlay stays attached; press it again to bring them back. `INSERT` still opens the menu while hidden.
4. Run `combat-wraith.exe --settings-check`. A clean file exits 0 and the key line ends with `overlay 0x77`. Set `overlay_key` to `menu_key` and the check exits 6 with `menu_key and overlay_key share 0x2D`.
5. In the replay, find the **biggest drop** card under the death recap. It names the side and slot, the hp and the window (`Blue 2 lost 90 hp between 2 s and 3 s.` on the fixture), and **Jump to** moves the frame and the clock to the drop.
6. **Check my setup** shows `biggest drop` with `ready: blue 2 -90 hp at 3 s`, or `missing: no health drop` on a trace without a same-side pair. The card stays inside 360 px.

## What this round tested

- The replay test built with g++ 13.3.0 and passed 171 checks. CMake and ctest are not installed on this host, so the portable replay test and the help CLI were compiled directly.
- `combat-wraith-replay-test`: the 171-check suite, including the comeback count, the tie, a lead that never changes, an even damage lead, the no-damage state, the doctor row, the jump button and the sampled health control strip.
- `tools/replay_browser_test.js` in Chromium 1259 at 1440x900, 390x844 and 360x800. It checked the comeback card, its note, the doctor row, the sampled control note, the swing card, the control strip, the doctor retry, the 360 px layout and the page error list. The page used a mock release response (`v99.0.0` and a 404), so no real network call was made.
- `tools/check_english.py` (92 files), `tools/check_ui_style.py` (49 source files), `tools/check_action_pins.py` and `tools/check_workflow_hygiene.py` passed. `tools/check_readme_truth.py` passed against a help CLI built at 1.2.48.
- The speed result: 20,000 frames with 8 players per frame built in 1587 ms, under the 2000 ms test limit.
- The three README captures were taken from the generated page at 1440x900, 390x844 and 360x800, with the comeback card visible. Each is a full-page capture at that viewport, not a crop.

## What this round did not test

- The Windows `.exe` was not run on this host. CMake and the Windows build were not run on this host. The Windows workflow runs the native tests, `--version` and `--help` against the built file before it publishes. The overlay was not run in Windows.
- The native `--shot` mode renders the menu pages only. The replay is generated HTML, so its captures come from Chromium at the three viewports above.
- No real Combat Master match or real game trace was recorded. The tests use generated traces.
- The real GitHub release call from the page was not made. The browser test replaces `fetch`.
- Windows SmartScreen, the overlay window and the aim path were not touched or tested.

## Longest lead (1.2.46)

1. Open a replay with damage.
2. Find **longest lead** in section 03.
3. The card names `blue N s` or `red N s`, the start and end time, and the
   share of the recorded trace. The card uses the same recorded clock as the
   time in lead card, so a pause adds no time.
4. Open **Check my setup**. The `longest lead` row shows the same side and
   seconds.
5. Use a trace with no damage. The card says `none`, the note says no side
   held the lead, and the doctor row says `missing: no damage`.
6. Set the window to 360 px. The card stays inside the screen and the page
   does not scroll sideways.

The native check covers the value, the large number, the empty state and the
doctor row. The Chromium check covers the 360 px card.

## Event list and loop playback (1.2.50)

1. Open a replay with at least one hit and one down.
2. Find the **events** card under the bookmarks row. Each recorded event is a row with its time and side (`2.0 s`, `blue hit`).
3. Click a row. The frame and the clock jump to that event, and the row shows as the current one.
4. Press `all`, `hits` and `downs`, or press `E` on the focused stage to cycle them. The counter in the card reads `shown of total`, **Check my setup** shows the same `listed` and `shown` counts, and a reload keeps the last filter.
5. Press `loop` (or `L`). It stays pressed after a reload. Press Play: on the last frame the replay wraps to the first and keeps running.
6. Change the speed select to 4x and reload. The select and the frame interval (`window.__replaySpeedMs()`) keep the chosen speed.
7. In **Check my setup**, the `event list` row sits under `bookmarks`.
8. Set the window to 360 px. The event list stays inside the page and the page does not scroll sideways.

`build-replay-test.bat` builds the portable replay test alone on Windows. The browser test presses both new buttons, the `E` and `L` keys, reloads the page to prove the filter and speed survive, and waits for a real loop wrap while Play stays pressed.

## Trails and manifest export (1.2.50)

1. Open a replay with at least two frames and players on both sides.
2. Press `trails` or `T` on the focused stage. The button stays pressed and the lines of both sides are drawn from the first frame to the current one. The stage reports the trail point count in `data-trails`; each step forward adds points.
3. Press `T` again. Trails turn off and `data-trails` reads `0`. The active button takes the RGB accent hue while trails are on.
4. Save a bookmark with `B`, then press `export` (or `X`). The browser downloads `combat-wraith-replay-<frames>-frames.json` and the bar reads `manifest saved · 1 bookmark`.
5. Open the file: `app` is `combat-wraith`, `version` matches **Check my setup**, `frames` and `duration_s` match the facts row, `current` matches the frame and clock, and `bookmarks` and `events` match the chips and the event list.
6. Open `keys` (`?`). The list names `t` (show movement trails) and `x` (download a replay manifest); the shortcuts line below the bar names `T` and `X`.

`src/replay_test.cpp` holds 19 checks for the two features and the keys (259 total). `tools/replay_browser_test.js` presses both buttons and keys, reads the trail point count, and downloads the manifest twice (button and `X`), comparing every field.

## Event search and copy shown (1.2.60)

1. Open a replay with at least one hit and one down.
2. Type `down` in the `search` box of the events card. Only down rows stay visible, the card reads `1 of 2` with `data-query="down"`, and the hit row is hidden.
3. Press `copy shown`. The status reads `events copied · 1 event`, and the button carries `data-copied="true"` and `data-rows="1"`.
4. Press `clear`. The box empties and both rows show again. Focus the stage and press `/`: the search box takes focus. Type text with no match (`zzz`): the empty line says `no events match "zzz"` and `copy shown` is disabled. Press `Escape` inside the box to clear it.
5. Press `hits`, then type `blue hit`: one hit shows. Press `downs`: `0` shows, the empty line says `no events match "blue hit"`, and `copy shown` is disabled. Press `all` and `clear`.
6. Set the window to 360 px: the toolbar wraps inside the events card and the page does not scroll sideways.

The portable C++ suite checks the search/copy controls and the shortcuts line naming `/`. The Chromium test drives the search, clear, `/`, Escape, empty state, copy and every filter combination, and checks the 390 and 360 px layouts.

## Movement and top zone (1.2.61)

1. Open a replay where players move. In the space section, find the **movement** card under **closest fight**. The head names both sides (`blue 5 · red 2 units` on the walking fixture), the note names the fastest step and the averages, and **Jump to** moves the frame and clock to that step.
2. A trace where no player moves says `No player moved between recorded frames.`; a trace with one side per frame says `No side kept the same living players across two frames.`. Both show the `movement` row in **Check my setup** as `missing: no movement between frames`.
3. Find the **top zone** card under **movement**. The head names one cell per side with seconds (`blue I1 1 s · red P16 1 s`), columns A to P and rows 1 to 16. **Check my setup** shows the same `top zone` row. A trace with no player time says `no zones` and `missing: no zones`.
4. At 360 px both cards and the **Jump to** button stay inside the screen.

The movement sum counts a step only when both frames hold the same number of players on that side and the matched slot is alive in both; the trace has no player ids, so the total is a lower bound. The zone grid uses the same 16 by 16 bounds as the map cells and counts time only from living recorded positions, not objectives.

## Longest quiet gap, PNG snapshot and aim toggle (1.2.59)

1. Open a replay with events. Find the **longest quiet gap** card under the worst streak card. The head reads `N s quiet` and the note names the window (`No recorded hits or downs between 0 s and 2 s.` on the fixture).
2. Click **Jump to**: the frame and the clock move to the first quiet frame. A trace with no events says `No recorded hits or downs in this trace; the whole trace from 0 s to 4 s is quiet.`; a trace with fewer than two frames says `Fewer than two frames in this trace.`.
3. Open **Check my setup**. The `quiet gap` row shows `ready: N s from A s to B s`, or `missing: no gap` on an empty trace.
4. Press `snapshot` (or `P`). The browser downloads `combat-wraith-replay-<frames>-frames-frame-<n>.png`, the bar reads `snapshot saved · frame N`, and the file opens as a PNG of the stage.
5. Open the menu aim page. The aim card has a sixth row `aim toggle`; turning it on makes the aim key latch on and off on each press instead of being held. The switch saves as `aim_toggle` and `--settings-check` accepts it as a known key.
6. Set the window to 360 px. The quiet gap card stays inside the page and the page does not scroll sideways.

## Bookmark labels and down navigation (1.2.62)

1. Open a replay and press `B` on frame 3. Press `label` on the bookmark chip, type `clutch`, press Enter. The chip reads `2.0 s · clutch`, the button reads `edit`, and the bookmark row in the event list reads `bookmark · clutch`.
2. Reload the page: the chip still reads `2.0 s · clutch`. Press `label`, type a 60-character string: the field stops at 40. Press Escape: the old label stays. Press `label`, clear the field and press Enter: the chip returns to `2.0 s`.
3. Press `export`: the manifest's bookmark object has `"label"` with the saved text. Press `report`: the bookmarks table has a `label` column.
4. From frame 1 press `Next down` (or `.`): playback jumps to the recorded down frame, skipping hits. `Prev down` and `Next down` are disabled at the ends; `,` jumps back; `Home` and `End` still work.
5. Open `keys` (`?`): the list names `, / .` as previous or next recorded down.

## Drill plan

1. Open the replay page and scroll to the **drill plan** card under **space**.
2. The head reads the drill count and profile (`4 drills · sens 30 · fov 90` by default). Change sensitivity (1-100) and FOV (60-120): the values clamp, update the head and **Check my setup**, and survive a reload.
3. Each drill names its duration, the recorded reason and a **Jump to ... s** button. Clicking the button moves the stage, frame counter and clock to the source frame.
4. **copy plan** copies the profile and drill rows to the clipboard and reports `plan copied · N drills`; a failed copy says `copy failed`.
5. A trace with no supporting metric shows `No drill plan yet` and **Check my setup** shows `missing: no drills`.
6. The card must fit 390 px and 360 px with no sideways scroll.

## Look and layout

1. Open the menu. The top edge has a 3 px accent strip, the brand tile shows a W mark, and the page title is 24 px with a small accent tick on its left.
2. The selected rail row has a soft accent fill and a 3 px accent bar. Switch pages: the bar slides to the new row while the page body fades in over 180 ms.
3. A selected segment cell, the primary button and an on switch use the accent fill with dark text. Off switches use a dark track with a muted knob.
4. The footer shows the three binds as keycaps on the same line as `made by ezur`: `INSERT menu`, `MOUSE2 aim`, `MOUSE5 trigger`. On the crosshair page the shape card ends above this line.
5. Open the replay page. The section nav links jump to replay, damage, health, lead, events, roster, drills and setup. The skip link appears on the first Tab press.
6. Scroll down: the scrubber bar with the frame, clock and status stays at the top. The button bar is split into playback, jump, view, export and help groups, and `Play` is the white primary button.
7. The footer ends with a `back to top` link. The page still fits 360 px with no sideways scroll.
8. In the overlay, the HUD pill has a status edge bar, the aim FOV circle is a segmented ring, the radar has two range rings and dark rings around player dots, and the ESP boxes and distance text have dark edges.

## Menu polish (1.33.0)

1. Open the menu. Every card has a hairline under its header row, the rail has a small `pages` label at the top and a hairline above the simple / advanced switch, and the footer has a hairline above the keycaps.
2. Hover a button: it lifts one pixel while the click area stays the same. Hold a slider: the knob grows and the value chip border turns to the accent color.
3. Open the update page. The `status` row is a pill with a dot and a short word (`checking...`, `up to date`, `update available` or `unknown`). The download button is the accent button. While a download or unpack runs, a moving bar shows under the text. The three-step strip at the bottom reads `1 check`, `2 verify`, `3 install`, with a green dot for done, amber for running, red for failed and dim for waiting.
4. Open the visuals page in advanced mode. The `box style` label sits on the left and the `full` / `corners` segment sits on the right, so the label is readable.
5. Run `combat-wraith.exe --shot menu.png --page 6` and `--page 0`: the PNGs match the new look.

## Simple / Advanced in every UI (1.34.0)

1. Open the menu. The header shows a `simple` / `advanced` switch next to the brand, and the rail bottom shows a `<` / `>` page pager. Click `advanced`: the rail lists every page and the choice is saved (`ui_mode`). Click `simple`: the rail lists visuals, aimbot and config only.
2. In simple mode, when a newer release exists, the rail shows the `update` button above the divider. Click it: the menu turns advanced mode on and opens the update page.
3. Open a replay page. The header shows a `simple` / `advanced` switch and the page opens in simple mode: the stage, playback, events, roster, damage per second, team health, map control, death recap, damage share, damage trade and scoreboard show; the setup check, the drill plan, the deep cards and the `lead`, `drills`, `setup` nav links are hidden.
4. Click `advanced`: every card, the setup check and the drill plan show. Reload the page: the choice is saved in `localStorage` as `cw-mode` and stays.
5. Click `simple`: the deep cards hide again and the choice is saved.

## Tuning page (1.35.0)

1. Open the menu in advanced mode and pick `tuning` in the rail (page 9). The `aim` card shows `aim point` (`head` / `body`), `switch delay` (0..1000 ms) and `start delay` (0..500 ms); the `esp` card shows `snapline from` (`bottom` / `center` / `top`) and `health text`; the `world` card shows `fov only aim` and `radar north up`.
2. Click `body`: the aim uses the body point. Click `head`: it uses the head point again.
3. Set `switch delay` to 300 ms: while aiming, the locked target holds for 300 ms before switching to a closer one; a dead or out-of-range target drops at once.
4. Set `start delay` to 200 ms: the aim waits 200 ms after the aim key goes down before it moves.
5. Click `center` or `top` in `snapline from`: the snaplines start at the crosshair or the top edge instead of the bottom.
6. Turn on `health text`: the health number shows above the box. Turn on `fov only aim`: the FOV circle shows only while the aim key is active. Turn on `radar north up`: the radar keeps fixed world axes and the facing marker turns with the yaw.
7. Open the aimbot page and drag the trigger `delay` slider at 150%: the value lands at the same fraction as at 100%.
8. `combat-wraith.exe --shot tuning.png --page 9` renders the tuning page. `--page 10` is rejected.

## Aim offset, smooth variation and head dot (1.36.0)

1. Open the menu in advanced mode and pick `tuning` in the rail (page 9). The `aim` card shows `aim point`, `switch delay`, `start delay`, `aim offset` (-40..40 px) and `smooth variation` (0..50 %); the `esp` card shows `snapline from`, `health text` and `head dot`.
2. Set `aim offset` to 20 px: the aim sits a little lower than the target point. Set it to -20 px: the aim sits a little higher. Set it back to 0: the aim returns to the point.
3. Set `smooth variation` to 25 %: the aim speed changes a little each tick, so the path is not a perfect line. Set it back to 0: the smoothing is fixed again.
4. Turn on `head dot`: a small dot shows on every enemy head. Turn it off: the dot hides.
5. Turn on `health text` and turn off `health bar`: the health number still shows above the box.
6. Open the radar page: the `world` card shows `fov circle`, `fov only aim` and `radar north up`. The tuning page no longer lists the two world rows.
7. `combat-wraith.exe --shot tuning.png --page 9` renders the tuning page; `--page 2` renders the radar page.
8. Run `combat-wraith-update-test.exe`: the apply and rollback checks pass while the test polls the helper log, and a busy log file never stops the helper.

## Trigger toggle, trigger jitter and radar fix (1.37.0)

1. Open the menu in advanced mode and pick `aimbot` in the rail (page 1). The `aim` card shows `aimbot`, `method`, `fov`, `smooth x`, `smooth y`, `aim toggle` and `priority`; the `trigger` card shows `triggerbot`, `trigger toggle`, `pixel radius`, `delay` and `jitter`.
2. Turn on `trigger toggle`: press the trigger key once and the trigger stays on while a target is under the crosshair; press it again and the trigger stops. Open the menu or press panic: the latch drops.
3. Set `jitter` to 100 ms: each shot waits the delay plus a random 0..100 ms, so the click timing is not fixed. Set it back to 0: the delay is fixed again.
4. Open the tuning page (page 9): the `aim` card now also shows `max step` and `deadzone`; the aim page no longer lists them.
5. Open the radar with a player near the corner of the range: the dot stays inside the round radar instead of sitting outside the circle.
6. `combat-wraith.exe --shot tuning.png --page 9` renders the tuning page; `--page 1` renders the aim page.

## Box thickness, radar mates and reset settings (1.38.0)

1. Open the menu in advanced mode and pick `visuals` in the rail (page 0). The `elements` card shows `box thickness` (1..4 px) under `box style` and `max distance` at the bottom; the old `limits` card is gone.
2. Set `box thickness` to 4: the box lines get thicker; set it back to 2: the old 1.6 px line and 2.4 px locked line come back.
3. Open the radar page (page 2): the `world` card shows `fov circle`, `fov only aim`, `radar north up` and `radar mates`. Turn on `radar mates` with the team filter on: teammates show on the radar as small green dots.
4. Open the info page (page 5). Click `reset settings`: the button arms and the status reads `click reset again to clear every setting`. Click it again: every setting goes back to its default and the status reads `settings reset to defaults`. The simple / advanced view mode stays. Click the button once and open another page: the button disarms.
5. Close the menu: the settings file is written, so the changes survive a crash or a kill.
6. `combat-wraith.exe --shot visuals.png --page 0` renders the visuals page; `--page 2` renders the radar page; `--page 5` renders the info page.

## Aim prediction, health bar options and radar shape (1.39.0)

1. Open the menu in advanced mode and pick `tuning` in the rail (page 9). The `aim` card shows eight rows, including `prediction` (0..200 ms). Set it to 100: the aim leads a moving target by its speed times 0.1 s. Set it back to 0: the aim points at the target itself again.
2. The tuning `esp` card shows `snapline from`, `health text`, `health side` (`left` / `right`) and `bar thickness` (1..5 px). Pick `right`: the health bar moves to the right side of the box. Set `bar thickness` to 5: the bar gets wider; set it back to 3: the old 3 px bar comes back.
3. Open the visuals page (page 0). The `elements` card uses 28 px rows and now also shows `head dot` and `head size` (2..8). Turn `head dot` on and set `head size` to 6: the dot on every enemy head gets bigger; 4 keeps the old dot.
4. Open the radar page (page 2). The `world` card shows `fov circle`, `fov only aim`, `radar north up`, `radar mates`, `radar square` and `dot size` (2..8 px). Turn `radar square` on: the radar frame becomes a square with grid lines and a dot in the corner stays inside the square. Set `dot size` to 5: the radar dots get bigger; 3 keeps the old dots.
5. Run `combat-wraith.exe --settings-check`: the file carries `aim_prediction`, `health_side`, `health_thickness`, `head_dot_size`, `radar_square` and `radar_dot_size`, and the check names no clamped value.
6. Open the profiles page (page 10). Click the name field, type `main`, click `save profile`: the status reads `saved profile main` and the list shows `main` with `load` and `delete`. Click `load`: the status reads `loaded profile main`. Click `delete`: the row goes away. Profiles live in `settings.json` under `profiles`, so a normal save keeps them.
7. `combat-wraith.exe --shot tuning.png --page 9` renders the tuning page; `--page 0` renders the visuals page; `--page 2` renders the radar page; `--page 10` renders the profiles page.

## Box corners, fill strength, target limits and radar corner (1.40.0)

1. Open the menu in advanced mode and pick `esp` in the rail (page 11). The `targets` card shows `max targets` (0..32), `hide dead`, `fade with distance` and `distance unit` (`m` / `ft`); the `box and lines` card shows `corner size` (10..60 %), `fill strength` (5..60 %) and `snapline width` (1..4 px).
2. Set `max targets` to 3: only the three nearest enemies get a box. Set it back to 0: every enemy gets a box again.
3. Turn on `hide dead`: a downed player with zero health is skipped. Turn on `fade with distance`: far players fade to 0.35 alpha at max distance while a locked target stays solid.
4. Pick `ft` in `distance unit`: the distance text and the offscreen arrows show feet. Pick `m`: meters come back.
5. Set `corner size` to 60: the corner brackets get long; 28 keeps the old corners. Set `fill strength` to 40: the box fill gets stronger; 11 keeps the old fill. Set `snapline width` to 4: the snaplines get thick; 1 keeps the old line.
6. Open the tuning page (page 9): the `esp` card `health side` segment now has four cells (`left`, `right`, `top`, `bottom`). Pick `top` or `bottom`: the health bar sits above or below the box and fills from the left.
7. Open the radar page (page 2): the `world` card shows `corner` (`left`, `right`, `top`, `bottom`) and `radar background`. Pick `top` and `right`: the radar moves to the top right corner. Turn `radar background` off: the dark fill and the inner grid or rings go away.
8. Run `combat-wraith.exe --settings-check`: the file carries `corner_size`, `box_fill_alpha`, `max_targets`, `hide_dead`, `fade_distance`, `distance_unit`, `snapline_width`, `radar_corner` and `radar_bg`, and the check names no clamped value.
9. `combat-wraith.exe --shot esp.png --page 11` renders the esp page; `--page 2` renders the radar page; `--page 9` renders the tuning page.

## Enemy colour, aim range, aim activation, aim curve and ESP preview (1.41.0)

1. Open the menu in advanced mode and pick `esp` in the rail (page 11). The `box and lines` card now shows `corner size`, `fill strength`, `snapline width` and `enemy color` (`team`, `red`, `green`, `cyan`, `white`, `rgb`). Pick `green`: the preview box under the card turns green. Pick `rgb`: the preview cycles the hue. Pick `team`: the old team rule comes back.
2. The `preview` card under the box card draws the box, fill, corners, health bar, head dot, snapline and distance text with the current settings. Turn `snaplines` on and pick `top` in `snapline from` on the tuning page: the preview line starts above the box.
3. Open the tuning page (page 9). The `aim` card has nine rows and the new `aim distance` slider (0..1000 m) with the note `0 m uses the max distance`. Set it to 120: the aim and the trigger only pick targets inside 120 m. Set it back to 0: the ESP max distance is the cap again.
4. Open the aim page (page 1). The `aim` card has nine rows: the preset segment is row 0, then `aimbot`, `method`, `fov`, `smooth x`, `smooth y`, `activation` (`hold`, `toggle`, `either`, `always`), `priority` and `aim curve` (0..100 %). Pick `either`: the aim works while the aim key or the trigger key is down. Pick `always`: the aim works without a key. Pick `hold`: the old hold rule comes back.
5. Set `aim curve` to 60: the aim path bends a little while the target is far and straightens as the aim gets close. Set it back to 0: the path is a straight line again.
6. Open the visuals page (page 0). The `elements` card now shows `health text` next to `health bars`; the tuning page no longer lists it. Pick `bottom` in `health side` on the tuning page: the distance text moves below the bar, and the health number moves above a `top` bar.
7. The aim still skips a downed player when health reads, and a sticky target drops at once when it dies; the existing tests cover both.
8. Run `combat-wraith.exe --settings-check`: the file carries `esp_color`, `aim_distance`, `aim_mode` and `aim_curve`, and the check names no clamped value.
9. `combat-wraith.exe --shot esp.png --page 11` renders the esp page with the preview; `--page 1` renders the aim page; `--page 0` renders the visuals page; `--page 9` renders the tuning page.

## Aim line, target marker, smoothing curves, trigger modes and box size (1.42.0)

1. Open the menu in advanced mode and pick `extras` in the rail (page 12). The `aim and trigger` card shows `aim line`, `line from` (`bottom`, `crosshair`, `top`), `line width` (1..4 px), `target marker`, `smoothing` (`linear`, `exp`, `smooth`, `ease`) and `trigger on entry`; the `overlay` card shows `box height` (50..150 %), `box width` (50..150 %), `box offset` (-40..40 px), `text size` (10..24 px), `fov thickness` (1..4) and `fov fill`.
2. Turn on `aim line` and pick `crosshair`: a gold line runs from the crosshair to the locked aim point while the aim is active. Pick `bottom` or `top`: the line starts at the bottom or the top edge.
3. Turn on `target marker`: a 12 px gold ring with four ticks sits on the locked aim point (head or body, per `aim point`).
4. Pick `exp`, `smooth` or `ease` in `smoothing`: the aim moves a different share of the error each tick. Pick `linear`: the old rule comes back.
5. Open the aim page (page 1). The trigger card row 1 is now the `trigger mode` segment (`hold`, `toggle`, `always`). Pick `always`: the trigger fires without a key. Pick `toggle`: the trigger key turns it on and off. Pick `hold`: the old hold rule comes back.
6. Turn on `trigger on entry`: the trigger fires once when a target enters the trigger box and stays quiet while it stays inside.
7. Set `box height` to 150 and `box width` to 150: the box grows. Set `box offset` to 20: the box moves down while the head dot stays on the head. Set `text size` to 22: the distance and health numbers grow and the health number moves up so it never overlaps the box.
8. Set `fov thickness` to 3 and turn on `fov fill`: the FOV ring gets thick and a faint disc fills it.
9. Open the esp page (page 11): the preview follows the box size, box offset and text size.
10. Run `combat-wraith.exe --settings-check`: the file carries `aim_line`, `aim_line_from`, `aim_line_width`, `target_marker`, `aim_smooth_mode`, `trigger_mode`, `trigger_entry`, `box_height`, `box_width`, `box_offset_y`, `text_size`, `fov_thickness` and `fov_fill`, and the check names no clamped value.
11. `combat-wraith.exe --shot extras.png --page 12` renders the extras page; `--page 1` renders the aim page; `--page 11` renders the esp page.

## Trigger timing, aim jitter, box rounding, text scale, health colour and search (1.43.0)

1. Open the menu in advanced mode and pick `extras` in the rail (page 12). The `aim` card shows `aim line`, `line from` (`bottom`, `crosshair`, `top`), `line width` (1..4 px), `target marker`, `smoothing` (`linear`, `exp`, `smooth`, `ease`) and `aim jitter` (0..10 px); the `trigger` card shows `trigger on entry`, `react delay` (0..500 ms) and `hold time` (0..200 ms). The overlay rows moved to the new `overlay` page.
2. Set `aim jitter` to 4: the aim path gets a small random offset each tick. Set it back to 0: the old aim comes back.
3. Set `react delay` to 150: the trigger waits about 150 ms after a target enters the box before the first shot. Set `hold time` to 120: the mouse button stays down for about 120 ms per shot. Turn the trigger off while the button is down: the button goes up at once.
4. Pick `overlay` in the rail (page 13). The `box and health` card shows `box height` (50..150 %), `box width` (50..150 %), `box offset` (-40..40 px), `box rounding` (0..12 px) and `health color` (`auto`, `green`, `red`, `white`); the `text and fov` card shows `text size` (10..24 px), `text scale`, `fov thickness` (1..4) and `fov fill`.
5. Set `box rounding` to 8: the full box corners and the fill get round. Pick `corners` in `box style` on the visuals page: the brackets stay square.
6. Turn on `text scale`: the distance and health text shrink with distance (60% at max distance). Pick `green`, `red` or `white` in `health color`: the health bar and health number use that colour; `auto` keeps the old green to amber to red rule.
7. Pick `search` in the rail (page 14). Click the field and type `fov`: the list shows `fov`, `fov circle`, `fov only aim`, `fov thickness` and `fov fill` with their page names. Click `fov thickness`: the menu opens the overlay page. Type `box rounding` and press Enter: the menu opens the overlay page too.
8. Click `save settings` on the config page: the status toast shows and hides after four seconds, so it never sits over the bottom rows forever.
9. Run `combat-wraith.exe --settings-check`: the file carries `trigger_react_ms`, `trigger_hold_ms`, `aim_jitter`, `box_rounding`, `text_scale` and `health_color`, and the check names no clamped value.
10. `combat-wraith.exe --shot overlay.png --page 13` renders the overlay page; `--shot search.png --page 14 --query fov` renders the search page with results; `--page 12` renders the extras page.

## Trigger cooldown and hit chance, aim overshoot and stickiness, box outline and text outline (1.44.0)

1. Open the menu in advanced mode and pick `extras` in the rail (page 12). The `aim` card shows `aim line`, `line from` (`bottom`, `crosshair`, `top`), `line width` (1..4 px), `target marker`, `smoothing` (`linear`, `exp`, `smooth`, `ease`), `aim jitter` (0..10 px) and `aim overshoot` (0..30 %); the `trigger` card shows `trigger on entry`, `react delay` (0..500 ms), `hold time` (0..200 ms), `shot cooldown` (0..1000 ms) and `hit chance` (0..100 %).
2. Set `shot cooldown` to 300: the trigger waits about 300 ms after a shot before the next one. Set `hit chance` to 50: about half of the ready shots fire and the rest skip to the next tick. Set `hit chance` back to 100: every ready shot fires.
3. Set `aim overshoot` to 20: on a big snap the crosshair can pass the target by about 20 % and correct back on the next tick. Set it back to 0: the old aim comes back.
4. Pick `tuning` in the rail (page 9). The `aim` card shows `aim stick` (0..300 %) as its last row and the `esp` card shows `snapline from` and `health side`. Set `aim stick` to 150: the locked target stays while it is inside 1.5 times the FOV, so the aim does not flick at the edge. Set it back to 100: the target drops at the FOV edge.
5. Pick `overlay` in the rail (page 13). The `box and health` card shows `box height`, `box width`, `box offset`, `box rounding`, `box outline`, `health color` and `bar thickness`; the `text and fov` card shows `text size`, `text scale`, `text outline`, `fov thickness` and `fov fill`.
6. Turn `box outline` off: the box lines draw alone, without the dark outline and the corner ticks. Turn `text outline` on: the distance, health and offscreen text get four dark copies around the letters. The ESP preview on the esp page follows both switches.
7. Pick `search` in the rail (page 14). Type `fov`: the first row is picked with an accent bar. Press Down twice and Enter: the menu opens the picked row's page. Type `aim stick`: the row opens the tuning page.
8. Run `combat-wraith.exe --settings-check`: the file carries `trigger_cooldown_ms`, `trigger_chance`, `aim_overshoot`, `aim_stick_pct`, `box_outline` and `text_outline`, and the check names no clamped value.
9. `combat-wraith.exe --shot extras.png --page 12` renders the extras page; `--shot overlay.png --page 13` renders the overlay page; `--shot tuning.png --page 9` renders the tuning page; `--shot search.png --page 14 --query fov` renders the search page with results.

## Pinned rows, aim axis, aim flick, trigger still, fov color and radar opacity (1.45.0)

1. Open the menu in advanced mode and pick `more` in the rail (page 14). The `more options` card shows `aim axis` (`both`, `horizontal`, `vertical`), `aim flick` (0..100 %), `trigger still`, `fov color` (`gold`, `enemy`, `white`, `cyan`) and `radar opacity` (20..100 %).
2. Pick `horizontal` in `aim axis`: the aim moves left and right only. Pick `vertical`: the aim moves up and down only. Pick `both`: the old aim comes back.
3. Set `aim flick` to 50: about half of the new target locks snap to the target on the lock tick; the rest glide in. Set it back to 0: every lock glides.
4. Turn `trigger still` on: the trigger holds the shot while you move and fires again when you stand still. Turn it off: the old trigger comes back.
5. Pick `cyan` in `fov color`: the FOV ring, its fill, the four ticks and the centre dot turn cyan. Pick `gold`: the old ring comes back.
6. Drag `radar opacity` to 50 %: the dark radar panel is about half as strong, so the game stays visible under it. Drag it back to 100 %: the old panel comes back.
7. Pick `search` in the rail (page 15). Every result row has a star at the right edge. Click the star on the first row: the row is pinned, the status says `pinned <row>` and the star fills. Clear the field: the pinned row shows first and the results card says `pinned rows show first; click a star to pin or unpin`. Click the star again: the row unpins and the status says `unpinned <row>`. A click on the row itself still opens its page.
8. Run `combat-wraith.exe --settings-check`: the file carries `aim_axis`, `aim_flick`, `trigger_still`, `fov_color` and `radar_opacity`, and the check names no clamped value. The `favorites` list sits at the top level of `settings.json` and survives a settings save.
9. `combat-wraith.exe --shot more.png --page 14` renders the more page; `--shot search.png --page 15 --query fov` renders the search page with results; `--shot search-pins.png --page 15` renders the search page with the pinned rows first.

## Aim bones, target switch pause, trigger grounded, fov opacity and search by key (1.46.0)

1. Open the menu in advanced mode and pick `tuning` in the rail (page 9). The `aim` card `aim point` segment has five cells: `head`, `neck`, `chest`, `waist` and `legs`. Pick `neck`: the aim moves to the neck, between the head and the chest. Pick `waist` or `legs`: the aim moves below the chest. Pick `head`: the old aim comes back. A file with `"aim_point": 1` still aims at the chest.
2. Pick `more` in the rail (page 14). The `aim` card shows `aim axis`, `aim flick` and `switch pause` (0..300 ms). Set `switch pause` to 200: when the locked target changes, the aim waits about 200 ms before it moves to the new target. Set it back to 0: the aim moves at once.
3. The `trigger and look` card shows `trigger still`, `trigger grounded`, `fov color`, `fov opacity` (20..100 %) and `radar opacity` (20..100 %). Turn `trigger grounded` on: the trigger holds the shot while you jump or fall and fires again on the ground. Turn it off: the old trigger comes back.
4. Drag `fov opacity` to 50 %: the FOV ring, its fill, the four ticks and the centre dot fade to about half. Drag it back to 100 %: the old ring comes back.
5. Pick `search` in the rail (page 15). Type `aim_flick`: the first row is `aim flick`. Type `trigger_cooldown_ms`: the first row is `shot cooldown`. Type `radar_bg`: the first row is `radar background`. Type `aim_stick_pct`: the first row is `aim stick`.
6. Run `combat-wraith.exe --settings-check`: the file carries `aim_switch_ms`, `trigger_ground` and `fov_opacity`, and the check names no clamped value.
7. `combat-wraith.exe --shot more.png --page 14` renders the more page with both cards; `--shot tuning.png --page 9` renders the tuning page with the five aim point cells; `--shot search.png --page 15 --query aim_flick` renders the search page with the key hit.

## Recoil pull, lock strictness, aim tremor, closest bone, radar trail, low hp mark and search highlight (1.47.0)

1. Open the menu in advanced mode and pick `more` in the rail (page 14). The `aim` card shows `aim axis`, `aim flick`, `switch pause`, `lock strictness` (100..350 %), `aim tremor` (0..5 px) and `closest bone`. Set `lock strictness` to 200: while a target is locked, another target must be about twice as close to the crosshair to take the lock. Set it back to 100: any closer target takes the lock again.
2. Drag `aim tremor` to 3 px: the aim wobbles a little on both axes while it moves. Drag it back to 0: the old aim comes back. Turn `closest bone` on: the aim goes to the bone point nearest the crosshair (head, neck, chest, waist or legs). Turn it off: the aim point setting comes back.
3. The `trigger and look` card shows `trigger still`, `trigger grounded`, `fov color`, `fov opacity`, `radar opacity` and `recoil pull` (0..100 %). Set `recoil pull` to 50: while the left button is held, by the trigger or by hand, the mouse moves down a little. Set it back to 0: the mouse stays still.
4. Pick `radar` in the rail (page 2). The `radar` card shows `radar`, `view cone`, `size`, `range` and `radar trail`. Turn `radar trail` on: each enemy leaves a short line of fading dots behind it on the radar. Turn it off: the old radar comes back.
5. Pick `overlay` in the rail (page 13). The `box and health` card shows `low hp mark` (0..100 %). Set it to 30: a target at or below 30 health gets a red health bar and health number that blink. Set it back to 0: the old health bar comes back.
6. Pick `search` in the rail (page 15). Type `aim_lock_pct`: the first row is `lock strictness`. Type `low_hp`: the first row is `low hp mark`. Click a result or press Enter: the menu opens the page and draws an accent outline around that row for about 1.6 s.
7. Run `combat-wraith.exe --settings-check`: the file carries `aim_lock_pct`, `aim_tremor`, `aim_closest`, `recoil_pull`, `radar_trail` and `low_hp`, and the check names no clamped value.
8. `combat-wraith.exe --shot more.png --page 14` renders the more page with the twelve rows; `--shot radar.png --page 2` renders the radar page with the radar trail row; `--shot overlay.png --page 13` renders the overlay page with the low hp mark row; `--shot search.png --page 15 --query aim_lock_pct` renders the search page with the key hit.

## HUD page, human timing and head ring (1.48.0)

1. Open the menu in advanced mode and pick `hud` in the rail (page 15). The `hud` card shows eight rows: `hud`, `hud corner` (`top` / `bottom`), `hud side` (`left` / `right`), `hud target`, `hud speed`, `hud keys`, `near alert` (0..100 m) and `hud scale` (80..140 %). Turn `hud` on: the status pill over the game shows again. Turn it off: the pill hides.
2. Pick `bottom` in `hud corner` and `right` in `hud side`: the preview card under the card moves the mock pill to the bottom right corner and the hint moves above the pill. Pick `top` and `left`: the pill goes back to the top left.
3. Turn `hud speed` on: the pill adds a speed line in m/s. Turn `hud keys` on: the pill adds the aim and trigger keys. Drag `near alert` to 30: when the closest enemy is inside 30 m the pill turns red and adds a near line. Drag it back to 0: the old pill comes back. Drag `hud scale` to 120 %: the pill text and padding grow by about a fifth.
4. Pick `tuning` in the rail (page 9). The `aim` card shows `aim delay var` (0..200 ms). Set it to 100: each aim start waits the start delay plus a random share of 100 ms. Set it back to 0: the fixed start delay comes back.
5. Pick `more` in the rail (page 14). The `aim` card shows `aim hold` (0..300 ms). Set it to 150: the aim keeps moving for about 150 ms after the aim key goes up. Set it back to 0: the aim stops at once.
6. Pick `extras` in the rail (page 12). The `trigger` card shows `hold variance` (0..100 ms). Set it to 50: each shot holds the button for the hold time plus a random share of 50 ms. Set it back to 0: the fixed hold time comes back.
7. Pick `visuals` in the rail (page 0). The `elements` card shows `head ring`. Turn it on: every enemy head gets a ring around the head dot and the ESP preview follows it. Turn it off: the old head dot comes back.
8. Pick `search` in the rail (page 16). Type `hud_corner`: the first row is `hud corner`. Type `aim_hold_ms`: the first row is `aim hold`. Type `trigger_hold_var`: the first row is `hold variance`. Type `near_alert`: the first row is `near alert`. Type `head_ring`: the first row is `head ring`.
9. Run `combat-wraith.exe --settings-check`: the file carries `aim_delay_var`, `aim_hold_ms`, `trigger_hold_var`, `hud_corner`, `hud_target`, `hud_speed`, `hud_keys`, `near_alert`, `hud_scale` and `head_ring`, and the check names no clamped value.
10. `combat-wraith.exe --shot hud.png --page 15` renders the hud page with the preview card; `--shot visuals.png --page 0` renders the visuals page with the head ring row; `--shot tuning.png --page 9` renders the tuning page with the aim delay var row; `--shot extras.png --page 12` renders the extras page with the hold variance row; `--shot more.png --page 14` renders the more page with the aim hold row; `--shot search.png --page 16 --query hud_corner` renders the search page with the key hit.

## Trigger tools, aim marks, team ESP and default profile (1.49.0)

1. Open the menu in advanced mode and pick `misc` in the rail (page 16). The `trigger` card shows `burst shots` (1..5), `burst pause` (0..1000 ms), `magnet` (0..100 %) and `trigger circle`. Set `burst shots` to 3: each trigger press fires three shots and then rests for the burst pause. Set `burst pause` to 400: the trigger waits about 400 ms after a burst. Drag `magnet` to 50: while the trigger is on the mouse moves a small step toward the target. Turn `trigger circle` on: a ring and four ticks show at the trigger radius around the crosshair while the triggerbot is on.
2. The `aim marks` card shows `aim offset x` (-40..40 px), `prediction dot` and `random bone`. Drag `aim offset x` to 10: the aim point moves 10 px to the right. Turn `prediction dot` on: every shown player gets a dot where the lead aim will land. Turn `random bone` on: each new lock picks a new bone.
3. The `team` card shows `team esp`. Turn it on with the team check on: teammates draw in blue boxes and blue offscreen arrows.
4. Pick `config` in the rail (page 4). The keys card has six chips: menu, aim, trigger, overlay, `panic key` and `block key`. Click the `block key` chip and press a key: the chip shows the new key. While that key is down the trigger holds the shot. Pick `binds` in the rail (page 7): the overlay card lists the `block` row.
5. Pick `profiles` in the rail (page 10). Every row has a star button. Click the star on a row: the star fills and the status says `default profile: <name>`. Click it again: the star empties and the status says `default profile cleared`. Start the app with a default profile set: the app loads it at start. Delete the default profile: the default clears too.
6. Pick `search` in the rail (page 17). Type `trigger_burst`: the first row is `burst shots`. Type `trigger_magnet`: the first row is `magnet`. Type `aim_offset_x`: the first row is `aim offset x`. Type `team_esp`: the first row is `team esp`. Type `block_key`: the first row is `block key`.
7. Run `combat-wraith.exe --settings-check`: the file carries `block_key`, `trigger_burst`, `trigger_burst_pause`, `trigger_magnet`, `trigger_circle`, `aim_offset_x`, `prediction_dot`, `aim_random_bone` and `team_esp`, and the check names no clamped value. The key line names `block 0x..`.
8. `combat-wraith.exe --shot misc.png --page 16` renders the misc page with the three cards; `--shot config.png --page 4` renders the config page with six key chips; `--shot binds.png --page 7` renders the binds page with the block row; `--shot profiles.png --page 10` renders the profiles page with the star; `--shot search.png --page 17 --query trigger_burst` renders the search page with the key hit.

## Feature hotkeys, aim 360, team colour and HUD enemies (1.50.0)

1. Open the menu in advanced mode and pick `hotkeys` in the rail (page 17). The `feature keys` card shows five chips: `esp key`, `aimbot key`, `triggerbot key`, `radar key` and `crosshair key`. Click the `esp key` chip and press a key: the chip shows the new key. Press that key in the game: the ESP switch flips once per press. The same works for the aimbot, triggerbot, radar and crosshair keys. A key capture or panic hide skips the flip.
2. Pick `misc` in the rail (page 16). The `aim marks` card shows `aim 360`. Turn it on: the aimbot ignores the FOV circle and can pick any target on screen. Turn it off: the FOV circle is the limit again.
3. The `team` card shows `team esp` and `team color` (`blue` / `green` / `cyan` / `yellow`). Pick `green`: team ESP boxes, offscreen arrows and radar mates turn green. Pick `blue`: the old blue comes back.
4. Pick `hud` in the rail (page 15). The `hud` card shows nine rows, including `hud enemies`. Turn it on: the HUD adds an `enemies N` line with the same filter as the ESP shown list. The preview card shows the line too.
5. Pick `search` in the rail (page 18). Type `esp_key`: the first row is `esp key`. Type `aim_360`: the first row is `aim 360`. Type `team_color`: the first row is `team color`. Type `hud_enemies`: the first row is `hud enemies`.
6. Run `combat-wraith.exe --settings-check`: the file carries `esp_key`, `aimbot_key`, `triggerbot_key`, `radar_key`, `crosshair_key`, `aim_360`, `team_color` and `hud_enemies`, and the check names no clamped value. The key line names the five feature keys. A file with `"esp_key": 45` exits 6 and prints `menu_key and esp_key share 0x2D`.
7. `combat-wraith.exe --shot hotkeys.png --page 17` renders the hotkeys page with the five chips; `--shot misc.png --page 16` renders the misc page with the aim 360 row and the team color segment; `--shot hud.png --page 15` renders the hud page with the hud enemies row; `--shot search.png --page 18 --query esp_key` renders the search page with the key hit.

## Clipboard config share, hold feature keys, quick save and copy report (1.51.0)

1. Open the menu in advanced mode and pick `config` in the rail (page 4). The `appearance` card shows `copy config` and `paste config` under `export config` and `import config`, and the hint reads `copy and paste share text`. Click `copy config`: the status says `copied config`. Change a slider, then click `paste config`: the status says `pasted config · saved` and the slider goes back to the copied value. Paste from an empty clipboard: the status says `paste failed: clipboard is empty`. Paste text that is not JSON: the status says `paste failed: not valid JSON`.
2. Pick `hotkeys` in the rail (page 17). The `feature keys` card shows the key cap icon and five chips; the `key mode` card shows `hold feature keys` and the note `hold keeps a switch on while the key is down`. Turn `hold feature keys` on: a bound feature key turns its switch on while the key is down and off when the key goes up. Turn it off: a press flips the switch again.
3. Pick `profiles` in the rail (page 10). The name card shows `save profile`, `quick save` and `clear name`. With no default profile, click `quick save`: the status says `star a profile first`. Star a profile, change a slider and click `quick save`: the status says `saved profile <name>` and the default profile now holds the new value. The list note reads `the star loads at start; quick save writes it`.
4. Pick `info` in the rail (page 5). The page shows a `copy report` button with the note `version and process state`. Click it: the status says `copied to clipboard` and the clipboard holds the version, pid, module, base, static block, local player, aim target, players, camera and patches.
5. Pick `search` in the rail (page 18). Type `feature_keys_hold`: the first row is `hold feature keys`. Type `copy config`: the first row is `copy config`. Type `quick save`: the first row is `quick save`. Type `copy report`: the first row is `copy report`.
6. Run `combat-wraith.exe --settings-check`: the file carries `feature_keys_hold`, and the check names no clamped value.
7. `combat-wraith.exe --shot config.png --page 4` renders the config page with the copy and paste buttons; `--shot hotkeys.png --page 17` renders the hotkeys page with the key mode card; `--shot profiles.png --page 10` renders the profiles page with the quick save button; `--shot info.png --page 5` renders the info page with the copy report button; `--shot search.png --page 18 --query feature_keys_hold` renders the search page with the key hit.

## Watermark, layout page, key check and reload (1.52.0)

1. Open the menu in advanced mode and pick `layout` in the rail (page 18). The `watermark` card shows `watermark`, `watermark fps`, `watermark clock` and `watermark spot` (`top` / `bottom`). Turn `watermark` on: a small pill with `combat-wraith 1.52.0` and the fps and local time sits at the top centre of the overlay. Pick `bottom`: the pill moves to the bottom centre. Turn `watermark fps` or `watermark clock` off: the line keeps the name and version only.
2. The `radar spot` card shows `radar offset x`, `radar offset y` and `radar crosshair`. Drag the two sliders: the radar moves away from its corner and stops at the screen edge. Turn `radar crosshair` on: two thin lines and a centre dot sit on the radar.
3. The `screen` card shows `arrow radius`, `menu scale` and `overlay fps`. Turn off-screen arrows on and drag `arrow radius` to 200 px: the arrows sit on a ring around the screen centre. Set it back to 0: the arrows return to the screen edge. Drag `menu scale` to 120 %: the whole menu grows and stays centred. Pick `30 fps`: the overlay frame counter drops near 30.
4. Pick `hotkeys` in the rail (page 17). The `key check` card reads `shared keys` `none` and `every key is used once`. Give `esp key` and `radar key` the same key: the card names `esp key + radar key` with that key and the note `two switches on one key`. Click a key chip and press delete: the chip reads `none`. Click a chip and press escape: the key stays as it was. The feature keys note reads `press a key; delete clears; 0 means no key`.
5. Pick `config` in the rail (page 4). The appearance card shows `copy config`, `paste config` and `reload config`, and the hint reads `copy, paste and reload`. Edit settings.json beside the exe, then click `reload config`: the status says `config reloaded` and the menu follows the file. Delete settings.json and click it: the status says `reload failed: no settings file`.
6. Pick `search` in the rail (page 19). Type `watermark`: the rows include `watermark`, `watermark fps`, `watermark clock` and `watermark spot` on page 18. Type `radar_cross`: the first row is `radar crosshair`. Type `menu_scale`: the first row is `menu scale`. Type `reload config`: the first row is `reload config`. Type `shared keys`: the first row is `shared keys`.
7. Run `combat-wraith.exe --settings-check`: the file carries `watermark`, `watermark_fps`, `watermark_clock`, `watermark_spot`, `radar_offset_x`, `radar_offset_y`, `radar_cross`, `arrow_radius`, `menu_scale` and `overlay_fps`, and the check names no clamped value. A file with `"menu_scale": 5` prints `menu_scale: 5 -> 80`.
8. `combat-wraith.exe --shot layout.png --page 18` renders the layout page with the three cards; `--shot hotkeys.png --page 17` renders the hotkeys page with the key check card; `--shot config.png --page 4` renders the config page with the reload button; `--shot search.png --page 19 --query watermark` renders the search page with the layout rows; `--shot layout-120-720x680.png --page 18` with `"menu_scale": 120` renders the menu at 120 %.

## Key list, profile key, health text style, distance side and radar heading (1.53.0)

1. Open the menu in advanced mode and pick `binds` in the rail (page 7). The overlay card shows `key list` as row 6, and the replay card sits above the toast. Turn `key list` on: a small dark panel near the HUD pill lists every bound key (`menu`, `aim`, `trigger`, `overlay`, `panic`, `block`, `esp`, `aimbot`, `triggerbot`, `radar`, `crosshair`, `profile`) with its key label; keys set to none are skipped. Turn the HUD off: the panel takes the corner spot alone. Turn `key list` off: the panel goes away.
2. Pick `profiles` in the rail (page 10). The name card shows the `profile key` chip. Click it and press a key: the chip shows the new key and the status says `press a key to load the next profile`. With saved profiles, press that key in the game: the next profile in name order loads and a short toast says `profile <name>`. With no saved profiles the toast says `no saved profiles`.
3. Pick `visuals` in the rail (page 0). The `health text` row is a four-cell segment `off`, `num`, `%` and `both`. Pick `%`: enemies show `100%`. Pick `both`: enemies show `100 (100%)`. Pick `off`: the health text hides. The `distance` row is a three-cell segment `off`, `bottom` and `top`. Pick `top`: the distance moves above the box, and over the health text when the health text is on top too.
4. Pick `layout` in the rail (page 18). The `radar spot` card now has four rows with `radar heading` as row 4. Turn it on and move in a match: each enemy radar dot shows a small arrow that points where the enemy moves; a standing enemy keeps its last arrow. Turn it off: the arrows go away. The `screen` card sits below it and ends above the toast.
5. Pick `search` in the rail (page 19). Type `key list`: the first row is `key list` on page 7. Type `profile key`: the first row is `profile key` on page 10. Type `radar heading`: the first row is `radar heading` on page 18. Type `health_style`: the first row is `health text`. Type `distance_side`: the first row is `distance`.
6. Run `combat-wraith.exe --settings-check`: the file carries `key_list`, `profile_key`, `health_style`, `distance_side` and `radar_heading`, the key line names the profile key, and the check names no clamped value. A file with `"menu_key": 45` and `"profile_key": 45` exits 6 and prints `menu_key and profile_key share 0x2D`.
7. `combat-wraith.exe --shot menu-binds.png --page 7` renders the binds page with the key list row; `--shot profiles.png --page 10` renders the profiles page with the profile key chip; `--shot visuals.png --page 0` renders the health text and distance segments; `--shot layout-on.png --page 18` renders the layout page with radar heading on; `--shot search-key-list.png --page 19 --query key list` renders the search page with the key list hit.

## Screen page, stream proof, hold menu key, hide crosshair while aiming and radar health (1.54.0)

1. Open the menu in advanced mode and pick `screen` in the rail (page 19). Four cards show: `capture`, `menu`, `aim view` and `radar marks`. The `capture` card shows `stream proof` with the note `off lets obs and discord see the overlay`. Keep it on: OBS and screenshots do not show the overlay. Turn it off: capture tools see the overlay again.
2. Turn `hold menu key` on: the menu shows only while the menu key is held and closes when the key goes up. Escape or panic keeps it closed until the key is released and pressed again. Turn it off: the menu key toggles like before.
3. Turn `hide crosshair` on and hold the aim key in a match: the custom crosshair goes away while the aim key is down and comes back on release. Turn it off: the crosshair stays.
4. Turn `radar health` on: each enemy radar dot shows a thin ring that is full at 100 health, half at 50 and empty at 0, in the health colour. Turn it off: the rings go away.
5. Pick `binds` in the rail (page 7). The overlay card shows a `profile` row under `block`, and `key list` is row 7. The replay card sits below it with the hint `press ? in the replay for the full key list` and ends above the toast. Turn `key list` on: rows for features or keys that are on light up teal.
6. Pick `visuals` in the rail (page 0) with health text on and pick `both` and `distance` `top`: pick `esp` in the rail (page 11) and the preview shows the health text in its style with the distance stacked above it.
7. Pick `search` in the rail (page 20). Type `stream_proof`: the first row is `stream proof` on page 19. Type `menu_hold`: the first row is `hold menu key`. Type `crosshair_aim_hide`: the first row is `hide crosshair`. Type `radar_health`: the first row is `radar health`.
8. Run `combat-wraith.exe --settings-check`: the file carries `stream_proof`, `menu_hold`, `crosshair_aim_hide` and `radar_health`, and the check names no clamped value.
9. `combat-wraith.exe --shot screen.png --page 19` renders the screen page with the four cards; `--shot menu-binds.png --page 7` renders the binds page with the profile row; `--shot search-screen.png --page 20 --query stream proof` renders the search page with the capture hit; `--page 21` is rejected.

## Profile rename and duplicate, radar icon styles and compass bar (1.55.0)

1. Open the menu in advanced mode and pick `profiles` in the rail (page 10). The name card now has four rows: the name field, `save profile` / `quick save` / `clear name`, the `profile key` chip and the new `rename` / `duplicate` buttons. Save two profiles and click one name in the saved list: the row lights up, the name fills the field and the status says `picked <name>`.
2. Clear the name, type a new name and press `rename`: the row takes the new name, the status says `renamed <old> to <new>`, and a star on the old name follows the new name. Press `rename` with the same name: the status says `type a new name`. Press `rename` with a name that is already used: `name already used`. Press `rename` with no picked row: `pick a profile first`.
3. Pick a profile, type a free name and press `duplicate`: a copy appears in the list, the source stays, the status says `copied <old> to <new>`, and the default profile does not change. Six saved profiles and the note still end above the toast.
4. Pick `screen` in the rail (page 19). The `radar marks` card has two rows: `radar health` and `radar icon` with `dot`, `arrow` and `ring`. Pick `arrow`: enemy radar icons become arrows that follow the radar heading when it is on and point up when it is off. Pick `ring`: enemy radar icons become rings. Pick `dot`: the old filled dots come back. The health ring works with every style.
5. Pick `hud` in the rail (page 15). The card has ten rows and the new `compass` row at the bottom; the preview card still ends above the toast. Turn `compass` on: a strip at the top centre shows ticks every 15 degrees, the labels `N`, `NE`, `E`, `SE`, `S`, `SW`, `W` and `NW`, and a centre tick. In a match with ESP on, each shown enemy adds a small mark on the strip at its bearing, in the enemy colour (gold for the locked target, team colour for teammates when team ESP is on). With the watermark on the top spot the strip moves down below it. Turn `compass` off: the strip goes away.
6. Pick `search` in the rail (page 20). Type `compass`: the first row is `compass` on page 15. Type `radar_icon`: the first row is `radar icon` on page 19. Type `rename`: the first row is `rename` on page 10. Type `duplicate`: the first row is `duplicate` on page 10.
7. Run `combat-wraith.exe --settings-check`: a file with `radar_icon` 2 and `compass` true loads clean, and a file with `radar_icon` 9 clamps to 2.
8. `combat-wraith.exe --shot profiles.png --page 10` renders the profiles page with the rename and duplicate buttons; `--shot screen-on.png --page 19` renders the screen page with the radar icon segment; `--shot hud-preview.png --page 15` renders the hud page with the compass row on; `--shot search-compass.png --page 20 --query compass` renders the search page with the compass hit.

## Radar distance rings, radar sweep and target HUD (1.56.0)

1. Open the menu in advanced mode and pick `screen` in the rail (page 19). The `radar marks` card now has four rows at 24 px: `radar health`, `radar icon` (`dot` / `arrow` / `ring`), `radar rings` and `radar sweep`; the hint reads `health, icon, rings, sweep` and the card ends above the toast.
2. Turn `radar rings` on: the radar shows two rings at one third and two thirds of the range, with labels like `40 m` and `80 m` for a 120 m range. On a round radar the rings are circles; on a square radar they are square outlines. Turn it off: the rings and labels go away.
3. Turn `radar sweep` on: a teal line turns around the radar centre once every four seconds with a short fading tail. Turn it off: the sweep goes away.
4. Pick `misc` in the rail (page 16). The three cards use 26 px rows and the `aim marks` card has a fifth row, `target hud`. Turn `target hud` on: in a match a small dark pill sits below-right of the crosshair with `target <distance> m  hp <health>%` for the locked aim target, or the closest target when the aimbot is off. With no target the pill hides. Near the right or bottom screen edge the pill flips to the other side.
5. Pick `search` in the rail (page 20). Type `radar_rings`: the first row is `radar rings` on page 19. Type `radar_sweep`: the first row is `radar sweep` on page 19. Type `target_hud`: the first row is `target hud` on page 16.
6. Run `combat-wraith.exe --settings-check`: a file with `radar_rings`, `radar_sweep` and `target_hud` set to true loads clean and the check names no clamped value.
7. `combat-wraith.exe --shot screen-on.png --page 19` renders the screen page with the radar rings and sweep rows on; `--shot misc-on.png --page 16` renders the misc page with target hud on; `--shot search-radar-rings.png --page 20 --query radar rings` and `--shot search-target-hud.png --page 20 --query target hud` render the search hits.

## Radar look, target look and event log (1.57.0)

1. Open the menu in advanced mode and pick `look` in the rail (page 20). Three cards show: `radar look`, `target look` and `event log`; the hint reads `radar look, target look and event log` and the last card ends above the toast.
2. Turn `radar auto` on: the radar range follows the farthest shown dot, rounded up to 10 m and kept between 20 and 400 m. With no enemy the radar stays at 20 m. Turn it off: the range slider rules again.
3. Turn `radar range label` on: the current range like `120 m` sits at the bottom centre inside the radar. Turn `radar north mark` on: a small `N` sits on the rim at north; in rotate mode it turns with the yaw and in north-up mode it stays at the top. Turn `radar dot scale` on: a near dot keeps full size and a far dot shrinks to 55% at the edge.
4. Pick `target color` `white`, `red` or `cyan`: the locked target box, radar dot, aim line, target marker, compass mark, offscreen arrow and target pill follow it. Pick `gold`: the old look comes back.
5. Turn `target hud` on from the misc page and turn `target hud bar` on: a small health bar sits under the pill line in the health colour. Turn `target hud locked` on: the pill shows only while the aim has a locked target.
6. Turn `event log` on: press a feature key, load a profile or lock a target and a line like `esp on`, `profile main` or `aim lock 12 m` shows in the top left corner. Pick `log corner` `bottom` and `log side` `right`: the feed moves to the bottom right. Drag `log time` and `log opacity`: a line stays solid until its last second and then fades, and the whole feed follows the opacity.
7. Pick `search` in the rail (page 21). Type `radar_auto`: the first row is `radar auto` on page 20. Type `target_color`: the first row is `target color`. Type `event_log_seconds`: the first row is `log time`. Type `event_log_corner`: the first row is `log corner`.
8. Run `combat-wraith.exe --settings-check`: a file with the eleven look keys loads clean and the check names no clamped value. A file with `"target_color": 9` prints `target_color: 9 -> 3` and `"event_log_seconds": 1` prints `event_log_seconds: 1 -> 2`.
9. `combat-wraith.exe --shot look.png --page 20` renders the look page with the three cards; `--shot look-on.png --page 20` renders the look page with the switches on; `--shot search-radar-auto.png --page 21 --query radar_auto` and `--shot search-event-log.png --page 21 --query event_log` render the search hits; `--page 22` is rejected.
