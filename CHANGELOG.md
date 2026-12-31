# Changelog

## 1.73.0 - 2026-12-31

- **Repo agent round 5**: the repo agent guards pinned workflow actions and trusts context evidence by confidence, with no new CLI flags and no menu changes.
- **New check**: `workflow_pins` checks that every `uses:` action in `.github/workflows/*.yml` is pinned to a full 40-character commit SHA; the agent now runs 21 checks.
- **New action**: `fix_workflow_pin` replaces an unpinned tag or branch with the pinned SHA already used for the same action in another workflow. It honors `--agent-dry-run`, is idempotent and fails honestly when no pinned SHA exists or when workflows disagree on the SHA.
- **Sharper learning**: `effectiveRate` now blends the kind rate and its 14-day recency rate, then mixes in the context rate and its 7-day recent context rate by context confidence (`tries / (tries + 2)`). A file or check with little evidence leans on the kind rate; a file or check with a record moves faster.
- **Tests**: `src/agent_test.cpp` adds cases for `workflow_pins` and `fix_workflow_pin` (dry run, real cycle, idempotent, honest refusal when no pinned SHA exists) and for confidence-weighted context learning; the real-repo case now expects 21 checks.

## 1.72.0 - 2026-12-31

- **Repo agent round 4**: the repo agent guards workflow permissions and learns recent context outcomes faster, with no new CLI flags and no menu changes.
- **New check**: `workflow_permissions` checks that every `.github/workflows/*.yml` file declares top-level `permissions:` (least privilege); the agent now runs 20 checks.
- **New action**: `fix_workflow_permissions` adds `permissions:` with `contents: read` before `jobs:` in a workflow that lacks it. It honors `--agent-dry-run`, is idempotent and refuses honestly when the workflow has write markers (`contents: write`, `id-token: write`, `gh release`, `git push`, `npm publish` or `pull_request_target`), so it never weakens a release job.
- **Sharper learning**: new `Memory::recentContextRate` weights the newest outcomes for each `kind|context` pair with the 0.8 step decay and a 7-day half-life. `effectiveRate` now blends the kind rate, the kind recency rate, the context rate and the recent context rate, so a file or check that just worked wins again and old context losses fade. `--agent-status` text now shows confidence for each context row too.
- **Tests**: `src/agent_test.cpp` adds cases for `workflow_permissions` and `fix_workflow_permissions` (dry run, real cycle, idempotent, honest refusal on write workflows) and for recent context learning (7-day half-life, fallback, decision flip); the real-repo case now expects 20 checks. `tools/check_agent_cli.py` fixture carries top-level permissions in its workflows.

## 1.71.0 - 2026-12-31

- **Repo agent round 3**: the repo agent guards the release assets and forgets old outcomes over time, with no new CLI flags and no menu changes.
- **New checks**: `readme_assets` checks that the README release line names all six release assets (`combat-wraith.exe`, `CombatWraith-<version>-windows-x64.zip`, `offsets.default.json`, `LICENSE`, `RELEASE_NOTES.txt` and `SHA256SUMS.txt`); `release_workflow_assets` checks that `.github/workflows/windows-release.yml` still uploads all six. The agent now runs 19 checks.
- **New action**: `fix_readme_assets` rebuilds the README release asset list from `.github/version` while keeping the rest of the line. It honors `--agent-dry-run`, is idempotent and fails honestly when the release line has no `carries` list.
- **Sharper learning**: `recentRate` now weights every outcome by both the step decay (0.8 per newest step) and a time decay that halves every 14 days from the history timestamp; stamps that do not parse fall back to the step decay only. Old losses fade, so fresh wins move the score faster.
- **Tests**: `src/agent_test.cpp` adds cases for `readme_assets` and `fix_readme_assets`, `release_workflow_assets` and the 14-day time decay; the real-repo case now expects 19 checks. `tools/check_agent_cli.py` fixture carries the six release assets and the release workflow.

## 1.70.0 - 2026-12-30

- **Repo agent round 2**: the repo agent (`src/agent.hpp`, `src/agent.cpp`) gains two real checks, two safe actions and sharper learning, with no new CLI flags and no menu changes.
- **New checks**: `offsets_embedded` compares the `R"WRAITH_OFFSETS(` block in `src/offsets_default_embedded.hpp` with `offsets.json`, and `doc_links` checks that every `docs/...` path named in `README.md`, `CHANGELOG.md`, `docs/BUILD.md` and `docs/VERIFY.md` exists. The agent now runs 17 checks.
- **New actions**: `fix_workflow_token` adds `persist-credentials: false` to an `actions/checkout` step that keeps the token (under an existing `with:` block or a new one with the right indent), and `fix_offsets_embedded` rewrites the embedded offsets block from `offsets.json`. Both honor `--agent-dry-run` and are idempotent.
- **Sharper learning**: `agent-memory.json` keeps per-context stats keyed `kind|context` and a failure `streak` per kind and context (reset on a win). The score uses `base * (0.25 + 0.75 * effectiveRate)` where `effectiveRate = (2 * kindRate + recentRate + contextRate) / 4`; `recentRate` weights the newest 20 outcomes of the kind by 0.8 per step. `rate(kind)` stays the shared Laplace rate `(wins + 1) / (wins + losses + 2)`.
- **Status**: `--agent-status` text adds `confidence` (`tries / (tries + 2)`), a `contexts` list, and a streak and confidence per kind; `--agent-status --agent-json` adds `confidence`, per-kind `streak` and `confidence`, and a `contexts` object. The shared report line format is unchanged.
- **Block pruning**: a blocked action is still skipped while its check fails; once that check passes, the next cycle removes the stale block from memory. A retry that succeeds still clears its block.
- **Compatibility**: the memory schema stays version 1 with required `stats`, `blocked` and `history`; `contexts` and `streak` are optional additions, so 1.70 reads a 1.69 memory file and a 1.69 reader ignores the new fields.
- **Tests**: `src/agent_test.cpp` adds cases for context-aware choice, recency weighting, streak and confidence in text and JSON, stale block pruning, `fix_workflow_token` with and without a `with:` block, `fix_offsets_embedded`, `doc_links` and 1.69 memory compatibility; the real-repo case now expects 17 checks. `tools/check_agent_cli.py` covers the new status fields on the built exe and the portable CLI.

## 1.69.0 - 2026-12-29

- **Repo agent**: a new self-learning agent with no LLM and no chat (`src/agent.hpp`, `src/agent.cpp`) runs one loop: OBSERVE (version, tests, checks, CI, errors, deps), DECIDE (rules plus the learned success rate per action kind), ACT (safe, idempotent fixes) and LEARN (every decision and outcome in `agent-memory.json`). Its hit rate goes up over time; an action that fails twice for the same kind and context is blocked and skipped, and a success clears the block.
- **Real checks**: `version_file`, `version_readme`, `version_changelog`, `version_verify`, `readme_flags`, `readme_files`, `usage_flags`, `agent_docs`, `english`, `ui_style`, `workflow_hygiene`, `ci_workflows`, `offsets_json`, `deps_manifest` and `agent_memory`, all grounded in the repo's own gates.
- **Real actions**: `fix_version_docs` (README release line, `docs/VERIFY.md`, `CHANGELOG.md` heading), `fix_readme_flags` (README Flags list against the CLI flags), `fix_workflow_timeout` (missing job timeouts), `fix_agent_docs` (the README Repo agent section), `repair_agent_memory` (archive a broken file and start fresh) and `record_observation` (a clean repo reports `nothing to do` and still records the cycle).
- **CLI and memory**: `--agent-run`, `--agent-status`, `--agent-json`, `--agent-dry-run` and `--agent-reset-memory` work on the overlay exe and on the portable `combat-wraith-cli`; the memory file is `agent-memory.json` in the repo root. `--agent-dry-run` writes nothing and changes no memory.
- **Menu line**: the info page shows one repo agent row (`agent: fix version docs · hit rate 67% (4/6) · 1 blocked`) in the menu's own flat style, in dark and light mode; the live host reads `agent-memory.json` only when it changes. The new `docs/renders/agent-info-720x680.png`, `agent-info-light-720x680.png` and `agent-info-1440x900.png` renders show the row.
- **Tests**: a new `combat-wraith-agent-test` target (also built and run by `tests.bat`) proves the 0.5 initial rate, the score formula, the choice change after learning, the block after two failures, the skip, the block clear on success, persistence, dry run, the 200-entry history cap, memory repair and reset, status text and JSON, the real checks on temp fixtures and one real cycle on this repository. `tools/check_agent_cli.py` covers the CLI flags end to end on the built exe and on the portable CLI; `flags-test` covers the new flags and conflicts; `menu-test` covers the info page row in dark and light mode and its elision.

## 1.68.0 - 2026-12-29

- **Alerts page**: a new `alerts` page (advanced mode, page 30) sits between feedback and search and holds three cards at 24 px rows: `low hp`, `hit look` and `session`.
- **Low hp alert**: the `low hp` card holds `self hp alert` (0..100 %, `self_hp_alert`, default 0 = off: four thin bars sit on the screen edges when your health is at or below the mark), `alert frame` (`alert_frame`, default on: the four edge bars), `alert pill` (`alert_pill`, default on: a small pill near the top centre that reads `low hp 23%`) and `alert color` (`red`, `amber`, `white`, `cyan`, `alert_color` 0..3, default 0). The pill sits below the watermark and the compass when they are at the top. The event log gets one `low hp 23%` line per low health episode.
- **Hit look**: the `hit look` card holds `hit color` (`white`, `red`, `green`, `cyan`, `gold`, `hit_color` 0..4, default 0: the hit marker colour), `fade start` (0..100 %, `feedback_fade`, default 50: the solid share of the hit marker and damage number life before the fade starts), `damage rise` (0..40 px, `damage_rise`, default 18: how far the damage number rises) and `feedback outline` (`feedback_outline`, default on: off hides the dark edge behind the hit marker and the damage number).
- **Session look**: the `session` card holds `reset key` (key chip, `reset_key` 0..255, default 0 = none: one press clears the session stats and names it in the toast and the event log), `session clock` (`session_clock`, default on: off hides the clock line and the panel shrinks to two lines), `session opacity` (20..100 %, `session_opacity`, default 100) and `session scale` (80..140 %, `session_scale`, default 100: scales the panel text and padding).
- **Fixes**: hiding the overlay now clears the health map, the hit markers, the damage numbers and the low hp latch, so a health change that happened while the overlay was hidden never counts as a fresh hit when it comes back. The reset key joins the key check, `--settings-check`, the key list and the key report. The active list names `self hp alert`.
- **Layout**: the `alerts` page uses 24 px rows, so the three cards end at 270, 426 and 582, all above the status toast. The rail fits thirty-two slots at 14 px steps and `--page` accepts 0..31; search is page 31.
- **Search**: the index adds the twelve alerts rows and the aliases `self_hp_alert`, `alert_frame`, `alert_pill`, `alert_color`, `hit_color`, `feedback_fade`, `damage_rise`, `feedback_outline`, `reset_key`, `session_clock`, `session_opacity` and `session_scale`.
- **Tests**: `tests.cpp` adds `testRound168Settings` with the shared feedback fade, hit and alert colours, low hp threshold and text, session panel height, reset key edge, reset key conflict, twelve settings and defaults cases; `menu-test` covers the alerts page rows, segments, sliders, reset key chip, waiting label, the new search rows and aliases, the page step, the rail slot and the search index; `flags-test` accepts page 30 and 31 and rejects 32. The new `docs/renders/alerts-720x680.png`, `alerts-on-720x680.png` and `alerts-on-1440x900.png` renders show the page.

## 1.67.0 - 2026-12-29

- **Feedback page**: a new `feedback` page (advanced mode, page 29) sits between lock and search and holds three cards at 24 px rows: `hit marker`, `damage numbers` and `session`.
- **Hit marker**: the `hit marker` card holds `hit marker` (`hit_marker`, default off: a short mark at the crosshair when an enemy loses health), `hit style` (`x`, `cross`, `ring`, `hit_marker_style` 0..2, default 0), `hit size` (6..24 px, `hit_marker_size`, default 10) and `hit time` (100..1000 ms, `hit_marker_time`, default 220). The mark is solid for the first half of its life and then fades.
- **Damage numbers**: the `damage numbers` card holds `damage numbers` (`damage_numbers`, default off: the health drop near the enemy), `damage size` (10..24 px, `damage_size`, default 14), `damage time` (200..2000 ms, `damage_time`, default 700) and `damage color` (`white`, `red`, `green`, `cyan`, `gold`, `damage_color` 0..4, default 0). The number rises fast at first and slow at the end.
- **Session stats**: the `session` card holds `session stats` (`session_stats`, default off: a small panel in a corner shows hits, damage, downs, locks, shots and the session clock), `session corner` (`top` / `bottom` and `left` / `right`, `session_corner` 0..3, default 0 top left), `down alert` (`down_alert`, default off: adds an `enemy down 12 m` line to the event log when an enemy goes down) and a `reset stats` button that clears the counters. The panel moves below the event log and the active list when they share a corner.
- **Health map**: the renderer compares each snapshot with the last one, so a drop counts as a hit and a drop to zero counts as a down. The menu and panic clear the map and the short lived entries, so nothing stale shows when the overlay comes back.
- **Fixes**: `tests.bat` now compiles `src\modes.cpp` and `src\keys.cpp`, so the script links and runs the full native suite like CMake.
- **Layout**: the `feedback` page uses 24 px rows, so the three cards end at 270, 426 and 582, all above the status toast. The rail fits thirty-one slots at 14 px steps and `--page` accepts 0..30; search is page 30.
- **Search**: the index adds the twelve feedback rows and the aliases `hit_marker`, `hit_marker_style`, `hit_marker_size`, `hit_marker_time`, `damage_numbers`, `damage_size`, `damage_time`, `damage_color`, `session_stats`, `session_corner` and `down_alert`.
- **Tests**: `tests.cpp` adds `testRound167Settings` with the health drop, hit marker, damage number, down alert, colour, shape, session origin, session line, eleven settings and session reset cases; `menu-test` covers the feedback page rows, segments, sliders, reset button, the new search rows and aliases, the page step and the rail slot; `flags-test` accepts page 29 and 30 and rejects 31.

## 1.66.0 - 2026-12-24

- **Trigger key 2**: the `human` page `keys` card gains a second row, `trigger key 2` (key chip, `trigger_key2` 0..255, default 0 = none: a second trigger key that works like the trigger key, in hold, toggle and always modes; the aim `either` activation uses it too).
- **Aim path preview**: the `human` page gains a live `aim path preview` panel under the cards. It runs the same step, curve, strength, vertical, spring and speed cap the overlay uses from a fixed start error to the target, so the path shows how the current aim settings move.
- **Recoil return**: the `more` page `trigger and look` card gains `recoil return` (0..100 %, `recoil_return`, default 0: after the left button goes up the mouse moves back up by the pulled amount, fast at first and slow at the end, most of it back in about 250 ms; 0 keeps the crosshair where the pull left it).
- **Fixes**: the active list now names the 1.65 aim modifiers (aim once, lock one, mouse blend, loss grace, max speed, aim time, combined aim) plus aim spring, aim curve, recoil pull and recoil return; when the event log and the active list share a corner the list moves below it (top corners) or above it (bottom corners), so the two panels never overlap; the trigger key 2 joins the key check, `--settings-check` and the key report.
- **Layout**: the `human` page `keys` card has two rows and ends at 462; the preview panel sits at 470..590. The `more` page `trigger and look` card uses 24 px rows and ends at 591. `--page` stays 0..29; search is page 29.
- **Search**: the index adds `trigger key 2` and `recoil return` and the aliases `trigger_key2` and `recoil_return`.
- **UI pass**: the rail shows a page counter (`1 / 30`, `1 / 3` in simple mode); the pager arrows carry `prev` and `next` words; simple mode shows a small note under its three pages that explains the mode and switches to advanced on click; the aim path preview fits the whole path inside the panel with `start` and `target` marks, a straight guide line and a settings line (`ease out · curve 70% · strength 70% · 600 px/s` or `spring on · settle 200 ms · damping 70%`).
- **Tests**: `tests.cpp` adds `testRound166Settings` with the recoil return, aim path preview, active list corner, two settings and key report cases; `menu-test` covers the trigger key 2 chip, the preview panel with its marks and settings line, the rail page counter, the pager words, the simple mode note, the recoil return slider and the new search rows and aliases; `flags-test` is unchanged.

## 1.65.0 - 2026-12-24

- **Lock page**: a new `lock` page (advanced mode, page 28) sits between human and search and holds three cards at 24 px rows: `hold`, `limit` and `overlay`.
- **Hold**: the `hold` card holds `aim once` (`aim_once`, default off: the aim stops after it reaches the target; it starts again when the aim key is released), `lock one` (`lock_one`, default off: the aim keeps the first target of the key press and ignores other enemies), `mouse blend` (`mouse_blend`, default off: the aim only moves while you move the mouse) and `loss grace` (0..1000 ms, `loss_grace`, default 0: keep the last target for this time when it leaves the screen and block other targets during it).
- **Limit**: the `limit` card holds `max speed` (0..2000 px/s, `aim_speed`, default 0: cap the aim step speed, 0 keeps the old step) and `aim time` (0..2000 ms, `aim_time`, default 0: stop the aim correction after this time from the key press, 0 keeps it on).
- **Overlay**: the `overlay` card holds `hide unfocused` (`hide_unfocused`, default off: hide the overlay and the menu when the game window is not the front window), `active list` (`active_list`, default off: a small panel lists the enabled features), `list corner` (`top` / `bottom`) and `list side` (`left` / `right`) (`active_corner` 0..3, default 0 top left).
- **Aim priority**: the aim priority segment gains a fourth cell `combined` (`aim_priority` 0..3, default 0: score is screen distance times distance). `lock one` keeps the first target in every priority.
- **Fixes**: `mouse blend` reads raw mouse input from the overlay window, so the game cursor lock does not hide the hand move; the aim once latch, the lock one root and the loss grace timer reset on key release, menu open, panic and aimbot off; the active list panel and the hide unfocused rule skip the preview and test target modes.
- **Layout**: the `lock` page uses 24 px rows, so the three cards end at 270, 378 and 534, all above the status toast. The rail fits thirty slots at 15 px steps and `--page` accepts 0..29; search is page 29.
- **Search**: the index adds the nine lock rows and the aliases `aim_once`, `lock_one`, `mouse_blend`, `loss_grace`, `aim_speed`, `aim_time`, `hide_unfocused`, `active_list` and `active_corner`.
- **Tests**: `tests.cpp` adds `testRound165Settings` with the aim once, lock one, loss grace, max speed, aim time, mouse blend, active corner, combined priority and nine settings cases; `menu-test` covers the lock page, the new search rows and aliases, the page step, the rail slot and the four-cell priority segment; `flags-test` accepts page 27, 28 and 29 and rejects 30.

## 1.64.0 - 2026-12-24

- **Human page**: a new `human` page (advanced mode, page 27) sits between filters and search and holds three cards at 24 px rows: `ease`, `precision` and `keys`.
- **Ease**: the `ease` card holds `ease curve` (`off`, `in`, `out`, `in-out`, `aim_ease` 0..3, default 0: reshapes the aim step share; `in` is slow at the start and fast at the end, `out` is fast at the start and slow at the end, `in-out` is slow at both ends, `off` keeps the smoothing mode) and `bone blend` (0..300 ms, `bone_blend`, default 0: when the bone cycle changes bone the aim point moves from the old bone point to the new one over this time; 0 jumps at once).
- **Precision**: the `precision` card holds `precision key` (key chip, `precision_key` 0..255, default 0 = none: while the key is held the aim fov shrinks to the precision fov), `precision fov` (10..600 px, `precision_fov`, default 120: the fov while the key is held, it never grows the fov) and `close lock` (0..50 m, `close_lock`, default 0: enemies closer than this are picked even outside the fov circle; 0 keeps the fov rule).
- **Keys**: the `keys` card holds `aim key 2` (key chip, `aim_key2` 0..255, default 0 = none: a second aim key that works like the aim key, in hold and toggle modes).
- **Fixes**: the FOV ring follows the precision fov, so what you see is what the aim pick uses; the target marker, the aim line and the prediction dot follow the bone blend; the marks and the trigger follow the random bone too, because `gAimBone` now always holds the bone the aim uses; the second aim key and the precision key join the key check and `--settings-check`.
- **Layout**: the `human` page uses 24 px rows, so the three cards end at 222, 354 and 438, all above the status toast. The rail fits twenty-nine slots at 16 px steps and `--page` accepts 0..28; search is page 28.
- **Search**: the index adds the six human rows and the aliases `aim_ease`, `bone_blend`, `precision_key`, `precision_fov`, `close_lock` and `aim_key2`.
- **Tests**: `tests.cpp` adds `testRound164Settings` with the ease curve, precision fov, effective fov, bone blend, close lock, six settings and key report cases; `menu-test` covers the human page, the new search rows and aliases, the page step and the rail slot; `flags-test` accepts page 27 and 28 and rejects 29.

