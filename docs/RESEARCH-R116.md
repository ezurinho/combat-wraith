# Research R116: alerts page, hit look and session look

Date: 2026-12-29

This round looks at what Combat Master cheats and other external overlays ship
for low health alerts, hit marker and damage number colours, fade timing and
session panel look. The sources are the feedback research from R115, and this
round adds the next layer on top; every missing piece that fits the read-only
overlay ships in 1.68.0.

## Sources

1. Scooby CS2 features: hit markers, damage numbers and a session stats panel
   with kills, deaths, accuracy and damage.
   https://scoobymenu.cc/features-list/cs2-features/
2. F5 Combat HUD demo: a combat HUD with hit markers, damage numbers that rise
   and fade, and a small stats panel.
   https://f5stud.io/demo/f5-combathud/nui/index.html
3. FiveM Hitmarker and Damage Indicator: a hit marker at the crosshair and a
   damage number near the target, with size, time and colour options.
   https://forum.cfx.re/t/hitmarker-damage-indicator/5416117
4. xAim HUD guide: hit marker styles, damage number colours and a session
   counter.
   https://xaim.pro/guide
5. Voxel Wars script: session stats with hits, damage, downs and a reset
   button.
   https://rscripts.net/script/voxel-wars-or-aimbot-moreor-premium-Sz8C
6. Elysium CM: Combat Master cheat with hit markers, damage numbers and a
   stats overlay.
   https://veterancheats.com/store/product/786-elysium-cm-lifetime/
7. kawinkp080-ux combat-master-overlay: an open Combat Master overlay with
   ESP, aimbot, radar and a small on-screen status panel.
   https://github.com/kawinkp080-ux/combat-master-overlay
8. Project Cheats Combat Master VIP: hit feedback, damage numbers and a
   session stats panel.
   https://www.projectcheats.com/en/store/combatmastervip
9. KyTech CM: hit markers, damage numbers and a session stats panel.
   https://kytech.cloud/product/cm
10. Lethality CS2 features: hit markers, damage numbers and a session stats
    panel with hits, damage and accuracy.
    https://lethality.io/cs2-cheats-features/
11. Lethality CS2 features: hit markers, damage numbers and a session stats
    panel with hits, damage and accuracy.
    https://lethality.io/cs2-cheats-features/
12. GriefBot CS2 aimbot: hit feedback and a small stats overlay.
    https://griefbot.net/cs2-aimbot
13. LinusWare features: hit markers, damage numbers and a session stats panel.
    https://www.linusware.org/features
14. UnknownCheats Combat Master Internal: a Combat Master internal cheat with
    hit markers, damage numbers and a stats panel.
    https://www.unknowncheats.me/forum/combat-master/741894-cm-internal.html

## What shipped in 1.68.0

- **Alerts page**: a new `alerts` page (advanced mode, page 30) sits between
  feedback and search and holds three cards at 24 px rows: `low hp`,
  `hit look` and `session`.
- **Low hp alert**: the `low hp` card holds `self hp alert` (0..100 %,
  `self_hp_alert`, default 0 = off: four thin bars sit on the screen edges
  when your health is at or below the mark), `alert frame` (`alert_frame`,
  default on: the four edge bars), `alert pill` (`alert_pill`, default on: a
  small pill near the top centre that reads `low hp 23%`) and `alert color`
  (`red`, `amber`, `white`, `cyan`, `alert_color` 0..3, default 0). The pill
  sits below the watermark and the compass when they are at the top. The
  event log gets one `low hp 23%` line per low health episode. Pure helpers
  `wraith::clampSelfHpAlert`, `wraith::selfHpAlertActive`,
  `wraith::lowHpAlertText`, `wraith::clampAlertColor`, `wraith::alertColor`
  and `wraith::alertColorName` in `src/feedback.hpp`; the drawing lives in
  `drawAlerts` in `src/render.cpp`.
- **Hit look**: the `hit look` card holds `hit color` (`white`, `red`,
  `green`, `cyan`, `gold`, `hit_color` 0..4, default 0: the hit marker
  colour), `fade start` (0..100 %, `feedback_fade`, default 50: the solid
  share of the hit marker and damage number life before the fade starts),
  `damage rise` (0..40 px, `damage_rise`, default 18: how far the damage
  number rises) and `feedback outline` (`feedback_outline`, default on: off
  hides the dark edge behind the hit marker and the damage number). Pure
  helpers `wraith::feedbackAlpha`, `wraith::clampFeedbackFade`,
  `wraith::clampDamageRise`, `wraith::clampHitColor`, `wraith::hitColor` and
  `wraith::hitColorName` in `src/feedback.hpp`; `wraith::hitMarkerAlpha` and
  `wraith::damageNumberAlpha` keep the old half solid rule through
  `feedbackAlpha`.
- **Session look**: the `session` card holds `reset key` (key chip,
  `reset_key` 0..255, default 0 = none: one press clears the session stats
  and names it in the toast and the event log), `session clock`
  (`session_clock`, default on: off hides the clock line and the panel
  shrinks to two lines), `session opacity` (20..100 %, `session_opacity`,
  default 100) and `session scale` (80..140 %, `session_scale`, default 100:
  scales the panel text and padding). Pure helpers
  `wraith::resetKeyPressed`, `wraith::clampSessionOpacity`,
  `wraith::clampSessionScale`, `wraith::sessionScaleFactor`,
  `wraith::sessionLineCount` and `wraith::sessionPanelHeight` in
  `src/feedback.hpp`; the reset key runs in `src/main.cpp` and the panel look
  in `drawHitFeedback` in `src/render.cpp`.
- **Fixes**: hiding the overlay now clears the health map, the hit markers,
  the damage numbers and the low hp latch through `app::clearHitFeedback`, so
  a health change that happened while the overlay was hidden never counts as
  a fresh hit when it comes back. The reset key joins the key check,
  `--settings-check`, the key list and the key report. The active list names
  `self hp alert`.
- **Layout**: the `alerts` page uses 24 px rows, so the three cards end at
  270, 426 and 582, all above the status toast. The rail fits thirty-two slots
  at 14 px steps and `--page` accepts 0..31; search is page 31.
- **Search**: the index adds the twelve alerts rows and the aliases
  `self_hp_alert`, `alert_frame`, `alert_pill`, `alert_color`, `hit_color`,
  `feedback_fade`, `damage_rise`, `feedback_outline`, `reset_key`,
  `session_clock`, `session_opacity` and `session_scale`.

## Skipped this round

- Sound alerts for low health or hits: the overlay reads no sound events.
- Low health prediction: the overlay reads health only, not incoming damage,
  so the alert fires at the current health and not before it drops.
- A free pill position: the pill stays at the top centre and moves below the
  watermark and the compass, so it never covers them.
- Separate outline switches for the hit marker and the damage number: one
  shared switch keeps the page to three cards and twelve rows.
- Per-widget opacity for the hit marker and the damage number: fade start
  covers their timing, and opacity stays on the session panel.
- Key repeat for the reset key: the reset fires on the press edge only, so
  holding the key does not clear the counters again and again.
- Low health alerts for other players: the alert reads the local player only,
  because the snapshot does not mark one enemy as the danger source.
