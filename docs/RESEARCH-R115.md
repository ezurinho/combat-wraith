# Research R115: feedback page, hit marker, damage numbers and session stats

Date: 2026-12-29

This round looks at what Combat Master cheats and other external overlays ship
for hit feedback, damage numbers, session stats and down alerts, and adds every
missing piece that fits the read-only overlay.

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
7. kawinkp080-ux combat-master-overlay: an open Combat Master overlay with ESP,
   aimbot, radar and a small on-screen status panel.
   https://github.com/kawinkp080-ux/combat-master-overlay
8. Project Cheats Combat Master VIP: hit feedback, damage numbers and a
   session stats panel.
   https://www.projectcheats.com/en/store/combatmastervip
9. zadeyo Combat Master guide: hit markers, damage numbers and a stats panel
   in the corner.
   https://zadeyo.com/blog/combat-master-cheats-esp-aimbot-guide
10. KyTech CM: hit markers, damage numbers and a session stats panel.
    https://kytech.cloud/product/cm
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

## What shipped in 1.67.0

- **Feedback page**: a new `feedback` page (advanced mode, page 29) sits
  between lock and search and holds three cards at 24 px rows: `hit marker`,
  `damage numbers` and `session`.
- **Hit marker**: the `hit marker` card holds `hit marker` (`hit_marker`,
  default off: a short mark at the crosshair when an enemy loses health),
  `hit style` (`x`, `cross`, `ring`, `hit_marker_style` 0..2, default 0),
  `hit size` (6..24 px, `hit_marker_size`, default 10) and `hit time`
  (100..1000 ms, `hit_marker_time`, default 220). The mark is solid for the
  first half of its life and then fades. Pure helpers `wraith::hitMarkerAlpha`,
  `wraith::clampHitMarkerStyle`, `wraith::hitMarkerStyleName`,
  `wraith::clampHitMarkerSize`, `wraith::clampHitMarkerTime` and
  `wraith::hitMarkerLines` in `src/feedback.hpp`.
- **Damage numbers**: the `damage numbers` card holds `damage numbers`
  (`damage_numbers`, default off: the health drop near the enemy), `damage
  size` (10..24 px, `damage_size`, default 14), `damage time` (200..2000 ms,
  `damage_time`, default 700) and `damage color` (`white`, `red`, `green`,
  `cyan`, `gold`, `damage_color` 0..4, default 0). The number rises fast at
  first and slow at the end. Pure helpers `wraith::damageNumberAlpha`,
  `wraith::damageNumberRise`, `wraith::damageNumberText`,
  `wraith::clampDamageSize`, `wraith::clampDamageTime`,
  `wraith::clampDamageColor`, `wraith::damageColor` and
  `wraith::damageColorName` in `src/feedback.hpp`.
- **Session stats**: the `session` card holds `session stats` (`session_stats`,
  default off: a small panel in a corner shows hits, damage, downs, locks,
  shots and the session clock), `session corner` (`top` / `bottom` and `left`
  / `right`, `session_corner` 0..3, default 0 top left), `down alert`
  (`down_alert`, default off: adds an `enemy down 12 m` line to the event log
  when an enemy goes down) and a `reset stats` button that clears the counters.
  The panel moves below the event log and the active list when they share a
  corner. Pure helpers `wraith::sessionOrigin`, `wraith::sessionDamageLine`,
  `wraith::sessionCountLine`, `wraith::sessionClockLine`,
  `wraith::clampSessionCorner` and `wraith::downAlertText` in
  `src/feedback.hpp`; the counters live in `src/config.cpp` and the drawing in
  `drawHitFeedback` in `src/render.cpp`.
- **Health map**: the renderer compares each snapshot with the last one, so a
  drop counts as a hit and a drop to zero counts as a down. The menu and panic
  clear the map and the short lived entries, so nothing stale shows when the
  overlay comes back. `wraith::healthDrop` in `src/feedback.hpp` turns two
  health reads into a drop and clamps it to 100.
- **Fixes**: `tests.bat` now compiles `src\modes.cpp` and `src\keys.cpp`, so
  the script links and runs the full native suite like CMake.
- **Layout**: the `feedback` page uses 24 px rows, so the three cards end at
  270, 426 and 582, all above the status toast. The rail fits thirty-one slots
  at 14 px steps and `--page` accepts 0..30; search is page 30.
- **Search**: the index adds the twelve feedback rows and the aliases
  `hit_marker`, `hit_marker_style`, `hit_marker_size`, `hit_marker_time`,
  `damage_numbers`, `damage_size`, `damage_time`, `damage_color`,
  `session_stats`, `session_corner` and `down_alert`.

## Skipped this round

- Sound hit markers and sound pings: the overlay reads no sound events.
- Headshot and kill feed: the overlay reads no hit bone or kill event, so the
  hit marker uses the health drop and the down alert uses a drop to zero.
- Per-weapon damage stats: the overlay reads no weapon data.
- Accuracy percent: the overlay does not know when a shot lands, only when the
  trigger fires, so the session panel shows shots and hits apart.
- Damage numbers on the world model: the overlay draws in screen space, so the
  number sits above the enemy head on screen and not on the body.
- A separate hit marker colour: the damage colour already covers the number,
  and the hit marker stays white so it reads over every background.