## 1.63.0 - 2026-12-23

- **Filters page**: a new `filters` page (advanced mode, page 26) sits between colors and search and holds three cards at 24 px rows: `target`, `dynamic fov` and `aim marks`.
- **Target**: the `target` card holds `focus downed` (`focus_downed`, default off: the aim and the trigger can pick a downed enemy), `min distance` (0..200 m, `min_distance`, default 0: skip enemies closer than this), `health filter` (`off`, `low`, `high`, `health_filter` 0..2, default 0) and `filter health` (1..100 %, `filter_health`, default 50: `low` keeps enemies at or below this health, `high` keeps enemies at or above it). The aim pick and the trigger pick use the same filter.
- **Dynamic fov**: the `dynamic fov` card holds `dynamic fov` (`dynamic_fov`, default off: the aim fov grows when the nearest enemy is closer than the range), `dynamic range` (10..200 m, `dynamic_range`, default 40) and `dynamic max` (100..300 %, `dynamic_max`, default 150: the fov at zero distance, 100 keeps the base fov).
- **Aim marks**: the `aim marks` card holds `deadzone ring` (`deadzone_ring`, default off: a small circle at the crosshair shows the aim deadzone radius) and `bone cycle` (0..2000 ms, `bone_cycle`, default 0: above 0 the aim bone steps through head, neck and chest every cycle ms; 0 keeps the picked bone).
- **Fixes**: the trigger react wait now re-rolls when the target under the crosshair changes, so a new enemy gets a fresh wait even when the box never went empty; the FOV ring follows the dynamic fov, so what you see is what the aim pick uses; the target marker, the aim line, the prediction dot and the trigger mark follow the bone cycle through one shared bone.
- **Layout**: the `filters` page uses 24 px rows, so the three cards end at 270, 402 and 510, all above the status toast. The rail fits twenty-eight slots at 16 px steps and `--page` accepts 0..27; search is page 27.
- **Search**: the index adds the nine filters rows and the aliases `focus_downed`, `min_distance`, `health_filter`, `filter_health`, `dynamic_fov`, `dynamic_range`, `dynamic_max`, `deadzone_ring` and `bone_cycle`.
- **Tests**: `tests.cpp` adds `testRound163Settings` with the target filter, nearest enemy, dynamic fov, bone cycle and nine settings cases; `menu-test` covers the filters page, the new search rows and aliases, the page step and the rail slot; `flags-test` accepts page 25, 26 and 27 and rejects 28.

## 1.62.0 - 2026-12-23

- **Colors page**: a new `colors` page (advanced mode, page 25) sits between feel and search and holds three cards at 24 px rows: `box and lines`, `marks` and `world`.
- **Box and lines**: the `box and lines` card holds `box color`, `snapline color` and `text color` (`enemy`, `white`, `cyan`, `gold`, `pink`, `box_color`, `snapline_color` and `text_color` 0..4, default 0: 0 keeps the enemy colour). The box lines and fill, the snapline and the distance text follow their own tint; the locked target keeps the target colour and mates keep the team colour.
- **Marks**: the `marks` card holds `head color` (`head_color`), `radar dot color` (`radar_dot_color`) and `offscreen color` (`offscreen_color`). The head dot and head ring, the radar dots, radar trail and heading arrow, and the offscreen arrows with their distance text follow their own tint.
- **World**: the `world` card holds `trail color` (`trail_color`), `compass color` (`compass_color`) and `rgb speed` (10..400 %, `rgb_speed`, default 100: scales the rainbow turn of the enemy colour, 100 keeps the old 6 second cycle). The ESP trail and the compass marks follow their own tint.
- **Trigger mark**: the feel page `trigger target` card gains `trigger mark` (`trigger_mark`, default off: draws the trigger target in green when the trigger sees it, a ring on the aim, head or chest point or the box outline in box mode, using the same pick as the trigger).
- **Fixes**: the aim spring now gets the scaled error, so `aim strength` and `vertical scale` below 100 no longer make it overshoot; a switch pause drops the old spring speed, so the new target starts from rest; the ESP preview follows the per-element colours.
- **Layout**: the `colors` page uses 24 px rows, so the three cards end at 246, 378 and 510, all above the status toast. The feel page trigger card now has four rows and ends at 534. The rail fits twenty-seven slots at 16 px steps and `--page` accepts 0..26; search is page 26.
- **Search**: the index adds the nine colors rows, `trigger mark` and the aliases `box_color`, `snapline_color`, `text_color`, `head_color`, `radar_dot_color`, `offscreen_color`, `trail_color`, `compass_color`, `rgb_speed` and `trigger_mark`.
- **Tests**: `tests.cpp` adds `testRound162Settings` with the element colour, rgb speed, scaled spring and ten settings cases; `menu-test` covers the colors page, the trigger mark row, the new search rows and aliases, the page step and the rail slot; `flags-test` accepts page 25 and 26 and rejects 27.

## 1.61.0 - 2026-12-23

- **Feel page**: a new `feel` page (advanced mode, page 24) sits between trail and search and holds three cards at 24 px rows: `aim pull`, `aim spring` and `trigger target`.
- **Aim pull**: the `aim pull` card holds `aim strength` (10..100 %, `aim_strength`, default 100: scales the whole aim step), `vertical scale` (0..200 %, `aim_vertical`, default 100: scales the vertical step) and `edge curve` (`soft`, `linear`, `sharp`, `aim_edge_curve` 0..2, default 0: shapes the aim edge fade). Pure helpers `wraith::aimStrengthFactor`, `wraith::aimVerticalFactor` and `wraith::aimEdgeFactor` with a curve in `src/aim_curve.hpp`.
- **Aim spring**: the `aim spring` card holds `spring` (`aim_spring`, default off: a damped spring moves the aim instead of the smooth step), `settle time` (60..600 ms, `aim_settle`, default 160) and `damping` (30..150 %, `aim_damping`, default 100: under 100 overshoots a little, 100 lands clean and over 100 drags). Pure helpers `wraith::clampAimSettle`, `wraith::clampAimDamping` and `wraith::aimSpringStep` in `src/aim_curve.hpp`; the aim loop keeps the spring speed across ticks and starts from rest on a new lock or a flick.
- **Trigger target**: the `trigger target` card holds `trigger target` (`aim`, `head`, `chest`, `box`, `trigger_target` 0..3, default 0: the trigger tests the aim point, the head, the chest or the whole screen box the ESP draws), `box slack` (0..20 px, `trigger_slack`, default 0: extra pixels around the trigger box) and `react var` (0..200 ms, `trigger_react_var`, default 0: a random extra wait on top of the react delay). Pure helpers `wraith::pickTriggerTarget`, `wraith::clampTriggerTarget`, `wraith::triggerTargetName`, `wraith::triggerReactWaitMs` and `esp::boxRect` in `src/targetinfo.hpp` and `src/esp_shape.hpp`.
- **Fixes**: the aim line, the target marker and the prediction dot now sit on the real aim bone point (neck, chest, waist and legs) instead of only head or body; the radar view cone and the radar last seen ring follow the radar colour; the HUD speed line drops its old sample when it is off; the compass hides dead players with the same rule as the ESP.
- **Layout**: the `feel` page uses 24 px rows, so the three cards end at 246, 378 and 510, all above the status toast. The rail fits twenty-six slots at 17 px steps and `--page` accepts 0..25; search is page 25.
- **Search**: the index adds the nine feel rows and the aliases `aim_strength`, `aim_vertical`, `aim_edge_curve`, `aim_spring`, `aim_settle`, `aim_damping`, `trigger_target`, `trigger_slack` and `trigger_react_var`.
- **Tests**: `tests.cpp` adds `testRound161Settings` with the aim strength, vertical scale, edge curve, aim spring, trigger react variance, trigger target, box rect and trigger pick cases plus the nine settings (load, save, reset, clamp, unknown keys); `src/menu_test.cpp` adds the feel page rows, segment, sliders and clicks, the new search rows and aliases, the page step and rail slot updates, and simple mode hiding the feel and search pages; `src/flags_test.cpp` accepts page 24 and 25 and rejects page 26.

## 1.60.0 - 2026-12-23

- **Trail page**: a new `trail` page (advanced mode, page 23) sits between fov and search and holds three cards at 24 px rows: `esp trail`, `move arrow` and `radar color`.
- **Esp trail**: the `esp trail` card holds `esp trail` (`esp_trail`, default off: a fading trail of the last body points of each enemy on the ESP), `trail dots` (3..12, `trail_dots`, default 6), `trail time` (0.5..4.0 s, `trail_time`, default 1.5) and `trail width` (1..4 px, `trail_width`, default 2). Pure helpers `wraith::clampTrailDots`, `wraith::clampTrailTime`, `wraith::trailLifeMs`, `wraith::clampTrailWidth`, `wraith::trailAlpha` and `wraith::trailSampleDue` in `src/trail.hpp`; the drawing in `drawTrailAndArrows` in `src/render.cpp`.
- **Move arrow**: the `move arrow` card holds `move arrow` (`move_arrow`, default off: a small arrow at the feet that points where the enemy walks), `arrow length` (6..20 px, `move_arrow_len`, default 10), `arrow color` (`enemy`, `white`, `cyan`, `gold`, `move_arrow_color` 0..3, default 0) and `arrow only moving` (`move_arrow_move`, default on: off shows the arrow even when the enemy stands still). Pure helpers `wraith::clampMoveArrowLen`, `wraith::moveArrowDir`, `wraith::moveArrowColor` and `wraith::moveArrowColorName` in `src/trail.hpp`.
- **Radar colour**: the `radar color` card holds `radar color` (`slate`, `teal`, `gold`, `white`, `red`, `green`, `radar_color` 0..5, default 0) and `radar frame` (`radar_frame`, default on: off hides the frame, the ticks and the grid lines). The frame, grid, ticks, rings, labels, north mark, crosshair and sweep follow the radar colour. Pure helpers `esp::radarColor` and `esp::radarColorName` in `src/esp_color.hpp`.
- **Fixes**: turning the death mark, the prediction dot or the target speed line off drops its stored samples at once, so nothing stays in memory.
- **Layout**: the `trail` page uses 24 px rows, so the three cards end at 270, 426 and 534, all above the status toast. The rail fits twenty-five slots at 18 px steps and `--page` accepts 0..24; search is page 24.
- **Search**: the index adds the ten trail rows and the aliases `esp_trail`, `trail_dots`, `trail_time`, `trail_width`, `move_arrow`, `move_arrow_len`, `move_arrow_color`, `move_arrow_move`, `radar_color` and `radar_frame`.
- **Tests**: `tests.cpp` adds `testRound160Settings` with the trail dots, trail time, trail width, trail alpha, trail sample, move arrow length, move arrow direction, move arrow colour and radar colour cases plus the ten settings (load, save, reset, clamp, unknown keys); `src/menu_test.cpp` adds the trail page rows, segment, sliders and clicks, the new search rows and aliases, and the page step and rail slot updates; `src/flags_test.cpp` accepts page 22, 23 and 24 and rejects page 25. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R108.md`.

## 1.59.0 - 2026-12-23

- **Fov page**: a new `fov` page (advanced mode, page 22) sits between view and search and holds three cards at 24 px rows: `fov circle`, `aim line` and `markers`.
- **Fov circle**: the `fov circle` card holds `fov offset x` (-400..400 px, `fov_offset_x`, default 0) and `fov offset y` (-300..300 px, `fov_offset_y`, default 0): the ring centre moves from the screen centre and the aim pick uses the same centre; `fov height` (50..150 %, `fov_height`, default 100): the ring becomes an ellipse and the aim pick uses the same shape; `aim edge` (0..100 %, `aim_edge`, default 100): the aim step fades near the ring, 100 keeps full strength everywhere. Pure helpers `wraith::clampFovHeight`, `wraith::fovRadiusY`, `wraith::fovNormDistance` and `wraith::aimEdgeFactor` in `src/aim_curve.hpp`; the pick in `src/targetinfo.hpp` and the step in `src/gameplay.cpp`; the drawing in `drawFov` in `src/render.cpp`.
- **Aim line**: the `aim line` card holds `line color` (`target`, `enemy`, `white`, `cyan`, `aim_line_color` 0..3, default 0), `line opacity` (20..100 %, `aim_line_opacity`, default 100) and `line dot` (`aim_line_dot`, default off: a dot sits on the target point). Pure helpers `esp::aimLineColor` and `esp::aimLineColorName` in `src/esp_color.hpp`.
- **Markers**: the `markers` card holds `marker size` (6..20 px, `marker_size`, default 12), `marker thickness` (1..4 px, `marker_thickness`, default 2), `arrow scale` (50..150 %, `arrow_scale`, default 100), `arrow filled` (`arrow_filled`, default on: off draws an outline only) and `radar self` (`radar_self`, default on: off hides the own facing mark on the radar). Pure helpers `esp::markerRadius`, `esp::markerLineWidth` in `src/esp_shape.hpp` and `wraith::arrowScaleFactor` in `src/offscreen.hpp`.
- **Look extras**: the view page `look extras` card gains `menu opacity` (60..100 %, `menu_opacity`, default 100): the menu surfaces fade as one piece. The card now holds five rows and ends at 582.
- **Fixes**: the radar auto range, the radar dot loop, the radar origin, the death mark, the target speed, the HUD speed and the watermark origin now use the body point, which always holds a value (it falls back to the head), instead of skipping players with no body; the radar auto range and the radar dot loop skip dead players when `hide dead` is on; the track map, the prediction samples and the speed samples drop old entries, so they never grow across matches.
- **Layout**: the `fov` page uses 24 px rows, so the three cards end at 270, 402 and 582, all above the status toast. The rail fits twenty-four slots at 19 px steps and `--page` accepts 0..23; search is page 23.
- **Search**: the index adds the twelve fov rows and `menu opacity`, and the aliases `fov_offset_x`, `fov_offset_y`, `fov_height`, `aim_edge`, `aim_line_color`, `aim_line_opacity`, `aim_line_dot`, `marker_size`, `marker_thickness`, `arrow_scale`, `arrow_filled`, `radar_self` and `menu_opacity`.
- **Tests**: `tests.cpp` adds `testRound159Settings` with the fov height, fov norm distance, aim edge, aim line colour, marker size, marker thickness and arrow scale cases, the aim pick with a moved centre and an ellipse ring, the sticky pick, and the thirteen settings (load, save, reset, clamp, unknown keys); `src/menu_test.cpp` adds the fov page rows, segment, sliders and clicks, the view page menu opacity row, the new search rows and aliases, and the page step and rail slot updates; `src/flags_test.cpp` accepts page 22 and 23 and rejects page 24. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R107.md`.

## 1.58.0 - 2026-12-23

- **View page**: a new `view` page (advanced mode, page 21) sits between look and search and holds three cards at 24 px rows: `tracking`, `readouts` and `look extras`.
- **Tracking marks**: the `tracking` card holds `radar last seen` (`radar_last_seen`, default off: a fading ring stays on the radar at the last spot of an enemy that left the shown list), `death mark` (`death_mark`, default off: a fading cross stays on the ESP at the last spot of an enemy that died or left) and `mark time` (`mark_seconds` 1..10, default 4: how long both marks live). Pure helpers `wraith::clampMarkSeconds`, `wraith::markLifeMs`, `wraith::markFadeAlpha`, `wraith::radarLastSeenAlpha` and `wraith::deathMarkAlpha` in `src/marks.hpp`; the drawing in `drawRadar` and `drawEsp` in `src/render.cpp`.
- **Readouts**: the `readouts` card holds `target speed` (`target_hud_speed`, default off: the target pill adds the target speed like `spd 4.2`), `hud fov` (`hud_fov`, default off: the HUD pill adds a `fov 60` line from the camera field of view), `hud offset x` (-400..400 px, `hud_offset_x`, default 0) and `hud offset y` (-300..300 px, `hud_offset_y`, default 0): the HUD pill moves from its corner and stops at the screen edge. Pure helpers `wraith::targetHudSpeedText` in `src/targetinfo.hpp`, `wraith::hudFovText` and `wraith::hudOrigin` in `src/hud.hpp`.
- **Look extras**: the `look extras` card holds `watermark scale` (80..140 %, `watermark_scale`, default 100: the watermark pill grows or shrinks), `menu dim` (`menu_dim`, default off: a dark scrim behind the menu), `aim fov scale` (`aim_fov_scale`, default off: the aim FOV in pixels follows the camera field of view so the angle stays the same) and `trigger distance` (0..200 m, `trigger_distance`, default 0: 0 keeps the aim range, a value caps the trigger range). Pure helpers `wraith::watermarkScaleFactor` in `src/hud.hpp`, `wraith::scaledAimFov` and `wraith::triggerRange` in `src/aim_curve.hpp`.
- **Fixes**: the compass enemy marks now use the `team_color` setting for mates; the radar auto range and the radar dot loop skip players with no body and non-finite values; `--shot --page` accepts 0..22 (the old limit was 19); the rail draws icons for the screen, look, view and search slots.
- **Layout**: the `view` page uses 24 px rows, so the three cards end at 246, 402 and 558, all above the status toast. The rail fits twenty-three slots at 20 px steps and `--page` accepts 0..22; search is page 22.
- **Search**: the index adds the eleven view rows and the aliases `radar_last_seen`, `death_mark`, `mark_seconds`, `target_hud_speed`, `hud_fov`, `hud_offset_x`, `hud_offset_y`, `watermark_scale`, `menu_dim`, `aim_fov_scale` and `trigger_distance`.
- **Tests**: `tests.cpp` adds `testRound158Settings` with the mark time clamp, mark fade, radar last seen and death mark alpha, target speed line, HUD fov line, watermark scale, HUD offset, aim fov scale and trigger range cases plus the eleven settings (load, save, reset, clamp, unknown keys); `src/menu_test.cpp` adds the view page rows, sliders and clicks, the new search rows and aliases, and the page step and rail slot updates; `src/flags_test.cpp` accepts page 22 and rejects page 23. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R106.md`.

## 1.57.0 - 2026-12-23

- **Radar look**: a new `look` page (advanced mode, page 20) sits between screen and search and holds a `radar look` card with four rows. `radar auto` (`radar_auto`, default off) makes the radar range follow the farthest shown dot with a 10% margin, rounded up to the next 10 m and clamped to 20..400 m. `radar range label` (`radar_range_label`, default off) shows the current range (`120 m`) at the bottom centre inside the radar. `radar north mark` (`radar_north_mark`, default off) draws a small `N` on the rim at north; in rotate mode it turns with the yaw. `radar dot scale` (`radar_dot_scale`, default off) shrinks a dot with distance: full size near the centre and 55% at the radar edge. Pure helpers `wraith::radarAutoRange`, `wraith::radarRangeLabel`, `wraith::radarNorthDir` and `wraith::radarDotScale` in `src/radar.hpp`; the drawing in `drawRadar` in `src/render.cpp`.
- **Target look**: the same page holds a `target look` card with three rows. `target color` (`target_color` 0..3: `gold`, `white`, `red`, `cyan`) picks the locked target highlight colour used by the ESP box, the radar dot, the aim line, the target marker, the compass mark, the offscreen arrow and the target pill. `target hud bar` (`target_hud_bar`, default off) adds a small health bar under the target pill line. `target hud locked` (`target_hud_locked`, default off) shows the pill only when the aim has a locked target. Pure helpers `esp::targetColor`, `esp::targetColorName` in `src/esp_color.hpp` and `wraith::targetHudHealthFrac` in `src/targetinfo.hpp`.
- **Event log**: the same page holds an `event log` card with five rows. `event log` (`event_log`, default off) draws a short feed of recent events in a screen corner: feature key flips (`esp on`, `radar off`), profile changes (`profile main`), panic and overlay toggles, and a new aim lock (`aim lock 12 m`). `log corner` (`top` / `bottom`) and `log side` (`left` / `right`) pick the corner (`event_log_corner` 0..3, default 0 top left), `log time` (`event_log_seconds` 2..30, default 6) sets how long a line stays, and `log opacity` (`event_log_opacity` 10..100, default 100) fades the whole feed. A line stays solid until its last second and then fades. Pure helpers `wraith::eventLogAlpha`, `wraith::eventLogOrigin`, `wraith::eventLogToggle` and `wraith::eventLogAimLock` in `src/eventlog.hpp`; the feed and the drawing in `src/render.cpp`, called from the main loop.
- **Layout**: the `look` page uses 24 px rows, so the three cards end at 270, 402 and 582, all above the status toast. The rail fits twenty-two slots at 21 px steps and `--page` accepts 0..21; search is page 21.
- **Search**: the index adds the twelve look rows and the aliases `radar_auto`, `radar_range_label`, `radar_north_mark`, `radar_dot_scale`, `target_color`, `target_hud_bar`, `target_hud_locked`, `event_log`, `event_log_corner`, `event_log_seconds` and `event_log_opacity`.
- **Tests**: `tests.cpp` adds `testRound157Settings` with the radar auto range, range label, north mark, dot scale, target colour, target HUD bar fraction, event log fade, corner origin and line text cases plus the eleven settings (load, save, reset, clamp, unknown keys); `src/menu_test.cpp` adds the look page rows, segments, sliders and clicks, the new search rows and aliases, and the page step and rail slot updates. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R105.md`.

