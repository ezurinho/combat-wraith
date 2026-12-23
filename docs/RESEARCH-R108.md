# Research R108: esp trail, move arrow and radar colour

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for player trails, movement arrows and radar colour, and adds every missing
piece that fits the read-only overlay.

## Sources

1. iOSGods Combat Master mod menu (+20 features): radar colour, radar frame,
   arrow scale and fill, ESP awareness arrows and menu options.
   https://iosgods.com/topic/218485-combat-master-mobile-20-jailed-cheats-aimbot-esp-boxes-lines-radar-120-fps-unlock-multihack/
2. Elysium CM (Veterancheats): aim path, player marker, radar look and menu
   colour options for Combat Master.
   https://veterancheats.com/store/product/786-elysium-cm-lifetime/
3. kawinkp080-ux/combat-master-overlay: radar overlay with enemy heading,
   last-known position and config loader.
   https://github.com/kawinkp080-ux/combat-master-overlay
4. Baam External features: ghost trail showing where a player came from,
   death ESP, live preview and radar look.
   https://baam.solutions/features
5. RECALL External features: track velocity, tracking lag, facing alert and
   radar options.
   https://projectrecall.lol/features
6. Project Cheats Combat Master changelog: ESP elements, individual colours
   and interactive preview.
   https://www.projectcheats.com/en/changelogs/combatmastervip
7. Whiteout feature list: circular or elliptical FOV, sticky aim, arrow
   markers and radar mini-map.
   https://www.whiteoutexternal.com/features
8. Zadeyo Combat Master cheats guide: ESP, aimbot, triggerbot and radar
   minimap.
   https://zadeyo.com/blog/combat-master-cheats-esp-aimbot-guide
9. Levo Cheats Combat Master: player ESP, aimbot with FOV cap, radar minimap
   and stream-proof overlay.
   https://levocheats.com/combat-master-cheats
10. Combat Master Cheats: ESP, wallhack, aimbot and radar minimap.
    https://combatmastercheats.com/cheats/
11. CHEATERMAD Combat Master free hack: ESP colours, FOV circle and radar
    range.
    https://cheatermad.com/combat-master-free-hack/
12. CM-Ultimate (ZoDDeL): Combat Master table features and extras.
    https://github.com/ZoDDeL/CM-Ultimate
13. Combat Master ESP VisionX: player ESP, health bar, distance and colours.
    https://github.com/EduardoAbaD/CombatMaster-ESP-VisionX
14. UnknownCheats Combat Master forum: internal ESP and aimbot releases and
    radar threads.
    https://www.unknowncheats.me/forum/combat-master/
15. cheatdeveloper73/cm-internal: native Combat Master cheat features.
    https://github.com/cheatdeveloper73/cm-internal

## What shipped in 1.60.0

- **Trail page**: a new `trail` page (advanced mode, page 23) sits between
  fov and search and holds three cards at 24 px rows.
- **Esp trail**: the `esp trail` card holds `esp trail` (`esp_trail`, default
  off: a fading trail of the last body points of each enemy on the ESP),
  `trail dots` (3..12, `trail_dots`, default 6), `trail time` (0.5..4.0 s,
  `trail_time`, default 1.5) and `trail width` (1..4 px, `trail_width`,
  default 2). Pure helpers `wraith::clampTrailDots`, `wraith::clampTrailTime`,
  `wraith::trailLifeMs`, `wraith::clampTrailWidth`, `wraith::trailAlpha` and
  `wraith::trailSampleDue` in `src/trail.hpp`; the drawing in
  `drawTrailAndArrows` in `src/render.cpp`.
- **Move arrow**: the `move arrow` card holds `move arrow` (`move_arrow`,
  default off: a small arrow at the feet that points where the enemy walks),
  `arrow length` (6..20 px, `move_arrow_len`, default 10), `arrow color`
  (`enemy`, `white`, `cyan`, `gold`, `move_arrow_color` 0..3, default 0) and
  `arrow only moving` (`move_arrow_move`, default on: off shows the arrow
  even when the enemy stands still). Pure helpers `wraith::clampMoveArrowLen`,
  `wraith::moveArrowDir`, `wraith::moveArrowColor` and
  `wraith::moveArrowColorName` in `src/trail.hpp`.
- **Radar colour**: the `radar color` card holds `radar color` (`slate`,
  `teal`, `gold`, `white`, `red`, `green`, `radar_color` 0..5, default 0) and
  `radar frame` (`radar_frame`, default on: off hides the frame, the ticks
  and the grid lines). The frame, grid, ticks, rings, labels, north mark,
  crosshair and sweep follow the radar colour. Pure helpers
  `esp::radarColor` and `esp::radarColorName` in `src/esp_color.hpp`.
- **Fixes**: turning the death mark, the prediction dot or the target speed
  line off drops its stored samples at once, so nothing stays in memory.
- **Layout**: the `trail` page uses 24 px rows, so the three cards end at
  270, 426 and 534, all above the status toast. The rail fits twenty-five
  slots at 18 px steps and `--page` accepts 0..24; search is page 24.
- **Search**: the index adds the ten trail rows and the aliases `esp_trail`,
  `trail_dots`, `trail_time`, `trail_width`, `move_arrow`, `move_arrow_len`,
  `move_arrow_color`, `move_arrow_move`, `radar_color` and `radar_frame`.

## Skipped this round

- Skeleton ESP, names, weapon tags, armor bars and visibility checks: the
  offsets file has no read fields for them.
- Facing cone and facing alert: the overlay reads no enemy view angles.
- Silent aim, magic bullet, no recoil and no spread: they write game memory
  or need data the overlay does not read.
- Sound pings and hit markers: the overlay reads no sound or hit events.
- Per-weapon profiles: the overlay reads no weapon data.
