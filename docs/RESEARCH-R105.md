# Research R105: radar look, target look and event log

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for radar scaling and range readouts, locked target colours, target pills and
an on-screen event feed, and adds every missing piece that fits the read-only
overlay.

## Sources

1. ESHUB Cheat Feature Wiki: Radar Display Scale covers zoom, scaling by
   distance and blip radius; also radar distance rings, aim path and adaptive
   aim FOV.
   https://eshubcheats.com/wiki/
2. RECALL External features: radar mode, zoom, direction arrows, background
   opacity, a show event log with log corner, log lifetime and log opacity,
   and highlight target with target colour and target RGB.
   https://projectrecall.lol/features
3. AwareCheats ROB RUN radar guide: view cone, range rings and a range label,
   blips coloured by health, a velocity line and north-up mode.
   https://awarecheats.com/guides/rob-run-radar-and-loot-esp-explained
4. Fortnite cheats radar guide: distance visualizer rings or labels,
   automatic distance scaling, orientation lock, alpha and player size.
   https://cheatsfortnite.org/blog/fortnite-radar/
5. Phoenix Internal ROB RUN: radar hack with automatic scaling,
   camera-direction rotation, distance rings and HUD warnings.
   https://wh-satano.ru/en/cheats/rob-run/phoenix-internal
6. Raven ROB RUN External: player radar with range, size, opacity,
   background, north-up mode, rings and nearby player warnings.
   https://nfaccount.com/product/raven-rob-run-external-cheat-hacks-esp-aimbot-wallhack
7. CHEATERMAD Combat Master free hack: menu background dim, accent colour,
   config reset and radar range slider.
   https://cheatermad.com/combat-master-free-hack/
8. Veterancheats Elysium CM: aim path (human), target info panel, proximity
   threat alert, crosshair options and config profiles.
   https://veterancheats.com/store/product/786-elysium-cm-lifetime/
9. Project Cheats Combat Master VIP changelog: ESP elements, interactive
   preview and individual colours.
   https://www.projectcheats.com/en/changelogs/combatmastervip
10. KyTech Combat Master cheats: target bone, FOV, independent X and Y
    smoothing, boxes, health and distance.
    https://kytech.cloud/product/cm
11. kawinkp080-ux/combat-master-overlay: radar overlay with enemy heading,
    last-known position, config loader and stream-proof mode.
    https://github.com/kawinkp080-ux/combat-master-overlay
12. Combat Master ESP VisionX: player ESP, health bar, distance, box and
    customizable colours.
    https://github.com/EduardoAbaD/CombatMaster-ESP-VisionX
13. Combat Master Cheats features: ESP, aimbot, radar minimap and adjustable
    range.
    https://combatmastercheats.com/features/
14. Zadeyo Combat Master guide: external overlay, ESP, aimbot, radar and
    stream-proof.
    https://zadeyo.com/blog/combat-master-cheats-esp-aimbot-guide
15. Levo Cheats Combat Master: player ESP, aimbot FOV cap, radar minimap and
    stream-proof overlay.
    https://levocheats.com/combat-master-cheats
16. GoS Free Combat Master Internal 1.3: aimbot, triggerbot, ESP, radar/UAV,
    crosshair, configs and themes.
    https://gamingonsteroids.com/topic/1222-gos-free-combat-master-internal-13/
17. Rob Run Cheats external: radar and map markers, HUD warnings and settings
    such as scaling, themes and overlay FPS.
    https://robruncheatexternal.com/
18. UnknownCheats Combat Master forum: internal ESP and aimbot releases and
    radar threads.
    https://www.unknowncheats.me/forum/combat-master/

## What shipped in 1.57.0

- **Radar look**: a new `look` page (advanced mode, page 20) holds a
  `radar look` card with four rows. `radar auto` (`radar_auto`, default off)
  makes the radar range follow the farthest shown dot with a 10% margin,
  rounded up to the next 10 m and clamped to 20..400 m. `radar range label`
  (`radar_range_label`, default off) shows the current range (`120 m`) at the
  bottom centre inside the radar. `radar north mark` (`radar_north_mark`,
  default off) draws a small `N` on the rim at north; in rotate mode it turns
  with the yaw. `radar dot scale` (`radar_dot_scale`, default off) shrinks a
  dot with distance: full size near the centre and 55% at the radar edge.
  Pure helpers `wraith::radarAutoRange`, `wraith::radarRangeLabel`,
  `wraith::radarNorthDir` and `wraith::radarDotScale` in `src/radar.hpp`; the
  drawing in `drawRadar` in `src/render.cpp`.
- **Target look**: the same page holds a `target look` card with three rows.
  `target color` (`target_color` 0..3: `gold`, `white`, `red`, `cyan`) picks
  the locked target highlight colour used by the ESP box, the radar dot, the
  aim line, the target marker, the compass mark, the offscreen arrow and the
  target pill. `target hud bar` (`target_hud_bar`, default off) adds a small
  health bar under the target pill line. `target hud locked`
  (`target_hud_locked`, default off) shows the pill only when the aim has a
  locked target. Pure helpers `esp::targetColor`, `esp::targetColorName` in
  `src/esp_color.hpp` and `wraith::targetHudHealthFrac` in
  `src/targetinfo.hpp`.
- **Event log**: the same page holds an `event log` card with five rows.
  `event log` (`event_log`, default off) draws a short feed of recent events
  in a screen corner: feature key flips (`esp on`, `radar off`), profile
  changes (`profile main`), panic and overlay toggles, and a new aim lock
  (`aim lock 12 m`). `log corner` (`top` / `bottom`) and `log side` (`left` /
  `right`) pick the corner (`event_log_corner` 0..3, default 0 top left),
  `log time` (`event_log_seconds` 2..30, default 6) sets how long a line
  stays, and `log opacity` (`event_log_opacity` 10..100, default 100) fades
  the whole feed. A line stays solid until its last second and then fades.
  Pure helpers `wraith::eventLogAlpha`, `wraith::eventLogOrigin`,
  `wraith::eventLogToggle` and `wraith::eventLogAimLock` in
  `src/eventlog.hpp`; the feed and the drawing in `src/render.cpp`, called
  from the main loop.
- **Layout**: the `look` page uses 24 px rows, so the three cards end at 270,
  402 and 582, all above the status toast. The rail fits twenty-two slots at
  21 px steps and `--page` accepts 0..21; search is page 21.
- **Search**: the index adds the twelve look rows and the aliases
  `radar_auto`, `radar_range_label`, `radar_north_mark`, `radar_dot_scale`,
  `target_color`, `target_hud_bar`, `target_hud_locked`, `event_log`,
  `event_log_corner`, `event_log_seconds` and `event_log_opacity`.

## Skipped this round

- Skeleton ESP, names, weapon tags, armor bars and visibility checks: the
  offsets file has no read fields for them.
- Hit markers, damage numbers, killstreak info and sound pings: the overlay
  reads no hit or sound events.
- Cloud configs and share codes: the app has no server.
- Per-weapon profiles: the overlay reads no weapon data.
- Radar drag and scroll resize: the overlay has no mouse cursor over the
  radar.
- Menu background dim: the config page appearance card is full; the event
  log opacity covers the on-screen feed fade instead.