## 1.56.0 - 2026-12-23

- **Radar distance rings**: the screen page `radar marks` card gains a `radar rings` row (`radar_rings`, default off). Two rings sit at one third and two thirds of the radar range, drawn as circles on a round radar and square outlines on a square radar, with a short label in meters (`40 m` and `80 m` for a 120 m range) on a dark pill at the top-right diagonal. Pure helpers `wraith::radarRingDistance` and `wraith::radarRingLabel` in `src/radar.hpp`; the drawing in `drawRadar` in `src/render.cpp`.
- **Radar sweep**: the same card gains a `radar sweep` row (`radar_sweep`, default off). A teal line turns around the radar centre once every four seconds with four fading tail lines behind it. Pure helper `wraith::radarSweepAngle` in `src/radar.hpp`.
- **Target HUD**: the misc page `aim marks` card gains a `target hud` row (`target_hud`, default off). A small dark pill near the crosshair shows the locked aim target when there is one, else the closest target, with distance and health (`target 12 m  hp 87%`, or `target 12 m  hp ?` when health is not readable). The pill sits below-right of the crosshair and flips side near the screen edge; it hides when there is no target. Pure helper `wraith::targetHudText` in `src/targetinfo.hpp`; `drawTargetHud` in `src/render.cpp` called from the main loop.
- **Layout**: the screen page `radar marks` card now holds four rows at 24 px with the hint `health, icon, rings, sweep` and ends at 591. The misc page uses 26 px rows, so the trigger card ends at 278, the aim marks card at 468 and the team card at 580, all above the toast.
- **Search**: the index adds `radar rings` and `radar sweep` (page 19) and `target hud` (page 16); the aliases `radar_rings`, `radar_sweep` and `target_hud` find them.
- **Tests**: `tests.cpp` adds `testRound156Settings` with the radar ring distance and label cases, the radar sweep angle cases, the target HUD text cases and the three settings (load, save, reset, unknown keys); `src/menu_test.cpp` adds the screen radar rings and radar sweep rows and clicks, the misc page 26 px rows and target hud row, and the new search rows and aliases. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R104.md`.

## 1.55.0 - 2026-12-23

- **Profile rename and duplicate**: the profiles page name card gains a fourth row with two 170 px buttons, `rename` and `duplicate`. Click a profile name in the saved list to pick it and copy the name into the field, edit the field, then press `rename` to rename the picked profile or `duplicate` to copy it under the typed name. The status reports `renamed <old> to <new>`, `copied <old> to <new>`, or one of `pick a profile first`, `type a profile name first`, `type a new name` and `name already used`. A rename moves the default profile to the new name; a duplicate keeps the source and the default. The list rows are 33 px high, so six rows and the note still end at 592, above the toast. Helpers `app::renameProfile` and `app::duplicateProfile` in `src/config.cpp`; `menu::Host::renameProfile`, `menu::Host::duplicateProfile` and `State::profilePick` in `src/menu.hpp`; the picked row is highlighted and leaving the page clears it.
- **Radar icon styles**: the screen page `radar marks` card gains a second row, `radar icon`, a three-cell segment `dot`, `arrow` and `ring` (`radar_icon` 0..2, default 0). The arrow icon points along the radar heading when known and up when not, the extra heading arrow is skipped for the arrow style, and the health ring works with every style. Pure helpers `wraith::radarIconKind` and `wraith::radarIconDir` in `src/radar.hpp`; the icon drawing in `drawRadar` in `src/render.cpp`.
- **Compass bar**: the hud page gains a `compass` row (row 9, `compass`, default off). Rows are 24 px high, so the card ends at 414 and the preview keeps its 170 px height and ends at 592. The bar is a 360 px strip at the top centre with 15 degree ticks, the eight main labels `N`, `NE`, `E`, `SE`, `S`, `SW`, `W` and `NW`, and a centre tick. A mark sits on the strip for every enemy the ESP shows, placed by bearing from the local player and coloured like the ESP; the strip moves down 30 px when the watermark takes the top spot. Pure helpers `wraith::compassNormalize`, `wraith::compassOffset`, `wraith::compassX`, `wraith::compassBearing` and `wraith::compassCardinal` in `src/compass.hpp`; `drawCompass` in `src/render.cpp` called from the main loop.
- **Search**: the index adds `compass` (page 15), `radar icon` (page 19) and the profile buttons `rename` and `duplicate` (page 10); the aliases `radar_icon` and `compass` find them.
- **Tests**: `tests.cpp` adds `testRound155Settings` with the compass fold, turn, strip position, bearing and cardinal cases, the radar icon clamp and arrow direction, the two settings (clamp, save, load, reset) and the profile rename and duplicate cases (default follows, missing source, used name, same name, cleaned name, copied settings); `src/menu_test.cpp` adds the profiles pick, rename and duplicate flows, the six row list bottom check, the screen radar icon segment, the hud compass row and its 24 px row shifts, and the new search rows. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R103.md`.

## 1.54.0 - 2026-12-23

- **Screen page**: a new `screen` page (advanced mode, page 19) sits between layout and search and holds four cards: `capture`, `menu`, `aim view` and `radar marks`. Search moves to page 20; the rail fits twenty-one slots at 22 px steps and `--page` accepts 0..20.
- **Stream proof**: the `capture` card holds `stream proof` (`stream_proof`, default on). It sets the window capture affinity to `WDA_EXCLUDEFROMCAPTURE`, so OBS, Discord and screenshots do not show the overlay; off switches it back to `WDA_NONE`, so capture tools see it again. `--capturable` still wins at start. Pure helper `wraith::displayAffinityValue` in `src/hud.hpp`; `Overlay::setCaptureSafe` in `src/overlay.hpp`; the main loop follows the switch every frame.
- **Hold menu key**: the `menu` card holds `hold menu key` (`menu_hold`, default off). On keeps the menu open only while the menu key is down and closes it on release; a menu closed by escape or panic stays closed until the key goes up. Pure helper `wraith::menuNext` in `src/hud.hpp`; the main loop uses it.
- **Hide crosshair while aiming**: the `aim view` card holds `hide crosshair` (`crosshair_aim_hide`, default off) and hides the custom crosshair while the aim key is held. Pure helper `xhair::hiddenWhileAiming` in `src/xhair.hpp`.
- **Radar health**: the `radar marks` card holds `radar health` (`radar_health`, default off). Each enemy radar dot gets a thin ring whose arc length follows the health and whose colour follows the health colour setting. Pure helper `wraith::radarHealthFrac` in `src/radar.hpp`.
- **Fixes and UX**: the binds page now lists the `profile` key from 1.53 and the replay hint moves into the card title, so both cards still end above the toast. The key list panel lights a row while its feature or key is on (`keys::KeyEntry::active` and the extra `keys::listLines` flag list). The ESP preview draws the health text with the chosen style and stacks the distance over it like the overlay does.
- **Search**: the index adds `stream proof`, `hold menu key`, `hide crosshair` and `radar health`; the aliases `stream_proof`, `menu_hold`, `crosshair_aim_hide` and `radar_health` find them.
- **Tests**: `tests.cpp` adds `testRound154Settings` with the capture affinity, the menu key hold and toggle cases, the radar health fraction, the aim hide rule, the key list active flags and the four settings (load, save, reset, unknown keys); `src/menu_test.cpp` adds the screen page cards and clicks, the binds page shifts, the rail and page-step updates, the search rows and the coverage loop to page 19; `src/flags_test.cpp` accepts page 20 and rejects page 21. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R102.md`.

## 1.53.0 - 2026-12-23

- **Key list panel**: the binds page gains a `key list` switch (`key_list`, default off) in the overlay card. It draws a small dark panel with every bound key in a fixed order: `menu`, `aim`, `trigger`, `overlay`, `panic`, `block`, `esp`, `aimbot`, `triggerbot`, `radar`, `crosshair` and `profile`. Keys set to 0 are skipped. The panel sits below the HUD pill at the top corners and above it at the bottom corners, lines up on the right for the right corners and stays on screen; with the HUD off it takes the corner spot alone. Pure helpers `keys::KeyEntry` and `keys::listLines` in `src/keys.hpp` and `src/keys.cpp`; `drawHud` in `src/render.cpp`.
- **Profile key**: the profiles name card gains a `profile key` chip (`profile_key`, 0..255, default 0). A press loads the next saved profile in name order and wraps around; with a default profile the cycle starts there. A short toast names the loaded profile, or says `no saved profiles` when the list is empty. Pure helper `app::nextProfileName` in `src/config.cpp`; `app::pushOverlayToast` in `src/render.cpp`; `--settings-check` names the profile key and the key check counts it.
- **Health text style**: the health text row on the visuals page becomes a four-cell segment: `off`, `num`, `%` and `both`. `health_style` 0..2 picks the plain number, the percent, or the number with the percent in brackets; the old `health_text` switch still turns it on and off. Pure helper `esp::healthLabel` in `src/esp_shape.hpp`.
- **Distance side**: the distance row on the visuals page becomes a three-cell segment: `off`, `bottom` and `top`. `distance_side` 0..1 puts the distance text below or above the box; with health text on top the distance stacks above it. Pure helper `esp::distanceTextY` in `src/esp_shape.hpp`.
- **Radar heading**: the layout page radar spot card gains `radar heading` (`radar_heading`, default off). Every enemy radar dot gets a small arrow that points where the enemy moves, built from the last body spot and smoothed a little, so a standing enemy keeps its last arrow. Pure helper `wraith::radarHeading` and `wraith::RadarArrow` in `src/radar.hpp`; the screen card moves down 27 px and still ends above the toast.
- **Search**: the index adds `key list`, `profile key` and `radar heading`; the aliases `key_list`, `profile_key`, `radar_heading`, `health_style` and `distance_side` find them.
- **Tests**: `tests.cpp` adds `testRound153Settings` with the health text labels, the distance text heights, the radar heading arrows and smoothing inputs, the key list lines, the profile name wrap, the five settings (clamp, save, load, reset) and the key check pair; `src/menu_test.cpp` adds the health text and distance segments, the key list row, the profile key chip, the layout shifts and the new search rows. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R101.md`.

## 1.52.0 - 2026-12-23

- **Layout page**: a new `layout` page (advanced mode, page 18) holds three cards. `watermark` has `watermark` (saved as `watermark`, default off: a small brand pill on screen with the name and version), `watermark fps` (`watermark_fps`, default on), `watermark clock` (`watermark_clock`, default on: local time) and `watermark spot` (`top` / `bottom`, `watermark_spot` 0..1). `radar spot` has `radar offset x` (-400..400 px, `radar_offset_x`) and `radar offset y` (-300..300 px, `radar_offset_y`) that nudge the radar away from its corner while it stays on screen, plus `radar crosshair` (`radar_cross`, default off: cross lines and a centre dot). `screen` has `arrow radius` (0..600 px, `arrow_radius`: 0 keeps the off-screen arrows on the screen edge, a value puts them on a ring around the screen centre), `menu scale` (80..140 %, `menu_scale`: zooms the whole menu, a small window still wins) and `overlay fps` (`30 fps` / `60 fps`, `overlay_fps`: the read-back loop pace). Pure helpers `wraith::watermarkText`, `wraith::watermarkOrigin` and `wraith::overlayFrameMs` in `src/hud.hpp`; `drawWatermark` in `src/render.cpp`; `wraith::radarCenter` takes the offsets and clamps them; `wraith::edgeMarker` takes the radius; `menu::fitFor` takes the menu scale.
- **Reload config**: the config page appearance card's last row becomes three 112 px buttons: `copy config`, `paste config` and `reload config`. Reload reads settings.json again, applies the palette and reports the same clamp and skip counts. The card hint reads `copy, paste and reload`. `app::reloadSettingsFromFile` in `src/config.cpp` and `menu::Host::reloadConfig`.
- **Key check and clear key**: the hotkeys page gains a `key check` card that lists up to two shared key pairs with their key, or `shared keys` `none` with the note `every key is used once`. While a key chip waits, delete clears the bind to none (`keys::captureAction` in `src/keys.cpp`) and escape still cancels; the feature keys note reads `press a key; delete clears; 0 means no key`.
- **Layout**: the rail fits twenty slots at 23 px steps and the search page moves to page 19. The layout page has a new screen icon. `--page` accepts 0..19.
- **Search**: the index adds `watermark`, `watermark fps`, `watermark clock`, `watermark spot`, `radar offset x`, `radar offset y`, `radar crosshair`, `arrow radius`, `menu scale`, `overlay fps`, `shared keys` and `reload config`; the alias `radar_cross` finds `radar crosshair`.
- **Tests**: `tests.cpp` adds the watermark text and spots, the overlay frame interval, the radar offsets and clamps, the arrow ring and its edge clamp, the ten settings (clamp, save, load, reset) and the reload cases; `src/menu_test.cpp` adds the layout page rows and clicks, the key check card, the delete and escape capture actions, the reload button, the menu scale fit and the new search rows; `src/flags_test.cpp` checks pages 18 and 19 and rejects page 20. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R100.md`.

## 1.51.0 - 2026-12-23

- **Clipboard config share**: the config page appearance card gains `copy config` and `paste config` buttons in advanced mode. Copy puts the config JSON on the clipboard; paste loads it back with the same clamp and skip report as the file import, applies the palette and saves. The note row is replaced by the two buttons and the card hint reads `copy and paste share text`. Pure helpers `app::exportSettingsText` and `app::importSettingsText` in `src/config.cpp`; the Win32 clipboard code in `src/render.cpp` opens no window and retries a busy clipboard five times. `menu::Host::copyConfig`, `pasteConfig` and `copyText`.
- **Hold feature keys**: a new `key mode` card on the hotkeys page holds `hold feature keys` (saved as `feature_keys_hold`, default off) and the note `hold keeps a switch on while the key is down`. On keeps a feature switch on only while its key is down; off keeps the old press-to-flip rule. Pure helper `wraith::featureKeyNext` in `src/aim_curve.hpp`; the main loop uses it.
- **Quick save**: the profiles page gains a third button `quick save` that writes the current sliders into the default profile. With no default profile the status says `star a profile first`. The list note reads `the star loads at start; quick save writes it`.
- **Copy report**: the info page gains a `copy report` button that copies the version, pid, module, base, static block, local player, aim target, players, camera and patches to the clipboard for a bug report. The note reads `version and process state`.
- **Fix**: the feature keys card on the hotkeys page now uses the key cap icon instead of the search icon.
- **Search**: the index adds `hold feature keys`, `copy config`, `paste config`, `quick save` and `copy report`; the alias `feature_keys_hold` finds `hold feature keys`.
- **Tests**: `tests.cpp` adds the key mode helper, the text export and import round trip, the empty, bad, missing block, clamp and skip cases, the new setting (save, load, reset) and the quick save overwrite; `src/menu_test.cpp` adds the config copy and paste buttons, the key mode card, the quick save button, the copy report button and the new search rows. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R99.md`.

## 1.50.0 - 2026-12-23

- **Hotkeys page**: a new `hotkeys` page (advanced mode, page 17) holds the `feature keys` card with five key chips: `esp key` (saved as `esp_key`), `aimbot key` (`aimbot_key`), `triggerbot key` (`triggerbot_key`), `radar key` (`radar_key`) and `crosshair key` (`crosshair_key`), all 0..255 with 0 = none. A key press flips the matching switch (`esp`, `aimbot`, `triggerbot`, `radar`, `crosshair`) on the edge, so a held key never flips twice; a key capture or panic hide skips the flip. Pure helper `wraith::togglePressed` in `src/aim_curve.hpp`.
- **Aim 360**: a new `aim 360` switch on the misc page aim marks card (saved as `aim_360`, default off). On opens the screen radius, so the aimbot ignores the FOV circle and picks any target on screen. Pure helper `wraith::aimFovFor` in `src/aim_curve.hpp`.
- **Team colour**: a new `team color` segment on the misc page team card (`blue` / `green` / `cyan` / `yellow`, saved as `team_color` 0..3, default 0 keeps the old blue). Team ESP boxes, offscreen arrows and radar mates follow it. Pure helpers `esp::teamColor` and `esp::teamColorName` in `src/esp_color.hpp`.
- **HUD enemies**: a new `hud enemies` switch on the hud page (saved as `hud_enemies`, default off). On adds an `enemies N` line with the same filter as the ESP shown list. Pure helper `wraith::hudEnemiesText` in `src/hud.hpp`.
- **Layout**: the rail fits nineteen slots at 24 px steps and the search page moves to page 18. The hud page holds nine rows at 27 px with a 170 px preview; the misc page aim marks card holds four rows and the team card holds two rows. Every card still ends above the status toast.
- **Keys**: `--settings-check` names the five feature keys on the key line and reports a shared key with the other six keys. `app::keyConflictReport` checks every pair from one table.
- **Tests**: `tests.cpp` adds the aim 360 radius, the key edge, the team colours, the HUD enemies line, the eight settings (clamp, save, load, reset) and the feature key conflicts; `src/menu_test.cpp` adds the hotkeys page checks, the aim 360 and team colour rows, the hud enemies row and the new search keys; `src/flags_test.cpp` checks pages 17 and 18 and rejects page 19. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R98.md`.

## 1.49.0 - 2026-12-23

- **Misc page**: a new `misc` page (advanced mode, page 16) holds three cards: `trigger` (`burst shots` 1..5, `trigger_burst`, default 1: each trigger press fires this many shots; `burst pause` 0..1000 ms, `trigger_burst_pause`, default 0: rest after a burst; `magnet` 0..100 %, `trigger_magnet`, default 0: while the trigger is on the mouse moves a small step toward the target; `trigger circle`, `trigger_circle`, default off: a ring and four ticks at the trigger radius around the crosshair), `aim marks` (`aim offset x` -40..40 px, `aim_offset_x`, default 0: shifts the aim point left or right; `prediction dot`, `prediction_dot`, default off: a dot where the lead aim will land for each shown player; `random bone`, `aim_random_bone`, default off: picks a new bone on each lock) and `team` (`team esp`, `team_esp`, default off: teammates draw in blue boxes and blue offscreen arrows when the team check is on). Pure helpers `wraith::triggerBlocked`, `wraith::clampBurst`, `wraith::triggerBurstDone`, `wraith::triggerBurstReady`, `wraith::clampBurstPause`, `wraith::clampMagnet`, `wraith::magnetStep` and `wraith::aimOffsetError` in `src/aim_curve.hpp`, and `wraith::randomBone` in `src/targetinfo.hpp`.
- **Trigger block key**: the config page keys card gains a sixth chip `block key` (0..255, saved as `block_key`, default 0 = none). While the key is down the trigger holds the shot. The binds page lists the `block` row and the replay card gains the sixth row. `--settings-check` names `block 0x..` on the key line and reports a shared key with the other five.
- **Default profile**: the profiles page gains a star button on every row. A click sets the default profile, a second click clears it; the name lives at the top level of `settings.json` as `default_profile`. The app loads the default profile at start, and deleting the profile clears the default. `app::defaultProfileName`, `app::toggleDefaultProfile` and `app::applyDefaultProfile` in `src/config.cpp`.
- **Layout**: the rail fits eighteen slots at 26 px steps and the search page moves to page 17. The config page keys card holds six chips at 27 px rows; the binds overlay card holds six rows at 27 px. Every card still ends above the status toast.
- **Tests**: `tests.cpp` adds the trigger block, burst, magnet, aim offset, random bone and default profile checks and the nine settings (clamp, save, load, reset); `src/menu_test.cpp` adds the misc page checks, the star checks, the block key chip and row checks, updates the search page to 17 and adds the new search keys. `src/flags_test.cpp` checks pages 16 and 17 and rejects page 18. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R97.md`.

## 1.48.0 - 2026-12-23

- **HUD page**: a new `hud` page (advanced mode, page 15) holds the `hud` card with eight rows: `hud` (the old `hud` switch, now in the menu), `hud corner` (`top` / `bottom`, `hud_corner` 0..3), `hud side` (`left` / `right`), `hud target` (`hud_target`, default on: the closest target line), `hud speed` (`hud_speed`, default off: local player speed in m/s), `hud keys` (`hud_keys`, default off: the aim and trigger keys), `near alert` (0..100 m, `near_alert`, default 0: the HUD turns red and shows a near line when the closest enemy is inside the range) and `hud scale` (80..140 %, `hud_scale`, default 100). A live preview card under the card moves the mock pill to the chosen corner. Pure helpers in `src/hud.hpp`.
- **Aim start delay variance**: a new `aim delay var` slider on the tuning page aim card (0..200 ms, saved as `aim_delay_var`, default 0 keeps the fixed start delay). Each aim start waits the start delay plus a random share of the variance. Pure helper `wraith::aimDelayWaitMs` in `src/aim_curve.hpp`.
- **Aim hold**: a new `aim hold` slider on the more page aim card (0..300 ms, saved as `aim_hold_ms`, default 0 stops at once). After the aim key goes up the aim keeps moving for this long. Pure helpers `wraith::clampAimHold` and `wraith::aimHoldReady`.
- **Trigger hold variance**: a new `hold variance` slider on the extras page trigger card (0..100 ms, saved as `trigger_hold_var`, default 0 keeps the fixed hold time). Each shot holds the button for the hold time plus a random share of the variance. Pure helper `wraith::triggerHoldWithVar`.
- **Head ring**: a new `head ring` switch on the visuals page elements card (saved as `head_ring`, default off). On draws a ring around every enemy head, outside the head dot, and the ESP preview follows it. Pure helper `esp::headRingRadius` in `src/esp_shape.hpp`.
- **Layout**: the rail fits seventeen slots at 27 px steps and the search page moves to page 16. The visuals card holds fifteen rows at 27 px with the max distance hint in the title; the tuning aim card holds eleven rows at 27 px with the max distance hint in the title; the extras trigger card holds six rows at 27 px with the cooldown hint in the title; the more aim card holds seven rows at 27 px. Every card still ends above the status toast.
- **Tests**: `tests.cpp` adds the delay variance, aim hold, hold variance, HUD helpers, head ring and the ten settings (clamp, save, load, reset); `src/menu_test.cpp` adds the hud page checks, updates the visuals, tuning, extras, more and search pages and the rail arrows, and adds the new search keys. `src/flags_test.cpp` checks pages 15 and 16 and rejects page 17. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R96.md`.

## 1.47.0 - 2026-12-23

- **Recoil pull**: a new `recoil pull` slider on the more page trigger and look card (0..100 %, saved as `recoil_pull`, default 0 keeps the mouse still). While the left button is held, by the trigger or by hand, the mouse moves down by this share with a small random jitter. Pure helper `wraith::recoilStep` in `src/aim_curve.hpp`.
- **Lock strictness**: a new `lock strictness` slider on the more page aim card (100..350 %, saved as `aim_lock_pct`, default 100 keeps the old rule). While a target is locked, another target must be closer by this share to take the lock, so two enemies side by side never flip the aim. Pure helpers `wraith::clampLockPct` and `wraith::lockKeepsHeld` in `src/targetinfo.hpp`; `pickAimTargetSticky` takes the lock percent.
- **Aim tremor**: a new `aim tremor` slider on the more page aim card (0..5 px, saved as `aim_tremor`, default 0 keeps the old aim). A slow hand wobble is added to both aim error axes. Pure helper `wraith::aimTremorPx`.
- **Closest bone**: a new `closest bone` switch on the more page aim card (saved as `aim_closest`, default off). On aims at the bone point nearest the crosshair among head, neck, chest, waist and legs, instead of the aim point setting. `pickAimTarget` takes the switch.
- **Radar trail**: a new `radar trail` switch on the radar page radar card (saved as `radar_trail`, default off). Each enemy leaves a short line of fading dots behind it on the radar, one sample every 90 ms and a 1200 ms fade. Pure helper `wraith::radarTrailAlpha` in `src/radar.hpp`.
- **Low hp mark**: a new `low hp mark` slider on the overlay page box and health card (0..100 %, saved as `low_hp`, default 0 turns it off). When health is at or below the mark the health bar and health number turn red and blink at 2 Hz. Pure helpers `esp::lowHpActive` and `esp::lowHpAlpha` in `src/esp_shape.hpp`.
- **Search highlight**: opening a row from the search page now draws an accent outline around that row on its own page for 1.6 s, so the eye lands on it at once.
- **Layout**: the more page aim card holds six rows (`aim axis`, `aim flick`, `switch pause`, `lock strictness`, `aim tremor`, `closest bone`) and the trigger and look card holds six rows plus the note (`trigger still`, `trigger grounded`, `fov color`, `fov opacity`, `radar opacity`, `recoil pull`). The radar card gains `radar trail` and the world card uses 27 px rows; the overlay box card gains `low hp mark` and the text and fov card uses 27 px rows with the scale hint in the title. Every card still ends above the status toast.
- **Tests**: `tests.cpp` adds the tremor, recoil, lock strictness, closest bone, radar trail and low hp mark checks and the six settings (clamp, save, load, reset); `src/menu_test.cpp` updates the radar, overlay and more pages and adds the search highlight checks. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R95.md`.

## 1.46.0 - 2026-12-23

- **Aim bones**: the tuning page `aim point` segment now has five cells in top-to-bottom order: `head`, `neck`, `chest`, `waist` and `legs` (`aim_point` 0..4; `chest` keeps the old body value 1, so an old file aims at the same spot). The extra points follow the head-to-body line: neck 35% from the head to the body, waist 55% past the body and legs 110% past the body. Pure helper `wraith::aimBonePoint` in `src/targetinfo.hpp`; `pickAimTarget` uses it.
- **Target switch pause**: a new `switch pause` slider on the more page aim card (0..300 ms, saved as `aim_switch_ms`, default 0 moves at once). After the locked target changes the aim waits this long before it moves. Pure helper `wraith::aimSwitchReady` in `src/aim_curve.hpp`.
- **Trigger grounded**: a new `trigger grounded` switch on the more page trigger and look card (saved as `trigger_ground`, default off). The trigger holds the shot while the local player jumps or falls (vertical speed above 2 m/s). Pure helper `wraith::localGrounded`.
- **FOV opacity**: a new `fov opacity` slider on the more page trigger and look card (20..100 %, saved as `fov_opacity`, default 100 keeps the old ring). One slider fades the FOV ring, its fill, the four ticks and the centre dot together. Pure helper `esp::fovAlpha` in `src/esp_shape.hpp`.
- **More page layout**: the more page splits into two cards: `aim` (`aim axis`, `aim flick`, `switch pause`) and `trigger and look` (`trigger still`, `trigger grounded`, `fov color`, `fov opacity`, `radar opacity`).
- **Search by settings key**: the search page treats underscores and dashes as spaces and an alias table maps the keys whose row name differs, so `aim_flick` finds `aim flick`, `trigger_cooldown_ms` finds `shot cooldown` and `radar_bg` finds `radar background`.
- **Tests**: `tests.cpp` adds the aim bone, switch pause, grounded and fov opacity checks and the settings (clamp, save, load, reset); `src/menu_test.cpp` updates the tuning aim point cells and the more page cards and adds the search key alias checks. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R94.md`.

## 1.45.0 - 2026-12-23

- **Pinned rows on the search page**: every search result row has a star button. A click pins or unpins the row; pinned rows show first when the search field is empty and the results card explains the pins. Pins live in `settings.json` under `favorites` as a list of row names (at most 24) and survive a settings save. `app::favoriteNames` and `app::toggleFavorite` in `src/config.cpp`; `menu::Host::favorites` and `toggleFavorite`; `menu::searchRows` takes the pinned list.
- **More page**: a new `more` page (advanced mode, page 14) holds the `more options` card with five rows: `aim axis` (`both` / `horizontal` / `vertical`, `aim_axis` 0..2, default 0), `aim flick` (0..100 %, `aim_flick`, default 0: on a new target lock there is this chance to snap with smooth 1 for that tick), `trigger still` (`trigger_still`, default off: fire only while the local player stands still), `fov color` (`gold` / `enemy` / `white` / `cyan`, `fov_color` 0..3, default 0) and `radar opacity` (20..100 %, `radar_opacity`, default 100 keeps the old dark panel). Pure helpers `wraith::aimAxisStep`, `wraith::aimFlickRoll` and `wraith::localStill` in `src/aim_curve.hpp`, `esp::fovColor` and `esp::fovColorName` in `src/esp_color.hpp`, `esp::radarBgAlpha` in `src/esp_shape.hpp`.
- **Search page moves to page 15**: the rail fits sixteen slots at 29 px steps; `--page` accepts 0..15.
- **Tests**: `tests.cpp` adds the aim axis, flick, still, fov color and radar opacity checks, the five settings (clamp, save, load, reset) and the favorites storage checks; `src/menu_test.cpp` adds the more page, the pin star and the pinned-first search checks; `src/flags_test.cpp` checks pages 14 and 15 and rejects page 16. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R93.md`.

## 1.44.0 - 2026-12-23

- **Trigger shot cooldown**: a new `shot cooldown` slider on the extras page trigger card (0..1000 ms, saved as `trigger_cooldown_ms`, default 0 keeps the old timing). The trigger waits this long after the last shot before the next one. Pure helper `wraith::triggerCooldownReady` in `src/aim_curve.hpp`.
- **Trigger hit chance**: a new `hit chance` slider on the extras page trigger card (0..100 %, saved as `trigger_chance`, default 100 always fires). Each ready shot rolls against the chance; a roll above it skips the shot and the next tick rolls again. Pure helper `wraith::triggerChanceRoll`.
- **Aim overshoot**: a new `aim overshoot` slider on the extras page aim card (0..30 %, saved as `aim_overshoot`, default 0 keeps the old aim). On a big snap (120 px or more) there is a 15% chance the step passes the target by this share, so the next tick corrects back. Pure helper `wraith::aimOvershootFactor`.
- **Aim stickiness**: a new `aim stick` slider on the tuning page aim card (0..300 %, saved as `aim_stick_pct`, default 100 keeps the old FOV edge). The locked target stays while it is inside the FOV times this share, so the aim does not flick between two enemies at the edge. Pure helper `wraith::stickyFov`; `pickAimTargetSticky` takes the stick percent.
- **Box outline**: a new `box outline` switch on the overlay page box card (saved as `box_outline`, default on). Off draws the box lines alone, without the dark outline and the corner ticks. The ESP preview follows it.
- **Text outline**: a new `text outline` switch on the overlay page text and fov card (saved as `text_outline`, default off). On draws four dark copies around the distance, health and offscreen text instead of the one-pixel shadow. The ESP preview follows it.
- **Layout**: the overlay page box card gains `box outline` and `bar thickness` (moved from the tuning page) and the text and fov card gains `text outline`; the tuning page aim card gains `aim stick` and the esp card keeps `snapline from` and `health side`. Every card still ends above the status toast.
- **Search keys**: the search page picks a row with the up and down keys and Enter opens the picked row; the picked row shows an accent bar.
- **Tests**: `tests.cpp` adds the cooldown, chance, overshoot, sticky FOV and text outline checks and the six settings (clamp, save, load, reset); `src/menu_test.cpp` updates the extras, overlay, tuning and search pages and adds the arrow key picking checks. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R92.md`.

## 1.43.0 - 2026-12-23

- **Trigger react delay**: a new `react delay` slider on the extras page trigger card (0..500 ms, saved as `trigger_react_ms`, default 0 fires at once). The trigger waits this long after a target enters the box before the first shot. Pure helper `wraith::triggerReactReady` in `src/aim_curve.hpp`.
- **Trigger hold time**: a new `hold time` slider on the extras page trigger card (0..200 ms, saved as `trigger_hold_ms`, default 0 keeps the old quick tap). The mouse button stays down for this time across ticks, so the aim never waits on a sleep; the button is released when the trigger turns off and when the loop stops. Pure helpers `wraith::triggerHoldMs` and `wraith::triggerReleaseDue`.
- **Aim jitter**: a new `aim jitter` slider on the extras page aim card (0..10 px, saved as `aim_jitter`, default 0 keeps the old aim). Each tick adds a small random offset to the aim error on both axes. Pure helper `wraith::aimJitterPx`.
- **Box rounding**: a new `box rounding` slider on the overlay page (0..12 px, saved as `box_rounding`, default 0 keeps square corners). The full box draws four edges and four three-segment arcs, and the fill follows the same radius; the corner brackets ignore it. Pure helpers `esp::boxRadius` and `esp::boxLines` in `src/esp_shape.hpp`.
- **Text scale**: a new `text scale` switch on the overlay page (saved as `text_scale`, default off). The distance and health text shrink to 60% at max distance. Pure helper `esp::scaledTextSize`.
- **Health colour**: a new `health color` segment on the overlay page (`auto`, `green`, `red`, `white`, saved as `health_color` 0..3, default 0 keeps the old green to red rule). Pure helpers `esp::healthColor` and `esp::healthColorName` in `src/esp_color.hpp`.
- **Overlay page**: a new `overlay` page (advanced mode, page 13) holds the `box and health` card (`box height`, `box width`, `box offset`, `box rounding`, `health color`) and the `text and fov` card (`text size`, `text scale`, `fov thickness`, `fov fill`). The extras page keeps the aim and trigger rows.
- **Search page**: a new `search` page (advanced mode, page 14) has a text field and a list of matching rows. Typing letters filters every row by name or page name; a click or Enter opens the row's page. The rail fits fifteen slots at 31 px steps. `--page` accepts 0..14 and `--query <text>` types a search query for a shot.
- **Toast fix**: the status toast hides after four seconds on a running clock, so it never sits over the bottom rows forever.
- **Tests**: `tests.cpp` adds the react, hold, jitter, rounding, text scale and health colour checks and the six settings (clamp, save, load, reset); `src/menu_test.cpp` updates the extras page, adds the overlay page, the search page, the search index coverage check, the fifteenth rail slot and the toast hide checks; `src/flags_test.cpp` checks pages 13 and 14, rejects page 15 and checks `--query`. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R91.md`.

## 1.42.0 - 2026-12-23

- **Aim line**: a new `aim line` switch on the extras page (saved as `aim_line`, default off) draws a gold line to the locked aim point. `line from` picks `bottom`, `crosshair` or `top` (`aim_line_from` 0..2, default 1) and `line width` sets 1..4 px (`aim_line_width`, default 1 keeps the old 1.2 px line).
- **Target marker**: a new `target marker` switch on the extras page (saved as `target_marker`, default off) draws a 12 px ring and four ticks on the locked aim point. Pure helpers `esp::markerRadius` and `esp::markerTicks` in `src/esp_shape.hpp`.
- **Smoothing curve**: a new `smoothing` segment on the extras page (`linear`, `exp`, `smooth`, `ease`, saved as `aim_smooth_mode` 0..3, default 0 keeps the old linear rule). Pure helper `wraith::smoothFactor` in `src/aim_curve.hpp`; `wraith::aimStepPixels` takes the mode.
- **Trigger mode**: the trigger card `trigger toggle` switch becomes the `trigger mode` segment (`hold`, `toggle`, `always`, saved as `trigger_mode` 0..2; `toggle` keeps using `trigger_toggle`, so an old file keeps its mode). Pure helper `wraith::triggerActive`.
- **Trigger on entry**: a new `trigger on entry` switch on the extras page (saved as `trigger_entry`, default off). The trigger fires only on the tick a target enters the trigger box, not every tick while it stays inside. Pure helper `wraith::triggerEntry`.
- **Box size and offset**: new `box height` and `box width` sliders (50..150 %, saved as `box_height` and `box_width`, default 100 keeps the old box) and a `box offset` slider (-40..40 px, saved as `box_offset_y`, default 0) on the extras page. Pure helpers `esp::boxHeight`, `esp::boxWidth` and `esp::boxTop`.
- **Text size**: a new `text size` slider on the extras page (10..24 px, saved as `text_size`, default 17 keeps the old text). The distance and health text follow it, and the health number moves up with a bigger text so it never overlaps the box. Pure helper `esp::textSize`.
- **FOV ring**: new `fov thickness` (1..4, saved as `fov_thickness`, default 1 keeps the old 1.6 px ring) and `fov fill` (saved as `fov_fill`, default off) on the extras page. Pure helpers `esp::fovLineWidth` and `esp::fovFillAlpha`.
- **Extras page**: a new `extras` page (advanced mode, page 12) holds the `aim and trigger` card and the `overlay` card. The ESP preview follows the box size, box offset and text size. `--page` accepts 0..12.
- **Tests**: `tests.cpp` adds the box size, box offset, text size, FOV width and fill, marker ticks, smoothing curve, trigger mode and trigger entry checks and the thirteen settings (clamp, save, load, reset); `src/menu_test.cpp` updates the trigger card and preview text size and adds the extras page checks; `src/flags_test.cpp` checks page 12 and rejects page 13. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R90.md`.

## 1.41.0 - 2026-12-23

- **Enemy colour**: a new `enemy color` segment on the esp page `box and lines` card (`team`, `red`, `green`, `cyan`, `white`, `rgb`, saved as `esp_color` 0..5, default 0 keeps the old team rule). `rgb` cycles the hue once every 6 s. The ESP box, fill, snapline, distance text, head dot, offscreen arrows, radar enemy dots and the HUD closest line follow it; a locked target stays gold. Pure helpers `esp::enemyColor`, `esp::enemyColorName` and `esp::healthColor` in `src/esp_color.hpp`.
- **Aim max distance**: a new `aim distance` slider on the tuning page aim card (0..1000 m, saved as `aim_distance`, default 0 uses the ESP max distance). The aim and the trigger only pick targets inside the range. Pure helper `wraith::aimRange` in `src/aim_curve.hpp`.
- **Ignore downed**: the aim already skips a downed player when health reads and a sticky target drops at once when it dies; the existing tests cover both, and the rule is now written down in `docs/RESEARCH-R89.md`.
- **Aim activation**: a new `activation` segment on the aim page in simple and advanced mode (`hold`, `toggle`, `either`, `always`, saved as `aim_mode` 0..2; `toggle` keeps using `aim_toggle`). `either` aims while the aim key or the trigger key is down; `always` aims without a key. Pure helper `wraith::aimActive`.
- **Aim curve**: a new `aim curve` slider on the aim page (0..100 %, saved as `aim_curve`, default 0 moves in a straight line). A higher value bends the step up to 0.45 rad while the error is large and straightens as the aim gets close; the step length stays the same. Pure helper `wraith::aimCurveStep`.
- **ESP preview**: a new live `preview` card under the esp page box card draws the box, fill, corners, health bar, head dot, snapline and distance text with the current settings and the current enemy colour.
- **Text overlap fix**: the distance text and the health number no longer overlap a bottom or top health bar. Pure helpers `esp::distanceTextOffset` and `esp::healthTextOffset` in `src/esp_shape.hpp`.
- **Layout**: the preset segment moves into the aim card as row 0, so the aim card holds nine rows and the trigger card five rows; the `health text` switch moves from the tuning page to the visuals elements card next to `health bars`; the tuning aim card holds nine rows plus the note and the tuning esp card three rows.
- **Tests**: `tests.cpp` adds the aim curve, aim activation, aim range, enemy colour, health colour and text offset checks and the four settings (clamp, save, load, reset); `src/menu_test.cpp` updates the aim, visuals, tuning and esp rows and adds the activation, aim curve, enemy colour and preview checks. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R89.md`.

## 1.40.0 - 2026-12-23

- **Health bar on all four sides**: the tuning page esp card `health side` segment now has four cells (`left`, `right`, `top`, `bottom`, saved as `health_side` 0..3). Top and bottom bars fill from the left. Pure helper `esp::healthBarRect` in `src/esp_shape.hpp`.
- **Box corner size**: a new `corner size` slider on the esp page (10..60 %, saved as `corner_size`, default 28 keeps the old 0.28 width and 0.18 height arms). `esp::boxLines` takes the corner percent.
- **Box fill strength**: a new `fill strength` slider on the esp page (5..60 %, saved as `box_fill_alpha`, default 11 keeps the old 28/255 fill). Pure helper `esp::boxFillAlpha`.
- **Max targets**: a new `max targets` slider on the esp page (0..32, saved as `max_targets`, default 0 draws every player). When above 0 the ESP sorts by distance and draws only the nearest few. Pure helper `esp::maxTargetsCount`.
- **Hide dead targets**: a new `hide dead` switch on the esp page (saved as `hide_dead`, default off). A player with zero health is skipped; a negative health (unreadable) stays. Pure helper `esp::hideDeadPlayer`.
- **Fade with distance**: a new `fade with distance` switch on the esp page (saved as `fade_distance`, default off). The box, fill, text and dots fade from full alpha at the player to 0.35 at max distance; a locked target stays solid. Pure helper `esp::fadeAlpha`.
- **Distance unit**: a new `distance unit` segment on the esp page (`m` / `ft`, saved as `distance_unit`, default 0). The ESP distance text and the offscreen arrows follow it. Pure helpers `esp::distanceValue` and `esp::distanceUnitName`.
- **Snapline width**: a new `snapline width` slider on the esp page (1..4 px, saved as `snapline_width`, default 1 keeps the old 1.2 px line). Pure helper `esp::snaplineWidth`.
- **Radar corner**: a new `corner` segment on the radar page world card (`left`, `right`, `top`, `bottom`, saved as `radar_corner` 0..3, default 0 is the old bottom left). Pure helper `wraith::radarCenter` in `src/radar.hpp`.
- **Radar background**: a new `radar background` switch on the radar page world card (saved as `radar_bg`, default on). When off the dark fill and the inner grid or rings are skipped. The radar card uses 28 px rows and the world card holds eight rows, ending at 594 above the status toast.
- **ESP page**: a new `esp` page (advanced mode, page 11) holds the `targets` card (`max targets`, `hide dead`, `fade with distance`, `distance unit`) and the `box and lines` card (`corner size`, `fill strength`, `snapline width`). `--page` accepts 0..11.
- **Tests**: `tests.cpp` adds the corner size, fill strength, health rect, max targets, hide dead, fade, distance unit, snapline width and radar corner checks and the nine settings (clamp, save, load, reset); `src/menu_test.cpp` updates the radar and tuning rows and adds the esp page checks; `src/flags_test.cpp` checks page 11 and rejects page 12. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R88.md`.

## 1.39.0 - 2026-12-23

- **Aim prediction**: a new `prediction` slider on the tuning page aim card (0..200 ms, saved as `aim_prediction`, default 0). The aim leads a moving target by its speed times this time. Pure helpers `wraith::aimVelocity` and `wraith::aimLeadPoint` in `src/aim_curve.hpp`; a gap outside 1..250 ms or a speed above 25 m/s gives no lead.
- **Health bar side and thickness**: the tuning page esp card gains `health side` (`left` / `right`, saved as `health_side`) and `bar thickness` (1..5 px, saved as `health_thickness`, default 3 keeps the old bar). Pure helpers `esp::healthBarX` and `esp::healthBarWidth` in `src/esp_shape.hpp`.
- **Head dot size**: the visuals page elements card gains `head dot` (moved from the tuning page) and `head size` (2..8, saved as `head_dot_size`, default 4 keeps the old dot). Pure helper `esp::headDotRadius`.
- **Radar square and dot size**: the radar page world card gains `radar square` (`radar_square`: square frame with grid lines, dots stay inside the square) and `dot size` (2..8 px, saved as `radar_dot_size`, default 3 keeps the old dots). Pure helpers `wraith::radarInRangeShape`, `wraith::radarDotRadius` and `wraith::radarDotOuter` in `src/radar.hpp`.
- **Named profiles**: a new `profiles` page (advanced mode, page 10) holds a name field, `save profile`, `clear name` and a list of up to six saved profiles with `load` and `delete` buttons. Profiles live in `settings.json` under `profiles` (`app::cleanProfileName`, `profileNames`, `saveProfile`, `loadProfile`, `deleteProfile` in `src/config.cpp`), so a normal save never drops them. The overlay window never takes focus, so `pollTypedText` in `src/render.cpp` polls the keyboard for the name field. `--page` accepts 0..10.
- **Layout**: the visuals elements card, the tuning cards and the radar world card use 28 px rows, so every card ends above the status toast.
- **Tests**: `tests.cpp` adds the lead, health side, health width, head size, radar shape and radar dot checks, the six settings (clamp, save, load, reset) and the profile name, save, load, list and delete checks; `src/menu_test.cpp` updates the visuals, radar and tuning rows and adds the new clicks and the profiles page checks; `src/flags_test.cpp` checks page 10 and rejects page 11. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R87.md`.

## 1.38.0 - 2026-12-22

- **Box thickness**: a new `box thickness` slider on the visuals page (1..4 px, saved as `box_thickness`, default 2). 2 keeps the old look: 1.6 px on a normal box and 2.4 px on the locked target. Pure helper `esp::boxLineWidth` in `src/esp_shape.hpp`.
- **Radar mates**: a new `radar mates` switch on the radar page `world` card (saved as `radar_mates`, default off). Teammates show on the radar as small green dots even when the team filter is on.
- **Reset settings**: a new `reset settings` button on the info page. The first click arms it, the second click resets every setting to its default and saves; leaving the page disarms it. The simple / advanced view mode stays. `app::resetSettings` in `src/config.cpp`.
- **Visuals page**: the `limits` card merges into the `elements` card, so `max distance` sits at the bottom of the same card and the card ends at 568, above the status toast.
- **Auto-save on menu close**: closing the menu saves the settings, so a crash or a kill never loses the changes made in the menu.
- **Tests**: `tests.cpp` adds the box width checks, the reset checks and the two new settings (clamp, save, load); `src/menu_test.cpp` adds the box thickness slider, the radar mates row and the two-click reset checks. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R86.md`.

## 1.37.0 - 2026-12-22

- **Trigger toggle**: a new `trigger toggle` switch on the trigger card (saved as `trigger_toggle`, default off). The trigger key toggles the trigger on and off like aim toggle; the latch drops when the menu opens, panic is on or the triggerbot is off, and a held key is not a new press.
- **Trigger jitter**: a new `jitter` slider on the trigger card (0..200 ms, saved as `trigger_jitter_ms`, default 0). Each shot waits the delay plus a random share of the jitter, so the click timing is not fixed. Pure helper `wraith::triggerWaitMs` in `src/aim_curve.hpp`.
- **Radar fix**: the radar now keeps every dot inside the round radar. The old square check let a dot in the corner sit outside the circle. Pure helper `wraith::radarInRange` in `src/radar.hpp`.
- **Tuning page**: `max step` and `deadzone` move from the aim page to the tuning page, so fine tuning lives in one place; the aim card now holds seven rows and the trigger card five rows.
- **Tests**: `tests.cpp` adds the trigger wait and radar range checks and the two new settings (clamp, save, load); `src/menu_test.cpp` moves the max step and deadzone checks to the tuning page and adds the trigger toggle and jitter checks. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R85.md`.

## 1.36.0 - 2026-12-22

- **Aim offset**: a new `aim offset` slider on the tuning page (-40..40 px, saved as `aim_offset_y`, default 0). The value is added to the vertical aim error: positive aims lower, negative aims higher. Pure helper `wraith::aimOffsetError` in `src/aim_curve.hpp`.
- **Smooth variation**: a new `smooth variation` slider on the tuning page (0..50 %, saved as `aim_smooth_var`, default 0). Each tick the smoothing value moves up or down by up to this share, so the aim path is not a perfect line. Pure helper `wraith::aimSmoothWithVariation` in `src/aim_curve.hpp`; the result never drops below 1.
- **Head dot**: a new `head dot` switch on the tuning page (saved as `head_dot`, default off). It draws a small dot on every enemy head; a locked target keeps its gold ring.
- **Health text fix**: the health number now draws even when the health bar is off.
- **Radar page**: `fov only aim` and `radar north up` move from the tuning page to the `world` card on the radar page, next to `fov circle`, so every world option sits together.
- **Update helper fix**: the apply helper's log write now retries when the log file is busy, the rollback retries the old exe restore and the staging cleanup, and a failed log or start step can no longer stop the rollback. The update test reads the helper log with full sharing, so polling it never blocks the helper. This fixes the flaky `combat-wraith-update-test` failure that stopped the 1.36.0 release run.
- **Tests**: `tests.cpp` adds the aim offset and smooth variation checks and the three new settings (clamp, save, load); `src/menu_test.cpp` updates the tuning page rows and moves the world row checks to the radar page; `src/update_test.cpp` adds the helper retry checks and reads the log with full sharing. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R84.md`.

## 1.35.0 - 2026-12-22

- **Tuning page**: a new `tuning` page (advanced mode, page 9) holds the fine tuning rows. `aim point` picks `head` (the default) or `body` (`aim_point`); `switch delay` (0..1000 ms, `aim_sticky_ms`) keeps the current target for a moment before switching to a better one; `start delay` (0..500 ms, `aim_delay_ms`) waits after the aim key goes down before the aim moves; `snapline from` picks `bottom`, `center` or `top` (`snapline_origin`); `health text` draws the health number above the box (`health_text`); `fov only aim` shows the FOV circle only while the aim key is active (`fov_only_aim`); `radar north up` keeps the radar on fixed world axes and turns the facing marker with the yaw (`radar_north`). All seven settings clamp, save, export, import and are known to `--settings-check`.
- **Trigger delay fix**: the trigger delay slider now uses the shared slider row, so a drag at 150% lands at the same fraction as at 100% (it used raw window pixels and jumped to the far end), and the knob grows while held.
- **`--page` range**: `--page` accepts 0..9 for the new tuning page.
- **Tests**: `tests.cpp` adds `testTuning` (aim point, sticky target, start delay, snapline origin, radar axes and facing, the seven settings); `src/menu_test.cpp` adds the tuning page rows, cells, switches, simple-mode fallback, the tenth rail slot and the 150% trigger delay drag; `src/flags_test.cpp` checks page 9 and rejects page 10. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated, with a new `tuning-720x680.png`. Research in `docs/RESEARCH-R83.md`.

## 1.34.0 - 2026-12-22

- **Simple / Advanced in every UI**: the menu's simple / advanced switch moves from the bottom of the rail to the header, so the mode is visible on every page. The page arrows move to a pager at the bottom of the rail, and the update button moves to the rail above the divider; in simple mode the update button turns advanced mode on and opens the update page. The choice is still saved as `ui_mode`.
- **Replay view mode**: the replay page gains a simple / advanced switch in the header, saved in `localStorage` as `cw-mode`. Simple mode is the default and keeps the stage, playback, events, roster, damage per second, team health, map control, death recap, damage share, damage trade and scoreboard; it hides the setup check, the drill plan, the deep analysis cards and the advanced nav links. Advanced mode shows everything.
- **Tests**: `src/menu_test.cpp` updates the update button and pager checks and adds the header switch and the simple-mode update button checks; `src/replay_test.cpp` adds checks for the mode switch, the saved key and the advanced-only blocks; `tools/replay_browser_test.js` checks simple hides the setup check and drill plan, advanced shows them and the choice survives a reload. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R82.md`.

## 1.33.0 - 2026-12-22

- **Menu polish**: the menu cards gain a hairline under the card header, the rail gains a small `pages` label and a hairline above the simple / advanced switch, and the footer gains a hairline above the keycaps. Hovered buttons lift one pixel, a dragged slider knob grows, and the update status is a pill with a dot (`checking...`, `up to date`, `update available`, `unknown`).
- **Update page**: the download button is now the accent button, a busy download or unpack draws a moving progress bar, and a three-step strip (`1 check`, `2 verify`, `3 install`) shows where the update is with a green, amber, red or dim dot.
- **Visuals fix**: the `box style` label no longer sits under the segment; the label is on the left and the two-cell segment is right-aligned, like the method row.
- **Tests**: `src/menu_test.cpp` updates the box style cell rects and adds checks for the rail label, the two hairlines, the status pill, the steps strip, the busy bar, the hover lift and the dragged knob. `tests/fixtures/menu-720x680.png` and the menu renders in `docs/renders/` are regenerated. Research in `docs/RESEARCH-R81.md`.

## 1.32.0 - 2026-12-22

- **Panic hide**: a `panic key` (default `END`, saved as `panic_key`) hides the overlay window, closes the menu and stops aim and trigger on one press; the next press shows the window again and restores the overlay draw state. The config page gains a fifth key chip (`panic key`, capture slot 4) and the binds page lists `panic hide`. `--settings-check` prints the panic key and reports a shared key with it. Pure state in `src/panic.hpp` (`wraith::panic::press`, `hidesDraw`, `blocksInput`); `Overlay::setVisible` hides the window and `fitToGame` keeps it hidden.
- **Aim max step and deadzone**: the aim page (advanced mode) gains `max step` (0..200 px, saved as `aim_max_step`, 0 = off) and `deadzone` (0..20 px, saved as `aim_deadzone`, 0 = off). `wraith::aimStepPixels` in `src/aim_curve.hpp` divides each axis by its smoothing value, holds still inside the deadzone and caps the length of the whole step. The aim card now uses 28 px rows (nine rows, ends at 470) and the trigger card ends at 618.
- **Aim toggle latch reset**: opening the menu, panic hide or turning the aimbot off drops the toggle latch, so closing the menu never resumes an aim the user did not ask for.
- **HUD match rule**: the HUD line uses `matchVisible` (a player or two raw roots), the same rule as `--verify --wait` and `--trace --wait`.
- **Small fixes**: the simple visuals crosshair preview is 104 px tall so the status toast never covers it; the config keys card note moved into the card hint; the `saveSettings` brace line; the update helper keeps the saved restart args when it starts the old exe again (old process still running or rollback).
- **Tests**: `tests.cpp` adds `testAimCurve` and `testPanic`, the panic key conflict pairs and the three new settings (clamp, save, load); `src/menu_test.cpp` adds the panic chip, the binds row, the two aim sliders, the preview panel and appearance card fit checks; `src/update_test.cpp` checks the restart args in the helper script; `tools/check_settings_check.py` checks the panic key line and a shared panic key. Research in `docs/RESEARCH-R80.md`.

## 1.31.0 - 2026-12-22

- **`--check-updates` exit codes**: the command now exits 0 when the build is current, 1 when a newer release exists and 2 when the answer is unknown, as the README and the 1.2.47 changelog already said. The rule lives in `wraith::update::checkExitCode` and is tested for all three states.
- **Safe calibration write**: `--calibrate --write` and `--prepare` now write `offsets.json` in one safe step, keep unknown keys, replace a block that is not an object and refuse a file whose root is not a JSON object. A failed write leaves the old file whole.
- **Trace wait sees a match before calibration**: `--trace --wait` now uses the same rule as `--verify --wait` (`app::matchVisible`): a resolved player or two raw roots count, so recording starts on a fresh install whose transform offsets are not solved yet.
- **Paired angle write**: `Game::writeAngles` checks both chains before it asks for write access, writes yaw and pitch together and puts the old yaw back when the pitch write fails. The `angle write` aim method uses it, so a half-configured `offsets.json` writes nothing and falls back to the mouse.
- **Full camera basis check**: `cameraBasis` now calls `isOrthonormalBasis` (lengths and all three dot products), and `isOrthonormalBasis` checks the up and forward dot product too, so a matrix with unit-length but skewed rows is rejected.
- **Tests**: `tests.cpp` adds checks for `matchVisible`, `writeCalibration` (atomic write, unknown keys, non-object file, missing file), paired angle write, the skewed matrix rejection, the up/forward dot product and a real patch resolve, apply, refuse and restore against the fixture process; `src/update_test.cpp` adds the three exit codes. Research in `docs/RESEARCH-R79.md`.

## 1.30.0 - 2026-12-22

- **Offscreen arrows**: an `offscreen arrows` row on the visuals page (advanced mode, saved as `offscreen`, off by default). An enemy outside the view draws a small arrow on the screen edge in the direction to turn, with its distance text; enemies behind the camera sit on the bottom edge on their side; the nearest eight show, the locked target in gold and the rest in their team colour. Pure geometry lives in `src/offscreen.hpp` (`wraith::edgeMarker`, `wraith::arrowShape`), drawn in `drawEsp`.
- **Aim priority**: a `priority` segment on the aim page (simple and advanced, saved as `aim_priority` 0..2): `crosshair` (closest to the centre, the rule before 1.30.0), `nearest` (closest in the world) or `health` (lowest health). `wraith::pickAimTarget` in `src/targetinfo.hpp` also skips downed players when health reads (any player above zero) and aims at the body point when a player has no head point; the triggerbot uses the same pick. The aim card moved up to y=166 and the custom-preset line moved into the card hint, so the seven-row aim card and the trigger card end at 622, above the footer.
- **Crosshair preview**: the menu draws the real sight in a panel under the simple visuals crosshair card and in the crosshair page header: shape, colour, rgb speed, outline edge, drop shade, opacity and breathe, over a bright band in the middle so the outline is easy to check. A sight that does not fit scales down and the label reads `preview · scaled to fit` (`xhair::previewScale`).
- Visuals layout: the elements card gains the offscreen row (nine rows), so the limits card moves down 34 px.
- Tests: `tests.cpp` adds checks for `edgeMarker`, `arrowShape`, `pickAimTarget`, `aimPriorityName`, `clampAimPriority`, `previewScale` and the two new settings (clamp, save, load); `src/menu_test.cpp` adds checks for the offscreen row, the priority segment in both modes, the aim page footer gap, and the preview colour, dot, opacity, shadow, marker and breathe. `tests/fixtures/menu-720x680.png` is regenerated for the preview panel. Research in `docs/RESEARCH-R78.md`.

## 1.29.0 - 2026-12-22

- **Auto-update installs itself**: the app already checked GitHub and downloaded the zip with a SHA-256 check. Now it also checks the GitHub asset digest against `SHA256SUMS.txt`, unpacks the zip into a staging folder after a short entry allowlist (no `offsets.json`, no `settings.json`, no `../` paths), checks the staged exe and `offsets.default.json` hashes, and runs the new exe with `--version` before it writes a pending update record. A newer release downloads and stages on its own after the startup check, the ten-minute check or a focus check; the update page has an `Install now and restart` button and the header button reads `update ready` once a build is staged.
- **Hidden helper with backup and rollback**: on the next start (or from the button) a hidden PowerShell helper waits for the old process, checks the staged exe hash again, keeps the old exe as `combat-wraith.exe.bak`, swaps the exe and the data files, checks `--version` again, starts the new build and restores the backup when any step fails. `offsets.json` and `settings.json` are never copied or replaced. A version that fails to install is recorded in `failed-update.json` and skipped for a day, so a bad release cannot loop. The helper writes `%LOCALAPPDATA%\combat-wraith\update.log` and never shows a window.
- **Tests**: `src/update_test.cpp` adds checks for the digest parse, the zip allowlist, the pending and failed records, the script text and, on Windows, the real unpack, stage, apply and rollback steps against temp folders and a fake exe copied from the test binary. `src/menu_test.cpp` adds checks for the `Install now and restart` button and the `update ready` header state. Research in `docs/RESEARCH-R77.md`.

## Unreleased

- **UI refresh (menu, overlay, replay)**: the menu moves to ink surfaces with paper text, accent-filled selected segments and primary buttons, a W brand mark, a 3 px accent strip, a 24 px page title, ring slider knobs, keycap footer binds and a rail bar that slides between pages. The overlay HUD pill, ESP boxes, health bars, distance text, aim FOV ring, radar and clip toast get the same ink palette and dark edges. The replay page gets a new palette and type scale, sentence-case card heads, a section nav, a skip link, five grouped button rows, a sticky scrubber bar, a back-to-top link and a dark ring around player dots. Research in `docs/RESEARCH-R76.md`.
- Tests: `src/menu_test.cpp` adds checks for the 24 px title, keycap footer, accent selected cell, card top edge, brand mark, solid toast and the sliding rail bar; `src/replay_test.cpp` adds checks for the theme colour, skip link, section nav targets, grouped bar, sticky transport, ink palette, sentence-case section titles, back-to-top link and player dot ring; `tools/replay_browser_test.js` checks the section nav, the sticky bar and the anchor offset; `tests/fixtures/menu-720x680.png` is regenerated for the new look.
- **Angle write actually writes**: `Game::writeAngle` resolves the chain first and then escalates the process handle to write access on demand (the same path patches use), so the `angle write` aim method writes the view angles when `write_yaw_chain` and `write_pitch_chain` are set in `offsets.json` instead of always falling back to the mouse. The aim card reads `needs write chains` while the shipped chains are empty, and the mouse fallback is used when either chain is missing.
- **Shipped offsets carry no dead patches**: the four 2024-dump patch entries that resolved to 0, 4 or 175 matches on the current build are removed from `offsets.json` and the built-in copy (`patches: []`). The patch table still reads custom entries from `offsets.json`, and the patches page explains the empty list.
- **Preview window stays at 80,80**: `Overlay::present` uses the overlay window's own rect when there is no game window, instead of `GetClientRect(nullptr)` moving the preview to 0,0.
- **Re-attach closes the old handle**: `Process::open` closes the previous handle before storing the new one.
- **Camera source diagnostic**: the movement-angle fallback is reported as `movement` again (`source = 3` was overwritten by `source = 2`), and a failed player-list read clears the root count instead of leaving the previous one.
- **Menu layout**: the appearance card in simple mode has four rows so the save buttons sit inside it; the patch table card reserves its note row.
- **Cleanup**: removed the duplicate `WRAITH_VERSION` block and the unused `kMethods` and `newerRelease` in `render.cpp`; the trace wait loop prints `still waiting` once per ten seconds instead of twice.
- Tests: fixture integration covers `writeAngle` (read-only start, empty chain refused, writable escalation, values read back), re-attach handle count, movement-angle camera source and a failed list read clearing the root count; menu tests cover the angle-write hint, the simple config card and the patch note; embedded offsets test checks the shipped JSON parses and carries no patches or write chains.

## 1.28.0 - 2026-12-22

- Crosshair opacity: the shape card on the crosshair page (advanced mode) gains a tenth row, `opacity` (20..100 %, default 100). One slider scales the alpha of the fill, the dark outline and the drop shadow together (`xhair::clampOpacity`, `xhair::opacityAlpha`), so the sight can sit quieter over a bright scene without changing its shape, colour or size; presets leave it alone. Shape rows are 28 px high (was 30) so the ten-row card still ends at 620 px, above the footer hints. Saved as `crosshair_opacity`, carried by export/import and known to `--settings-check`; research in `docs/RESEARCH-R75.md`.

## 1.27.0 - 2026-12-21

- **RGB speed in simple mode**: the crosshair card on the simple visuals page now cycles the hue speed as well when `rgb` is pressed again (normal 6 s -> fast 3 s -> slow 12 s -> normal), the same way the look card on the advanced crosshair page does; fixed colours keep the saved speed and hide the speed hint. The card hint reads `rgb speed: <name> (click rgb)` while `rgb` is armed.
- **Hint follows the click on the same frame** (fixes the portable `menu-clicks` check that failed on 1.26.0): the look card hint and the simple card hint are built from the colour and speed the click of the current frame will leave armed (`previewColour`, `crosshairHint`, `rgbCellRect` in `src/menu.cpp`), so pressing `rgb` already shows `rgb speed: normal (click rgb)` instead of trailing one repaint behind. The RGB cell rectangle is computed from the colour segment instead of a fixed box.
- Tests: `src/menu_test.cpp` adds 10 checks (same-frame fast hint in advanced mode, simple-mode RGB press cycle through normal/fast/slow, hints on the press frame, fixed colour keeping the speed and hiding the hint). Research note: `docs/RESEARCH-R74.md`.

## 1.26.0 - 2026-12-21

- RGB cycle speed: with the `rgb` crosshair colour armed, pressing the `rgb` cell again cycles the hue wheel normal (6 s, the 1.22.0 pace) -> fast (3 s) -> slow (12 s) -> normal (`xhair::huePeriod`, `xhair::rgbSpeedNext`, `xhair::rgbSpeedName`, `xhair::colorAt(index, seconds, period)`). The look card hint names the current speed (`rgb speed: fast (click rgb)`); fixed colours stay still and junk clamps to normal or slow. Saved as `crosshair_rgb_speed`, carried by export/import and known to `--settings-check`; presets leave it alone.

## 1.25.0 - 2026-12-21

- Crosshair drop shadow: the shape card on the crosshair page (advanced mode) gains a ninth row, `shadow` (off by default). With it on, a soft dark copy of the sight sits 1.5 px down-right under every arm, the ring and the dot, two pixels wider per side than the outline and lighter than it (`xhair::shadowShift`, `xhair::shadowSpread`, `xhair::shadowAlpha`, `xhair::shadowWidth`), so the outline keeps the crisp edge and the sight stays readable over bright backgrounds. Saved as `crosshair_shadow`, carried by export/import and known to `--settings-check`; presets leave it alone.

## 1.24.0 - 2026-12-21

- Crosshair outline edge slider: the shape card on the crosshair page (advanced mode) gains an `outline px` row, 1..6 px, default 2 (the fixed width every earlier look used). `xhair::outlineWidth(thickness, edge)` draws the arms and the ring with that edge and clamps junk values; saved as `crosshair_edge`, carried by export/import and known to `--settings-check`.

## 1.23.0 - 2026-12-21

- **Breathe crosshair**: the shape card on the crosshair page (advanced mode) gains a seventh row, `breathe`. With it on, the arms breathe between 86% and 100% of their length once every 1.6 seconds (`xhair::breatheScale`, `xhair::breathed`), so the sight keeps one readable size while it moves. The gap and the centre dot keep their size, the circle ring shrinks by the same scale, and the fixed colours and the RGB wheel work as before. Saved as `crosshair_breathe` (off by default), carried by export/import and known to `--settings-check`; presets leave it alone.


## 1.22.1 - 2026-12-21

- Fix the menu click tests for the seven-cell colour segment: the yellow cell moved left (348/7 = 49.7 px per cell), so the old click x landed on the new `rgb` cell and the portable `menu-clicks` target failed. No app code change over 1.22.0.


## 1.22.0 - 2026-12-21

- **RGB crosshair colour**: the colour segment on the crosshair page (advanced) and on the simple visuals card gains a seventh tint, `rgb`. With it the crosshair hue turns once every 6 seconds (`xhair::colorAt(index, seconds)` -> `xhair::wheel(hue)`), so the sight keeps cycling colour like the menu accent; the fixed colours (`white`, `green`, `cyan`, `red`, `pink`, `yellow`) ignore the clock. `xhair::colorCount` is 7 and `crosshair_color` clamps to 0..6. Presets keep their fixed colours.


## 1.21.0 - 2026-12-21

- **Crosshair presets**: the shape card on the crosshair page (advanced mode) gains a `preset` segment with four built-in looks (`classic`, `precision`, `ring`, `speed`). One click sets style, arm length, gap, thickness, centre dot, outline and colour together, so a player never tunes five rows by hand. `classic` is the default cross (white, 8 px arms, 4 px gap, dot and outline on); `precision` is a white centre dot; `ring` is a cyan circle with a dot; `speed` is a red cross with longer arms and no dot. The pure table lives in `src/xhair.hpp` (`xhair::preset`, `xhair::presetName`), so the overlay, the menu and the native tests share the same numbers. The preset segment is the sixth row of the shape card and fits the 390 px frame; the value rows above it keep their positions and saved settings keep working.

## 1.20.0 - 2026-12-20

- **Crosshair overlay**: a custom crosshair at the centre of the screen, drawn on the foreground layer above the boxes and the radar, independent of the ESP switches. Four styles (`cross`, `dot`, `circle`, `T`), arm `length` 2..30 px, `gap` 0..20 px, `thickness` 1..6 px, a centre dot, a dark outline (`thickness + 2` px) and six colours (`white`, `green`, `cyan`, `red`, `pink`, `yellow`). It also shows over `--test-overlay` and the live overlay.
- **Crosshair page** (advanced mode, ninth rail slot, `--page 8`): a master card (on/off, style segment, colour segment) and a shape card (length, gap, thickness sliders; centre dot and outline toggles; one note line). Simple mode keeps one crosshair card on the visuals page with the switch, the style and the colour. The page change uses the same 180 ms fade and the RGB accent keeps cycling.
- Saved as `crosshair`, `crosshair_style`, `crosshair_length`, `crosshair_gap`, `crosshair_thickness`, `crosshair_dot`, `crosshair_outline` and `crosshair_color`; clamped on load (style 0..3, length 2..30, gap 0..20, thickness 1..6, colour 0..5), carried by export/import and known to `--settings-check`. Presets do not touch the crosshair.
- `--shot-size WxH` (with `--shot`) renders any menu page at that size (320..4096 by 240..4096), so the menu can be captured at 1920x1080, 1440x900 and 390x844; `docs/renders/` carries the new crosshair page and simple visuals card at those three sizes. `--page` accepts 0..8 in both the overlay and the software preview.
- `src/xhair.hpp`: pure geometry shared by the overlay, the menu and the native tests. `tests.cpp` adds 32 checks (cross, T, dot, circle, clamping, palette, settings round trip) and `src/menu_test.cpp` adds 23 new checks (page, rail slot, every control at 100 % and 150 %, simple-mode card) plus the 390 px fit sweep over every rectangle and label.

## 1.19.1 - 2026-12-20

- **Real cause of the closing console**: the single-file `combat-wraith.exe` download had no `offsets.default.json` beside it. The first load failed with `offsets.default.json is missing; reinstall the release`, printed one line and exited with code 1, so a double-click showed a console for a second and closed. The default offsets are now built into the exe (`src/offsets_default_embedded.hpp`, regenerated from `offsets.json`): the order is `offsets.json` -> `offsets.default.json` -> built-in, and the built-in copy is written to `offsets.json` on first run. A lone exe now starts and opens the menu.
- **`startup.log`**: every launch appends its steps to `%LOCALAPPDATA%\combat-wraith\startup.log` (version, exe folder, offsets source, config ok, mode, overlay ready or the exact fatal step, exit), so a start that closes leaves a trace on disk without a visible console.
- **`--selftest`** also reports `embedded_offsets readable`.
- `src/sdk.hpp`: `Offsets::loadFromString` is the single parser behind `load`, `offsets.default.json` and the built-in copy.

## 1.19.0 - 2026-12-20

- **Startup fix**: a double-click on `combat-wraith.exe` with no game running used to flash a console for a second and close (`[attach] no process with GameAssembly.dll loaded`, exit 1). The console of a double-click (sole process on that console) is now hidden at once; when the game is not running and no inspection flag was given, the menu opens in a plain preview window (`[attach] ... opening the menu without a game`) instead of exiting. Inspection flags (`--verify`, `--dump`, `--dump-classes`, `--calibrate`, `--prepare`, `--trace`, `--scan-patches`) still fail loudly without the game.
- **Crash log**: an unhandled exception appends `crash version=... code=... address=...` to `%LOCALAPPDATA%\combat-wraith\crash.log`.
- **`--selftest`**: checks offsets, settings, exe-folder write access and prints + appends the report to `%LOCALAPPDATA%\combat-wraith\selftest.log`; listed in `--help` and README.
- Version 1.19.0 in `.github/version`, project files, README and the replay page footer.

## 1.18.0 - 2026-12-19

- Add a **first blood** card to the replay (`#first-blood`): the earliest recorded down or wipe in the trace with its side, time and frame (`blue · 1 s`, `First blood: blue went down at 1 s (frame 1).`), plus a `first blood` row in **Check my setup** (`#doctor-firstblood`). A trace without downs reads `no downs` and `No recorded downs in this trace.` (`missing: no downs`).
- `src/replay_test.cpp` adds 4 checks (first blood on a two-down trace, note text, setup row, empty trace); `tools/replay_browser_test.js` checks the card, its side/time and setup row on the events fixture.
- Version 1.18.0 in `.github/version`, project files, README and the replay page footer.

## 1.17.0 - 2026-12-19

- Add a **down pace** card to the replay (`#down-pace`): the average time between recorded down and wipe events across the trace and the fastest pair with its later down time and side (`2 s avg · fastest 1 s`), plus a `down pace` row in **Check my setup** (`#doctor-downpace`). A single down reads `1 down · no pair yet` and `Downs are recorded, but no two are apart.`; a trace without downs reads `no downs` and `No recorded downs in this trace.`.
- `src/replay_test.cpp` adds 6 checks (single down calm state, three-down trace with down and wipe events, fastest pair side and time, setup rows, empty trace); `tools/replay_browser_test.js` checks the card, its setup row and text on the events fixture.
- Version 1.17.0 in `.github/version`, project files, README and the replay page footer.

## 1.16.0 - 2026-12-19

- **Automatic update checks**: the overlay now asks GitHub by itself at open, every 10 minutes and when its window comes back to the foreground (`wraith::update::autoTick` + pure `autoCheckDue`), throttled so focus never shortens the interval and alt-tabbing cannot spam requests. The header update button and the short changelog still appear only when a newer tag truly exists; the resumable download verifies SHA-256 before naming the zip.
- **Highlight clips**: F9 (or `save highlight clip` on the config page, in Simple and Advanced) writes `clips/highlight-<local timestamp>.json` beside the exe with the last 30 seconds of match state (players, blue/red counts, roots, camera) and timestamped events (player appeared/gone, camera lost, match in view), confirmed by a toast. The ring buffer is bounded (64 samples, 96 events) and the file name is digits only.
- `src/update_test.cpp` adds 11 checks: the 10-minute interval, focus after and inside the 60 s gap, clock moved backwards, ring trim and caps, stale event rejection, JSON fields and digits-only file names.

## 1.15.0 - 2026-12-19

- Add a **damage rhythm** card to the replay (`#damage-rhythm`): the hit rate between the first and the last recorded hit (`0.5 hits/s`), the busiest side and the per-side average gap between its hits, the longest same-side gap, and a `damage rhythm` row in **Check my setup** (`#doctor-damagerhythm`). A trace with one hit reads `1 hit \u00b7 single` and `One recorded hit; a rate needs at least two.`; a trace with no hits reads `no hits` and `No recorded hits in this trace.`. Uses the same extracted hit events as the hit cards.
- `src/replay_test.cpp` adds 5 checks (rate between first and last hit, single hit calm state, no hits empty state, setup row); `tools/replay_browser_test.js` checks the card, its setup row and that it fits 360 px; `docs/renders/` regenerated at 1920x1080, 1440x900, 1366x768, 1280x800, 1024x768 and 390x844.


## 1.14.0 - 2026-12-19

- Updater **resumable download with retries**: `src/update_download.hpp` adds a pure state machine (`downloadResumable`) and a WinHTTP Range fetch (`winHttpFetchRange`). Transient failures (network error, short body, 429, 5xx) retry up to 4 times; a partial file is kept as `.part` and the next attempt resumes with `Range: bytes=<have>-` (206 appends, 200 restarts from zero, 416 with a complete part is accepted when its hash matches); 400/403/404/410 fail at once; a wrong SHA-256 drops the part and retries from zero at most once, then fails. The checksum list is fetched with up to 3 attempts and the asset is only named after its SHA-256 matches.
- `src/update_test.cpp` adds 11 checks: the 503-twice-then-200 retry, Range resume, 200 ignoring Range, 416, 404 no retry and wrong hash, plus a loopback HTTP server exercising 503, full 200, 206 resume, kept-part resume and 416 end to end.

## 1.13.0 - 2026-12-18

- Add a **time alive** card to the replay (`#time-alive`): seconds each side had at least one living player over the recorded frames (`blue 3 s · red 3 s`), the share of recorded time (`data-blue-pct`, `data-red-pct`), the wiped seconds per side in the note, and a `time alive` row in **Check my setup** (`#doctor-timealive`). An interval counts for the side that is alive at its end frame; a trace with no recorded time reads `No recorded time between frames with a living player.` and `missing: no time`.
- `src/replay_test.cpp` adds 4 checks (portable suite: 448); `tools/replay_browser_test.js` checks the card, its setup row and that it fits 360 px; `docs/renders/` regenerated at 1920x1080, 1440x900, 1366x768, 1280x800, 1024x768 and 390x844.

## 1.12.0 - 2026-12-18

- Add a **session stats** card to the replay (`#session-stats`): the trace length, frame count, hits and downs, and the K/D per side (`blue 2 · red 0.5`), counted as downs caused divided by downs suffered. A side that never went down reads `no deaths`, and a trace without downs reads `no downs` with `No recorded downs in this trace.`. It sits after the hit streak card and is listed in **Check my setup** as `session stats` (`#doctor-session`).
- Add a **binds** page to the overlay (`binds`, advanced mode only): the four overlay keys saved in `settings.json` (`menu`, `aim`, `trigger`, `overlay toggle`) and the replay keys a viewer reaches for first (`Space`, `Left / Right`, `Home / End`, `E`, `M`, `H`), with a note that `?` in the replay opens the full key list. `--page` now accepts 0..7.
- `src/replay_test.cpp` adds 8 checks: the events trace, the empty trace and a five-frame trace with two red downs and one blue down (blue 2, red 0.5); `src/menu_test.cpp` adds checks for the binds page, its rail slot and the wrap; `src/flags_test.cpp` accepts page 7 and rejects page 8; `tools/replay_browser_test.js` checks the card, its setup row and that it fits 360 px.

## 1.11.0 - 2026-12-18

- Add a **hit streak** card to the replay (`#hit-streak`): the longest run of recorded hits landed by one side with no hit from the other side in between (`streak 3 · gap 2 s`), which side lands it, the time the run starts, and the longest quiet gap between two recorded hits. It has a **Jump to** button (`#hitstreak-jump`) to the first hit of the streak, a one-hit trace reads `streak 1 · gap —` with `Only one recorded hit, so there is no gap yet.`, and a trace without hits reads `no hits`. It sits after the hit distance card and is listed in **Check my setup** as `hit streak` (`#doctor-hitstreak`).
- `src/replay_test.cpp` adds 7 checks: the one-hit rhythm trace, the empty state, and a ten-frame trace with three red hits then two blue hits (run 3 red from 1 s, gap 2 s).

## 1.10.0 - 2026-12-18

- Add a **hit distance** card to the replay (`#hit-distance`): every recorded hit is binned by the distance between the nearest living players at that frame — close under 1000 units, mid under 2500, far at 2500 and above — with the average distance (`close 1 · mid 1 · far 1`, average `1666.7 units`). A trace without hits reads `no hits`; a hit with no frame where both sides live reads `no shared frame`. It sits after the time to first hit card and is listed in **Check my setup** as `hit distance` (`#doctor-distance`).
- `src/replay_test.cpp` adds 11 checks: the close-only rhythm trace, one hit per band with the real average, and the empty states.

## 1.9.0 - 2026-12-18

- Add a **time to first hit** card to the replay (`#time-to-first-hit`): how long after the first recorded frame the first hit lands (`1 s`), which side lands it and how long the other side takes to answer (`First hit lands 1 s into the trace (red); blue answers 1 s later.`), with a **Jump to** button (`#first-jump`) to that hit. A single-side trace says `<other> has no recorded answer.`; a trace without hits reads `no hits`. It sits after the hit burst card and is listed in **Check my setup** as `time to first hit` (`#doctor-first`).
- `src/replay_test.cpp` adds 7 checks for the card, the jump handler and the two empty states; `tools/replay_browser_test.js` checks the card, the jump button and that it fits 360 px.

## 1.8.0 - 2026-12-18

- Add a **simple / advanced** switch at the bottom of the rail (`simple` is the default, saved as `ui_mode`). Simple lists only visuals, aimbot and config: the visuals page keeps `esp master`, `boxes`, `health bars` and `distance`; the aim page keeps `aimbot`, `fov`, `smooth x` and `aim toggle`; the config page keeps the keys, `dark theme`, `accent` and `save settings`. Advanced lists every page and every row, including presets, the trigger card, radar, patches, info, update and export/import. Switching to simple from a hidden page lands on visuals, and the choice is saved at once.
- A page change fades and rises in 180 ms with `transform` and `opacity` only. A host with no clock (previews, tests, reduced motion) snaps to the end state.
- The header **update button** and the `what's new` changelog line now show only when a newer release truly exists. Up to date, checking or a failed check draw no button; the update page in advanced mode still offers `Check now` and `Open release page`.
- Add a **hit burst** card to the replay (`#hit-burst`): the most recorded hits inside any 5 s window (`4 hits in 5 s`), the window start and the side split (`blue 2, red 2`), with a **Jump to** button (`#burst-jump`) to the first hit of that window. It sits after the hit rhythm card and is listed in **Check my setup** as `hit burst` (`#doctor-burst`).
- `src/menu_test.cpp` adds checks for the simple/advanced switch, the hidden rows, the saved choice, the page fade and the update button rule; `tests.cpp` covers `ui_mode` load, clamp and wrong type; `src/replay_test.cpp` adds 8 checks for the hit burst; `tools/replay_browser_test.js` checks the burst card and its jump button; `tests/fixtures/menu-720x680.png` is refreshed for the simple default.

## 1.7.0 - 2026-12-17

- Add a **hit rhythm** card to the replay (`#hit-rhythm`): the average time between consecutive recorded hits per side (`blue 1.5 s avg · red 2 s avg`) and the closest pair of hits on one side (`Fastest pair: blue hits 1.5 s apart at 2 s.`), with a **Jump to** button (`#rhythm-jump`) to the pair's first frame. It sits after the longest quiet gap card and is listed in **Check my setup** as `hit rhythm` (`#doctor-rhythm`).
- Only hit events count. One hit on a side reads `blue 1 hit` and the card says `no pair yet`; a trace without hits reads `no hits` and `No recorded hits in this trace.` The card uses the flat closest-card style, so it adds no shadow or gradient.
- `src/replay_test.cpp` adds 12 checks (a four-hit fixture, a single-hit trace, an empty trace and the jump handler); `tools/replay_browser_test.js` checks the single-hit state and that the card fits 360 px.

## 1.6.0 - 2026-12-17

- Add a **shown event summary** strip to the replay event list (`#events-summary`): pill chips count the events the filter and search leave visible (`shown`, `hits`, `downs`), split them by side (`blue`, `red`) and name their time span (`span 1.5-3.0 s`); it follows every filter, search and bookmark change and reads `no shown events` when nothing matches.
- The chips rise in 180 ms with `transform` and `opacity` only (`cw-sum-in`), and the existing `prefers-reduced-motion` rule turns the animation off.
- `src/replay_test.cpp` adds 3 checks; `tools/replay_browser_test.js` checks the strip under a filter, a search and an empty result.

## 1.5.0 - 2026-12-17

- Add a **download shown** button to the replay event list (`#events-csv`, `#events-csv-status`): it exports the visible events as `combat-wraith-replay-N-frames-events.csv` with a `time_s,type,label,frame,team` header, the same rows the type filter and search show, and disables itself when nothing matches.
- `eventsCsvText()` / `downloadShownEvents()` in the replay script quote with `eventsCsvCell` and report `events csv saved · N events`.
- `src/replay_test.cpp` adds 3 checks; `tools/replay_browser_test.js` downloads the CSV in Chromium and checks the name, header, rows and the disabled state.

## 1.4.0 - 2026-12-17

- Add a **visible update button** to the header of every page: it reads `check update`, `checking`, `up to date`, `update X.Y.Z` or `retry update` from the release state and opens the update page on click (never hidden inside the rail or a submenu).
- `menu::layout::updateButton(label)` keeps the button left of the status pill and inside the header; the update page keeps the short changelog line (`what's new`), `Check now`, `Open release page` and the verified zip download.
- `src/menu_test.cpp` adds 3 checks for the header button position and click; the update, drawlist and replay suites stay green.

## 1.3.0 - 2026-12-16

- Add a **drill plan** to the replay space section: up to four drills compiled from the recorded metrics (largest health drop, closest fight, worst streak and longest quiet gap), each with its duration, reason and a **Jump to** button to the source frame (`#drill-plan`, `.drill-item`, `.drill-jump`). A trace with no supporting metric shows `No drill plan yet` instead of an invented drill.
- Add a local **aim profile** to the card: sensitivity (1-100, default 30) and FOV (60-120, default 90) inputs persist under `cw-aim-profile`, clamp bad values, update the card head, and appear in **Check my setup** (`drill plan` row). **copy plan** copies the profile and every drill with a clipboard fallback and reports `plan copied · N drills` or `copy failed`.
- `src/replay_test.cpp` adds 13 checks (portable suite: 444); `tools/replay_browser_test.js` drives profile edits, reload persistence, drill jump, copy status and the 360 px fit. Renders regenerated at 1920x1080, 1440x900 and 390x844; `docs/ROUND73.md` records sources and limits.

## 1.2.62 - 2026-12-16

- Add **bookmark labels** to the replay: each saved bookmark chip has a `label` button that opens a 40-character inline field; Enter or blur saves, Escape cancels, an empty value clears. The label shows on the chip (`2.0 s · clutch`), on the bookmark's event-list row (`bookmark · clutch`), in the JSON manifest (`label` field) and as a third column in the HTML report. Labels persist apart from the frame list under `cw-bookmark-labels`, and removing a bookmark drops its label.
- Add **down navigation** to the replay: `Prev down` and `Next down` buttons (`#prev-down`, `#next-down`) jump between the frames of recorded down and wipe events, skipping hits; both disable at the ends. `,` and `.` do the same from the focused stage, the key list and shortcuts line name them, and the buttons follow every frame draw.
- `src/replay_test.cpp` adds 10 checks (portable suite: 431); `tools/replay_browser_test.js` drives inline label edit/cancel/clear, label persistence across reload, labeled event rows, manifest label, down buttons, disabled ends and `,`/`.` keys. `tools/render_pages.js` adds 1440x900 and 390x844 renders; `docs/ROUND72.md` records sources and limits.

## 1.2.61 - 2026-12-16

- Add a **movement** card to the replay space section: total recorded path length per side (`data-blue`, `data-red`, `data-blue-speed`, `data-red-speed`), the fastest single step (`data-distance`, `data-side`, `data-slot`, `data-time`, `data-frame`) with a **Jump to** button (`#move-jump`) for its frame, average speed while counted in the note, and a `movement` row in **Check my setup**. Players are matched by side and recorded order, and a step counts only when both frames hold the same number of players on that side and the matched slot is alive in both, so a join, death or reorder never reads as a teleport. A static trace says `No player moved between recorded frames.`; a trace with one side per frame explains itself.
- Add a **top zone** card to the same section: the 16 by 16 grid and bounds the map cells already use, weighted by the recorded time each living player spent in a cell, naming one cell per side with its seconds (`data-blue-zone`, `data-blue-seconds`, `data-red-zone`, `data-red-seconds`, `data-grid="16"`; columns A to P, rows 1 to 16) and a `top zone` row in **Check my setup**. A trace with no player time shows `no zones` and `missing: no zones`.
- `src/replay_test.cpp` adds 17 checks (portable suite: 422) with a walking fixture and the static and empty states; `tools/replay_browser_test.js` drives the new `--write-move-html` fixture, checks both cards, the jump button, the setup rows and the 360 px fit. `tools/render_pages.js` now renders 1024x768 too (`docs/renders/replay-1024x768.png`); `docs/ROUND71.md` records the features, sources and limits.

## 1.2.60 - 2026-12-16

- Add **event search** to the replay event list: `#event-search` filters rows by text on top of the five type filters, reports `data-query` and `shown of total`, explains `no events match "<query>"` when nothing fits, and combines with hits/downs/bookmarks/other. `/` focuses the search on the focused stage and `Escape` inside the field clears it; `#event-search-clear` clears it with a click and stays disabled while empty.
- Add **copy shown** to the same toolbar: `#events-copy` copies only the rows passing the type filter and search (time, kind, label, one per line) with a clipboard fallback to a hidden textarea, disables itself when no rows show, and reports `events copied · N event(s)` or `copy failed` in `#events-copy-status`.
- `src/replay_test.cpp` adds 5 checks (portable suite: 405); `tools/replay_browser_test.js` drives search, clear, `/` focus, Escape, empty state, copy with one and zero rows, and filter+search combinations, and checks the page fits 360 px. Renders regenerated at 1920x1080, 1366x768 and 1280x800; `docs/ROUND70.md` records the features and limits.

## 1.2.59 - 2026-12-16

- Add a **longest quiet gap** card to the replay: the longest span between the trace's first frame, the recorded hits and downs and its last frame that holds no hit or down, in seconds with the start and end names and a **Jump to** button for the first quiet frame. The card carries `data-seconds`, `data-start`, `data-end`, `data-start-frame` and `data-end-frame`, a trace with no events calls the whole trace quiet and a trace with fewer than two frames says `Fewer than two frames in this trace.`. **Check my setup** gains a `quiet gap` row with the same value.
- Add a **PNG snapshot export** to the replay: the `snapshot` button (or `P`) downloads `combat-wraith-replay-<frames>-frames-frame-<n>.png`, the current stage drawn to the canvas, and the status line `#snapshot-status` confirms `snapshot saved · frame N` or reports a refused export. The keys card and the shortcuts line name `P`.
- Add an **aim toggle** option to the overlay: the `aim toggle` row on the aim page turns the aim key into an on/off switch instead of hold-to-aim. It is saved as `aim_toggle`, known to the settings loader, printed by export and carried by import.
- `src/replay_test.cpp` adds 22 checks (portable suite: 400), including a late-gap fixture; `tests.cpp` adds the aim toggle checks and now runs the accent/box and config I/O suites that were defined but never called; `src/menu_test.cpp` clicks the aim toggle row; `tools/replay_browser_test.js` reads the quiet gap, presses its jump button, downloads the snapshot with the button and `P` and checks the PNG signature.
- Regenerate the replay renders at 1920x1080, 1366x768 and 1280x800; `docs/ROUND69.md` records the features, sources and limits.

## 1.2.58 - 2026-12-16

- Expand the replay **event list** filter to five groups with live counts: `all`, `hits`, `downs`, `bookmarks` and `other` (the last is an honest empty state for unknown event types). Saved bookmarks join the list as real `bookmark` rows and update when a bookmark is added or removed; every button carries `aria-pressed`, the counts update in `#ev-count-*`, `E` cycles the five filters, and an empty result explains itself (`no bookmarks yet · press B to save this frame`, `no other events in this trace`, `no matching events`). **Check my setup** reports the total rows including bookmarks.
- Add a **worst streak** card to the replay: the longest run of consecutive recorded downs or wipes by one side without a down by the other side in between, with `data-count`, `data-side`, `data-start`, `data-end`, `data-start-frame`, `data-end-frame` and a `streak-jump` button for the first frame. A single down reads `blue 1 down`; a trace without downs says `No downs in this trace.` and **Check my setup** gains a `worst streak` row.
- `src/replay_test.cpp` adds 11 checks (portable suite: 378), including a two-down streak fixture; `tools/replay_browser_test.js` covers bookmark rows, the five filters, the empty states, the filter cycle, worst streak data and its jump. Renders regenerated at 1920x1080, 1366x768 and 1280x800; `docs/ROUND68.md` records the features and limits.

## 1.2.57 - 2026-12-16

- Add an **overlay toggle key** to the config page: the fourth key chip (`overlay key`, default `F8`, saved as `overlay_key`) hides the ESP boxes, the radar, the HUD and the test targets while the overlay stays attached and running; the menu key still opens the panel. The loader clamps it to 1..255, export/import carries it, `--settings-check` prints it in the key line and names it in the shared-key report, and the conflict check covers all three pairs.
- Add a **biggest drop** card to the replay: the largest recorded health loss of one player between two consecutive frames, named by side and recorded slot (`blue 2 -90 hp`) with `data-hp`, `data-side`, `data-slot`, `data-time`, `data-frame` and a `drop-jump` button for that frame. A trace without a same-side pair says `No health drop in this trace.`, and **Check my setup** gains a `biggest drop` row. The card reuses the flat closest-fight surface and fits 360 px.
- Fix **`--settings-check`**: a clean file printed the keys and then fell through into the overlay start path and exited 1. It now exits 0; 6 and 7 still mean a shared key and unknown keys.
- `src/replay_test.cpp` adds 10 checks (portable suite: 365). `tests.cpp` covers the F8 default, the overlay shared-key pairs and the clamp; `src/menu_test.cpp` clicks the overlay key chip; `tools/check_settings_check.py` runs the built exe through the clean, clamped, shared-key and unknown-key cases and is registered in `ctest` on Windows. `tools/replay_browser_test.js` reads the card, presses `drop-jump` and checks the 360 px fit. Renders regenerated at 1920x1080, 1366x768 and 1280x800; `docs/ROUND67.md` records the feature, sources and limits.

## 1.2.56 - 2026-12-16

- Add an **HTML report export** to the replay: the `report` button (or `R`) downloads `combat-wraith-replay-<frames>-frames-report.html`, a standalone dark page with the recorded frames, duration, events and bookmarks, blue and red health lost and downs, the event table, the saved bookmark table and a note explaining that health lost is summed between recorded frames and that the trace has no attacker ids. The status line (`#report-status`) confirms `report saved` or reports a refused save, the key list and shortcuts line name `R`, and the report fits 360 px with no shadow or gradient.
- `src/replay_test.cpp` adds 9 checks (portable suite: 355) for the report button, status line, summary/text/export functions, standalone document, `R` key, key-list row, shortcuts line and lowercase label. `tools/replay_browser_test.js` opens the page, triggers the download from the button and from `R`, reads the saved HTML and checks the summary rows and 360 px fit.
- Regenerate the replay renders at 1920x1080, 1366x768 and 1280x800; `docs/ROUND66.md` records the feature, sources and limits.

## 1.2.55 - 2026-12-16

- Add a **death recap** card to the replay: every recorded down or wipe is a row under the damage section with its time, the side that went down, the health each side lost in the five seconds before it and a **jump** button for that frame. Rows carry `data-team`, `data-frame`, `data-time`, `data-blue-lost` and `data-red-lost`, the list caps at 64 rows and the note says how many downs were left out, and a trace without downs says `No downs in this trace.`. **Check my setup** gains a `death recap` row with the last window losses.
- Add a **themes panel** to the replay: the `themes` button opens a dialog with `carbon`, `amber`, `lime`, `sky`, `rose` and `rgb` accents. A named accent sets a static edge and ink colour, `rgb` keeps the animated hue (paused under reduced motion), the choice survives a reload through `localStorage` (`cw-accent`), and the RGB toggle returns to amber when switched off. Escape, the close button and the backdrop close the panel.
- `src/replay_test.cpp` adds 37 checks for the death recap, the sample cap and the themes panel (portable suite: 346 checks). `tools/replay_browser_test.js` reads the recap row and jumps with it, opens the themes panel, picks lime, reloads to prove the persistence, returns to rgb and proves the hue moves.
- `tools/render_pages.js` now renders the replay at 1280x800 too (`docs/renders/replay-1280x800.png`); the 1920x1080 and 1366x768 renders are regenerated. `docs/ROUND65.md` records the features, sources and limits.

## 1.2.54 - 2026-12-16

- Add a **damage heatmap** to the replay stage: the `heatmap` button (or `H`) overlays a flat 16x16 grid weighted by recorded health drops and downs, blue or red by the side that took the damage, and the bar reports `heatmap · N hits on M cells · K downs`. `#heat` keeps `aria-pressed`, the stage exposes `data-heat`, `data-heat-cells` and `data-heat-downs`, and the toggle stays off by default. No player ids are invented: samples are matched by side plus recorded order, the same rule the roster uses.
- The keyboard key list and shortcuts line name `H`; the active heatmap button takes the RGB accent like the other toggles. Cells are flat translucent fills with no gradient or shadow.
- `src/replay_test.cpp` adds 10 checks (portable suite: 309 checks). `tools/replay_browser_test.js` presses the button and `H`, checks the counts (`5 hits on 2 cells · 1 down` on the fixture), confirms the canvas changes, and checks the keys card count (16).
- Regenerate the replay renders at 1920x1080 and 1366x768; `docs/ROUND64.md` records the feature, sources and limit. `docs/BUILD.md` is unchanged: the portable Linux/macOS build and the Ubuntu `portable build` workflow were already present and stay green.

## 1.2.53 - 2026-12-15

- Add a **closest fight** card to the replay space section: it scans every recorded frame for the smallest distance between a living blue player and a living red player, names the distance, the second and both players (`blue 2`, `red 1`), and offers a **Jump to** button for that frame. The section carries `data-distance`, `data-time`, `data-frame`, `data-blue-slot` and `data-red-slot`; a trace without an opposing living pair says `no shared fight`. **Check my setup** gains a `closest fight` row.
- Add a **CSV export** to the replay: the `csv` button (or `V`) downloads `combat-wraith-replay-<frames>-frames.csv` with a header row and one row per recorded player per frame (`frame,time_s,player,team,slot,x,z,hp`), quoting any cell that needs it, and the bar reports `csv saved · N rows`. The keys card and the shortcuts line name `V`.
- `src/replay_test.cpp` adds 16 checks for the closest-fight card, its jump button, its empty state, the doctor row, the CSV header, the export status and the `V` key (portable suite: 299 checks). `tools/replay_browser_test.js` reads the closest-fight values, presses its jump button, downloads the CSV with both the button and `V` and checks the header and rows, and counts the new key card row.
- Regenerate the replay renders at 1920x1080 and 1366x768; `docs/ROUND63.md` records both features and the trace limit.

## 1.2.52 - 2026-12-15

- Add a **player roster** card to the replay: a table under the controls lists the recorded players in the current frame, numbered per side in recorded order (`blue 1`, `blue 2`, `red 1` ...), with the recorded health and the distance to the nearest living enemy. The section carries `data-rows`, `data-blue` and `data-red`, each row carries `data-team`, `data-slot`, `data-hp` and `data-nearest`, and an empty frame says `no players in this frame`.
- Add a `roster` row to **Check my setup** naming how many rows the current frame has. The card follows the scrubber and playback through the same draw path as the bookmark and event buttons, and its note states that the trace has no player ids.
- `src/replay_test.cpp` adds 10 checks for the roster markup, the counters, the nearest-enemy rule, the doctor row and the flat style (portable suite: 283 checks). `tools/replay_browser_test.js` reads the roster at frame 1, steps to frame 2, jumps to the last frame where a player is down and checks the card stays inside the page.
- Regenerate the replay renders at 1920x1080 and 1366x768; `docs/ROUND62.md` records the feature and the limit.

## 1.2.51 - 2026-12-15

- Add the portable headless CLI `combat-wraith-cli` (`src/cli_main.cpp`): `--replay`, `--replay-summary`, `--out`, `--version` and `--help` build on Windows, Linux and macOS, turn a saved trace into the same replay page and exit 5 on a missing or invalid trace without writing a file.
- `CMakeLists.txt` now builds `combat-wraith-core` (replay builder, page, CSS, script and helpers) on every host and puts ImGui, DirectX 11, `combat-wraith.exe` and the Win32 `combat-wraith-tests` behind `if(WIN32)`. Linux and macOS configure cleanly without Windows libraries.
- `.github/workflows/linux-menu.yml` becomes the `portable build` workflow: it builds every portable target, runs all `ctest` tests, writes a replay page with the CLI and opens both the fixture page and the CLI page in headless Chromium.
- Add `tools/check_cli.py` and `tests/fixtures/trace.json`, registered in `ctest` as `cli-replay`.
- Replay polish: primary buttons keep 40 px touch targets, small labels are at least 12 px, focus rings use the blue accent, text selection uses the accent ink, and buttons have short 140-160 ms colour and transform transitions. No gradient and no shadow are added.
- `docs/BUILD.md` adds the Linux/macOS prerequisites, portable target table and the Windows-only list; `docs/RESEARCH-56.md` and `docs/ROUND61.md` record the sources and limits.
- Fix the non-Windows configure: the vendored `third_party/imgui` include directory is set before the Windows block, so the software menu preview finds `imstb_truetype.h` and the portable build compiles every target on Linux/macOS.

## 1.2.49 - 2026-12-15

- Add an **accent picker** to the config page: `carbon` (default flat slate), `amber`, `lime`, `sky`, `rose` and `rgb`; `rgb` cycles the hue from the clock and holds still when Windows animations are off. The old violet accent is gone from the overlay and the menu.
- Add **per-axis aim smoothing**: the aim page now has `smooth x` and `smooth y` sliders (1 to 30), saved as `aim_smooth` and `aim_smooth_y`; presets set both axes and a mismatch marks the profile as custom.
- Add **box style** and **box fill** on the visuals page: full boxes or corner brackets, and an optional faint fill, saved as `box_style` and `box_filled`. Geometry lives in `src/esp_shape.hpp`.
- Add **export config** and **import config** on the config page: export writes `settings.export.json` beside the exe, import validates and clamps the file and reports `imported`, clamped or skipped values, and refuses missing, corrupt or blockless files.
- Add a **side scoreboard** to the replay: hits taken, damage dealt, downs and k/d per side, built only from the recorded frames (the trace has no player ids, so rows are sides). Data attributes expose the same numbers.
- Render the ESP box from `src/esp_shape.hpp`, add `src/accent.hpp`, and extend the pure tests with accent, geometry, new settings clamps and export/import checks. `test_theme_default.py` now guards the accent picker, the rgb clock and both config buttons.
- Replay renders regenerated at 1920x1080 and 1366x768; `docs/ROUND60.md` records the sources and the trace limit.

- Add **movement trails** to the replay stage: the `trails` button (or `T`) draws each player's path from the first frame to the current one, blue and red by side, and the stage reports the trail point count in `data-trails`; the active button takes the RGB accent hue and the trails stay flat with no shadow or gradient.
- Add **manifest export** to the replay: the `export` button (or `X`) downloads `combat-wraith-replay-<frames>-frames.json` with the app name, version, frame count, duration, current frame and time, bookmarks and events; the bar shows `manifest saved · N bookmarks`, and the keys card and shortcuts line name `T` and `X`.
- `src/replay_test.cpp` adds 19 checks for trails, the manifest and both keys (portable suite: 259 checks). `tools/replay_browser_test.js` draws the trails by button and key, checks that the point count grows, and downloads the manifest with both the button and `X`, comparing every field with the page.
- `docs/BUILD.md` now lists every CI gate and describes `tests.bat` accurately; `docs/releasing.md` drops the duplicated publish block and names the assets and workflow trigger that really exist.
- Add an **event list** to the replay: every recorded hit, down and wipe is a row under the timeline with its time and side, clicking a row jumps to that frame and the current event row follows the frame. The `all` / `hits` / `downs` filter buttons (or `E` to cycle them) narrow the list, the counts show `shown of total`, **Check my setup** gains an `event list` row, and the chosen filter survives a reload through `localStorage`.
- Add **loop playback** (`loop` button or `L`) and remember the **playback speed** across reloads: with loop on the last frame wraps back to the first and playback keeps running instead of stopping; the loop switch survives a reload too. Both the loop button and the active event row take the RGB accent hue.
- The keyboard keys card names `L` (loop) and `E` (event filter); the shortcuts line and the stage label match. `src/replay_test.cpp` adds 16 checks (portable suite: 240 checks). `tools/replay_browser_test.js` clicks filter rows, presses `E` and `L`, proves the filter and the speed survive a reload, and waits for a real loop wrap while the Play button stays pressed.
- `build-replay-test.bat` now compiles `replay_page.cpp`, `replay_css.cpp`, `replay_script.cpp` and `replay_util.cpp` too, so it links a working `build\replay-test.exe` without CMake.
- Add **bookmarks** to the replay: the `bookmark` button (or `B`) saves or removes the current frame, saved frames show as chips under the controls that jump or remove on click, the count appears in **Check my setup**, and the list survives a reload through `localStorage`.
- Add a **keyboard keys** card to the replay: the `keys` button (or `?`) opens the full key list, and Escape, the close button, a backdrop click or `?` closes it and returns focus to the keys button. The shortcuts line now names `B` and `?`.
- The bookmark row takes the RGB accent hue when the current frame is saved; the row and the key card are flat: no shadow and no gradient.
- `src/replay_test.cpp` adds 18 checks for bookmarks, the key list and the new lowercase labels (portable suite: 224 checks). `tools/replay_browser_test.js` opens and closes the key list through the button, `?`, Escape and the backdrop, then saves, jumps, removes and reloads bookmarks in the real page. Renders at 1920x1080 and 1366x768 regenerated, plus `docs/renders/replay-keys-1366x768.png` with the key list open.
- Add **Prev event** and **Next event** buttons to the replay (also `[` and `]`): they jump straight to the next recorded hit or down and turn off at the ends of the trace. The buttons follow the current frame.
- Add a **playback speed** select (0.5x, 1x, 2x, 4x): the frame interval is 80 ms at 1x and scales with the choice, and the play button still stops on the last frame.
- Add an **RGB** accent toggle (also `C`): on by default, one hue custom property animates the top rule, the kicker, the section numbers and the button edge; switching it off returns the amber accent, and reduce-motion turns the hue animation off and keeps the colour still. No gradient and no shadow are added.
- Buttons lift 1 px on hover with 140-160 ms transform, opacity and colour transitions, and reduce-motion removes the movement.
- `src/replay_test.cpp` adds 21 checks for the new controls, the key handlers and the reduce-motion rule (portable suite: 206 checks). `tools/replay_browser_test.js` presses the buttons and keys, runs playback at 4x, reads the hue at two moments to prove it changes, toggles RGB off and checks reduce-motion holds the colour. Renders at 1920x1080 and 1366x768 regenerated.
- Add a **Share frame** button to the replay: it copies a link with the current second (`?t=`), the URL follows every frame change, the status line says `link copied` (or shows the link when the clipboard is blocked), and pressing `S` copies too. `tools/replay_browser_test.js` checks the URL, the status, the copied state and the frame change.

- Add `docs/BUILD.md` with the build, test and release steps, and `tools/render_pages.js`: full-page replay renders at 1920x1080 and 1366x768 in `docs/renders/`, with a sideways-scroll and overflow check.

- The update page now shows a short changelog under the status: the first two bullets of the release body, markdown stripped and cut to one line. A release without a body keeps the old note. `src/update_test.cpp` covers the bullets, the two-bullet cap and the cut.

- Open the replay at a second with `replay.html?t=12.5`: the page starts at the nearest recorded frame, so a link can point at one lead change or one fight. The replay buttons now fade on hover and stop moving under `prefers-reduced-motion`. `tools/replay_browser_test.js` loads the `?t=` link and reads the clock.

- The menu opens in the **dark** theme, as before, and the config page has one **dark theme** row that switches to a light palette and back. The choice is written to `settings.json` as soon as the row is pressed, so it survives a restart. The overlay's ImGui colours refresh on the next frame.
- Both palettes live in one place: `theme::usePalette` for the overlay and `applyPalette` for the menu's draw list. No widget reads a colour from a branch, so the light theme cannot leave a surface behind.
- Every row label stays lowercase, and the menu keeps its flat style: no gradient, no glow, no shadow.
- `tools/test_theme_default.py` fails when the default flips, when the loader or the saver loses the `dark` key, when a palette goes missing or when a row label stops being lowercase. It runs in the Windows job.

## 1.2.48 - 2026-12-14

- Add a **comebacks** card to the replay. It counts every time a side loses the damage lead and takes it back, names the second of each comeback and keeps one count per side. A level count says `tied 1 each`, a fight where one side led all along says `no lead change`, equal damage on both sides says `even`, and a trace without damage says `none`. The card reuses the flat lead surface and stays inside 360 px.
- Add a `comebacks` row to **Check my setup** with the same count, the tie and both empty states.
- Say when the health control strip shows a sample: a trace longer than 120 seconds adds `Showing 120 of N recorded seconds.` The head already counted the shown seconds; the note now says so.
- Keep the team spread and team pressure lines inside the chart box. A flat run at the maximum sat on the border and read as an empty chart.
- Add 23 native checks for the comeback count, the tie, the no-change, even and no-damage states, the doctor row and the sampled control strip. The portable suite has 171 checks.
- Extend the replay browser test. It reads the comeback card, its note and the doctor row at 1440 and 360 px, and it fails when the card leaves the screen.
- Regenerate the three replay captures from the comeback page at 1440x900, 390x844 and 360x800. The 360 capture is a real 360 px render, not a crop.
- A 20,000-frame replay builds in 1587 ms, under the 2000 ms limit.

## 1.2.47 - 2026-12-14

- Add a native **update** page to the menu. It shows the installed and latest release, the release date, the asset name, the release page link, a **Check now** button, a **Download** button and the download state with its error. The rail now has seven pages; `--shot --page 6` renders this one.
- Check the public release feed once at startup with a bounded WinHTTP timeout and reuse a six-hour cache in `%LOCALAPPDATA%\CombatWraith`. A malformed tag, a missing asset or a failed request reports `unknown`; it never invents a version.
- Add `--check-updates`: it prints the installed version, the latest release, the status, the release page and the asset, exits 0 when current, 1 when an update is available and 2 when the answer is unknown.
- **Download** saves the release zip to the local data folder and verifies its SHA-256 against the published `SHA256SUMS.txt` before naming the file. It does not replace the running exe; it prints the verified path and opens the folder.
- Add `src/update.cpp`, `src/update.hpp` and `src/update_test.cpp`: version compare, release JSON, cache round-trip, checksum-list parsing and every `unknown` path. The native suite now has 148 checks plus the update test.
- Add the winhttp and bcrypt link libraries to CMake and the checkout build helper.

## 1.2.46 - 2026-12-14

- Add a **longest lead** card to the replay. It names the side that held the damage lead for the longest continuous stretch, the seconds, the start and end time and the share of the trace. A trace without damage says `none`; it does not invent a run.
- Add a `longest lead` row to **Check my setup** with the same rule.
- Keep the flat card style and the 360 px fold: the new card stays inside the screen.
- Add five native checks and a 360 px browser check for the card. The native suite now has 148 checks.
- Add `docs/ROUND58.md` with three sourced ideas.

## 1.2.45 - 2026-12-14

- Add a **half health** card to the replay. It names the first recorded second a team fell to half of its opening health, with one large number and a quiet note. A trace where no team gets there says so. **Check my setup** reports the same side and time.
- Split `src/replay.cpp` into five files with one job each: text formatting (`replay_util.cpp`), stylesheet (`replay_css.cpp`), client script (`replay_script.cpp`), page assembly (`replay_page.cpp`) and map control plus file I/O (`replay.cpp`). The page bytes and every native check stay the same.
- Keep the flat palette: no gradient, no shadow, and the card stays inside 360 px.
- Add `docs/ROUND57.md` with three sourced ideas and the module map.
- Native checks now cover the half-health card, its empty state and its doctor row.
- Measure: a 20,000-frame replay builds in 1412 ms, under the 2000 ms test limit.

## 1.2.44 - 2026-12-14

- Add a **time in lead** card to the replay. It splits the recorded clock into blue, red and even time, shows the blue share as one large number and writes all three shares under a flat bar. The clock comes from the recorded samples, so a pause adds no time. A trace without damage says `no damage`.
- Add a `time in lead` row to **Check my setup** with the same three shares.
- Add five native checks, the browser checks for the three shares and their sum, and the 360 px rule that keeps the card inside the screen. The native suite now has 138 checks.
- Add `docs/ROUND56.md` with three sourced ideas.
- Measure: a 20,000-frame, 8-player replay builds in 1353 ms, under the 2000 ms test limit.

## 1.2.43 - 2026-12-14

- Add a **largest 5 s swing** card to the replay. It reads the cumulative damage lead in a rolling five-second window, names the side and the two times, and adds a **Jump to** button for the end frame. A trace without damage says `no damage`; a trace shorter than five seconds uses the whole trace and says so. The setup check reports the same swing.
- Give the replay a warmer flat palette, a 30 px title, 16 px body text, 18 px tabular summary numbers, amber section indices and 40 px controls. No gradient and no shadow. The health control, damage lead and every earlier chart stay.
- Add C++ and Chromium checks for the swing values, its jump button, its empty state, the doctor row and the 360 px card. The native suite now covers the new page.
- Add `docs/RESEARCH-55.md` with three sourced ideas.
- Measure: a 20,000-frame, 8-player replay builds in 1230 ms, under the 2000 ms test limit.

## 1.2.42 - 2026-12-14

- Add a **health control** strip to the replay. Each segment is one recorded second, colored by the team with the larger share of its opening health. The head counts the blue, red and even seconds; a trace without a shared frame gets an empty state. Check my setup reports the same count.
- Redesign the replay page: a kicker and a 28 px title, a flat four-cell summary, numbered section heads for fight flow, space and damage, a 15 px type scale, 8 px cards with 10/12 px padding, 38 px controls and a 360 px layout. No gradient and no shadow.
- Add a **Retry** button and `aria-busy` to Check my setup after a failed release check.
- Add C++ and Chromium tests for the control strip, the retry state and the 360 px viewport. The native suite now has 126 checks.
- Add `docs/RESEARCH-54.md` with three sourced ideas.
- Measure: a 20,000-frame, 8-player replay builds in 1030 ms, under the 2000 ms test limit.

## 1.2.41 - 2026-12-13

- Add an **alive players** step chart to the replay. It plots the living count per team, marks each down with a dashed line, and lists every change in a data table. A trace without both teams gets an empty state.
- Add an **alive chart** row to **Check my setup**. It says how many changes the trace holds, or what is missing.
- Read each frame once for team health, damage, events and the alive chart. A 20k-frame, 8-player trace builds in 1044 ms instead of 1290 ms on this machine.
- Keep every timeline mark inside the bar at 0 and 100 percent, and make the marks wider for touch.
- Add `docs/RESEARCH-R53.md` with three sourced ideas.

## 1.2.40 - 2026-12-13

- Move the map grid math into `mapControl()`, a pure function with direct tests: a midline split, one team only, a tied point, a zero-size map, points outside the bounds and a one-cell grid.
- Add a **Map cells** button and the M key to the replay stage. The page draws the current 16 by 16 grid, prints the blue and red cell counts, and says when both teams are needed. The canvas now has fallback text.
- Keep the map chart and its data table unchanged; both read the same function.
- Add `docs/RESEARCH-R52.md` with three short sourced ideas.

## 1.2.39 - 2026-12-13

- Add a map control chart from the recorded player positions. It is a position proxy, not an objective claim, and has a text summary plus a data table.
- Add keyboard playback: Left and Right step, Home and End jump, Space plays or pauses. The stage has a focus ring and the scrubber has a real label.
- Add a replay summary strip and a visible made by ezur credit.
- Give the setup check a four-second release timeout and keep the cause on the page.
- Extend the native and browser tests for map control, keyboard input and the empty state.
- Add `docs/RESEARCH-R51.md` with three sourced ideas.

## 1.2.38 - 2026-12-13

- Add a **damage lead** chart to the replay. It plots the running difference between blue and red damage, with a zero line, the final lead and the peak. A trace without damage gets an empty state. The C++ and browser tests check the values, the zero line and the 390 px layout.
- Add the round 50 research notes and three source-backed ideas to `docs/RESEARCH.md`.

## 1.2.37 - 2026-12-13

- Add a **team pressure** chart to the replay. It shows the average distance from each living player to the nearest enemy, one flat line per team. A lower line means the team is closing space. It works with one player on a side; a trace without both sides gets an empty state. The C++ and browser tests check the values, the chart and the 390 px layout.

## 1.2.36 - 2026-12-13

- `npm run test:replay` rebuilds a stale replay test with the real version and falls back to an installed Chrome or Edge when Playwright's browser is missing, so the browser check runs headless on a normal Windows machine.

- `--replay` refuses an output path that is the trace it reads, so the page cannot replace its own source and lose the only copy.
- `--settings-check --settings-file <path>` reads a backup or the `settings.json.invalid` copy without moving it over the live file first.
- `--replay-summary` names a recorded `error` field, so a trace cut short by a lost overlay does not look like a quiet match.
- `--replay-summary` measures the span the trace covers rather than printing its last timestamp as the length, and names how many frames have no players.

- `--settings-check` names a `settings` block that is not an object instead of calling the file clean, and names every key this build does not read (a typo such as `radar_sise`). It exits 7 for an unknown key.
- Read a whole number stored as a float (`"trigger_delay_ms": 120.0`) instead of ignoring it. JSON does not tell 120 from 120.0, and the loader used to keep the old value and call the file clean.
- `--replay` prints the frame summary after it writes the page, so a wrong or empty trace is visible before the browser opens.
- `--replay-summary` measures the largest gap between frames in time order and names the time where it ends, so an out-of-order trace reports the real stall.
- `--settings-check` names a value skipped for the wrong type (`radar_size: ignored (string)`) instead of calling the file clean, and prints the three bound keys in hex.
- The HUD names the real number of patches in `offsets.json` (`patches 2/3`), not a fixed `/4`.
- `--settings-check` names the preset the saved sliders match, or `custom`.
- Clamp every saved setting to the range the menu offers. A hand-edited `radar_size` of -100 used to draw the radar off screen, and a `menu_key` of 999 made the menu impossible to open.
- Add `--settings-check`: it prints the stored settings and names each value that was clamped, without opening the game. It also names two actions that share a key and exits 6.
- Skip a target with an infinite distance from a corrupt read, so the HUD cannot print `closest inf m`.

- Read the replay fields by type. A hand-edited trace with a string where a number belongs now loses that field, not the whole page.
- Show the lowest health each team reached, with the time. It reads the same health samples as the team chart.
- Add a **Check my setup** panel to the replay. It shows the installed version, the public latest release, the browser, the loaded trace, the missing data and the last error with its cause. It needs no account and writes nothing.
- Show team spread: the average distance between living teammates, one flat line per team. The C++ and browser tests check both numbers and the empty state.
- Add `docs/VERIFY.md`.

## 1.2.35 - 2026-12-12

- Show the time each team spent with a man advantage. It reads the alive count in each shared frame. A trace with no shared frames says so.
- A real browser test checks the seconds and both teams.

## 1.2.34 - 2026-12-12

- The replay shows the first hit time for each team. It reads the first health
  drop. A team without damage says `none`.
- A real browser test checks the value and the empty state.

## 1.2.33 - 2026-12-12

- The replay shows the first down time for each team. It reads the first
  recorded down or wipe event. A team without a down says `none`.
- A real browser test checks the value, the empty state and the 390 px layout.

## 1.2.32 - 2026-12-12

- The replay shows damage dealt against damage taken for both teams. Two flat
  bars per team share one scale, so the larger number is visible at a glance.
  A real browser test checks the values, the chart and the 390 px layout.

## 1.2.31 - 2026-12-12

- The replay shows team health over time as two flat lines. Each team is a
  share of its opening health, and the final percentages sit above the chart.
  A real browser test checks the line count, the final values and the 390 px
  layout. An empty trace gets a clear empty state instead of a crash.

## 1.2.30 - 2026-12-12

- The replay shows the damage each team dealt as two flat bars. Each bar has
  the exact hp and its share, and a trace without damage says so. A real
  browser test checks the numbers and the 390 px layout.

## 1.2.29 - 2026-12-12

- The replay shows damage per second as a flat histogram below the timeline.
  The peak is written in hp/s. A real browser test checks the strip and the 390
  px layout.
- The replay browser test now runs on Linux. With no binary argument it builds
  the same C++ replay test with g++ and drives it in Chromium, so the check no
  longer waits for a Windows .exe.

## 1.2.28 - 2026-12-12

- The replay timeline marks health drops and player downs. Each mark names the
  side and the time, and a click jumps to that frame. A test checks the hit and
  down cases and the empty trace.

## 1.2.27 - 2026-12-12

- The HUD shows the closest enemy, its distance and its health. It follows the
  team filter and the maximum distance of the ESP. A test covers the pick and
  the text for a known, unknown and empty target.

## 1.2.26 - 2026-12-11

- Add previous and next frame buttons and a visible frame counter to the
  replay page. A test checks both buttons and the counter.

## 1.2.24 - 2026-12-11

- The replay page escapes the captured text. A trace cannot close the
  paragraph or add a script. The test uses a real injection string.

## 1.2.23 - 2026-12-11

- `--replay <trace> --out <html>` writes a flat fight page from a real trace.
  It shows recorded positions, teams and health, with play, pause and scrub.

## 1.2.22 - 2026-12-11

- A malformed byte-pattern token now rejects the whole pattern. Before, the
  parser kept the valid prefix, so a patch with a typo could change the wrong
  bytes. The test `combat-wraith-pattern-test` covers a bad first token, a bad
  tail, an odd token and the existing `?` / `??` wildcards.

## 1.2.21 - 2026-12-11

- The real overlay uses the same fit as the preview. At 390 px the whole menu
  stays inside the frame; the old renderer still drew it at -91 px.
- `--width` and `--height` set the menu render size.
- The README shows the real desktop and narrow menu screenshots.

## 1.2.19 - 2026-12-11

- A 390 px window shows the whole menu. The 572 px menu is scaled down instead of cut at both sides.

## 1.2.17 - 2026-12-11

- Show the maker line in the panel and in `--help`.
- Publish the product executable only.

## 1.2.16 - 2026-12-11

- A click on the line between two menu rows changed only one row. The line was
  inside both rows, so one click could flip two settings or two patches.
- The Method row on the aim page is one click area. Only the 24 px combo used
  to answer, so a click on the label did nothing. Menu clicks now convert the
  window point back to list space, so a 150% window hits the row it shows.
- The menu cards are flatter, the selected rail row is quieter and a whole
  toggle row is clickable.
- The patch page shows a real applied/total bar, and the header names the game
  state with an ASCII separator.

## 1.2.15 - 2026-12-09

- `--page` accepts only a whole number from 0 to 5. `--page abc` used to be
  read as page 0 and wrote a valid-looking screenshot of the wrong page.
- A shot that cannot be written now says the folder is missing or the path is a
  directory, instead of only repeating the path.

## 1.2.14 - 2026-12-09

- The README truth check now runs the built exe with `--help` and `--version`,
  then compares every flag, command and release version. Linux runs the same
  parser through the help CLI, and the Windows smoke runs the released exe.
- The first run found 11 accepted flags missing from the README and two flags
  from `cmake` that are not part of the executable.

## 1.2.13 - 2026-12-09

- `SHA256SUMS.txt` covers every published asset, including the licence and the
  release notes. The Windows smoke verifies the downloaded exe and offsets file
  before it runs them.

## 1.2.12 - 2026-12-09

- The Info page shows the live aim target instead of a placeholder.
- The Windows smoke downloads the released exe and drives `--test-overlay`.

## 1.2.11 - 2026-12-09

- `--preview` opens the menu in a plain window with no game process. It is the
  same overlay window and menu, so users can inspect the UI and the Windows
  smoke job can capture it.

## 1.2.10 - 2026-12-09

- The PNG preview now rasterizes the plain draw list itself with the embedded
  Poppins bytes. It creates no ImGui context and links no ImGui code, so the
  list really has two independent backends.
- Smoothing and pixel radius show whole numbers.
- Linux CI builds and runs both the shot check and the click test.

## 1.2.9 - 2026-12-09

- The menu is a plain draw list of rectangles, lines, circles and text. The
  overlay replays it into ImGui and the PNG preview rasterizes it, so no menu
  code includes ImGui, Windows or D3D11.
- A click test drives the close button, the page rail and the quit button
  without a window.
- The limits note no longer runs under its slider.
