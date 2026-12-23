# Research R106: tracking marks, readouts and look extras

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for last seen marks, death marks, target speed readouts, HUD field of view,
HUD offset, watermark scale, menu dim, aim FOV scaling and trigger distance,
and adds every missing piece that fits the read-only overlay.

## Sources

1. RECALL External features: trigger distance (0..300 m, 0 turns the check
   off), auto FOV and game FOV (60..130 deg) for aim scale, show event log,
   visibility colours for last-known radar contacts and watermark options.
   https://projectrecall.lol/features
2. Baam External features: death ESP that keeps a body marked after the kill,
   last seen, watermark scale and rounding, FOV circle and speed readouts.
   https://baam.solutions/features
3. Elysium CM (Veterancheats): target info panel, proximity alert, aim path
   and config profiles for Combat Master.
   https://veterancheats.com/store/product/786-elysium-cm-lifetime/
4. kawinkp080-ux/combat-master-overlay: radar overlay with enemy heading,
   last-known position, config loader and stream-proof mode.
   https://github.com/kawinkp080-ux/combat-master-overlay
5. Combat Master ESP VisionX: player ESP, health bar, distance, box and
   customizable colours.
   https://github.com/EduardoAbaD/CombatMaster-ESP-VisionX
6. Project Cheats Combat Master VIP: ESP elements, interactive preview and
   individual colours.
   https://www.projectcheats.com/en/store/combatmastervip
7. ESHUB Cheat Feature Wiki: adaptive aim FOV, radar display scale and
   last-seen radar blips.
   https://eshubcheats.com/wiki/
8. CHEATERMAD Combat Master free hack: menu background dim, accent colour,
   config reset and radar range slider.
   https://cheatermad.com/combat-master-free-hack/
9. Eternal 2 Combat Master cheats: ESP, aimbot, radar and stream-proof.
   https://eternal-cheats.com/
10. Lynx docs: external overlay feature list and menu options.
    https://getlynx.cc/docs/
11. Vesta Combat Master cheats: ESP, aimbot, radar and trigger options.
    https://vestacheats.com/
12. UnknownCheats Combat Master forum: internal ESP and aimbot releases and
    radar threads.
    https://www.unknowncheats.me/forum/combat-master/

## What shipped in 1.58.0

- **View page**: a new `view` page (advanced mode, page 21) sits between look
  and search and holds three cards at 24 px rows.
- **Tracking**: the `tracking` card holds `radar last seen` (`radar_last_seen`,
  default off: a fading ring stays on the radar at the last spot of an enemy
  that left the shown list), `death mark` (`death_mark`, default off: a fading
  cross stays on the ESP at the last spot of an enemy that died or left) and
  `mark time` (`mark_seconds` 1..10, default 4: how long both marks live).
  Pure helpers `wraith::clampMarkSeconds`, `wraith::markLifeMs`,
  `wraith::markFadeAlpha`, `wraith::radarLastSeenAlpha` and
  `wraith::deathMarkAlpha` in `src/marks.hpp`; the drawing in `drawRadar` and
  `drawEsp` in `src/render.cpp`.
- **Readouts**: the `readouts` card holds `target speed` (`target_hud_speed`,
  default off: the target pill adds the target speed like `spd 4.2`),
  `hud fov` (`hud_fov`, default off: the HUD pill adds a `fov 60` line from the
  camera field of view), `hud offset x` (-400..400 px, `hud_offset_x`,
  default 0) and `hud offset y` (-300..300 px, `hud_offset_y`, default 0):
  the HUD pill moves from its corner and stops at the screen edge. Pure
  helpers `wraith::targetHudSpeedText` in `src/targetinfo.hpp`,
  `wraith::hudFovText` and `wraith::hudOrigin` in `src/hud.hpp`.
- **Look extras**: the `look extras` card holds `watermark scale` (80..140 %,
  `watermark_scale`, default 100: the watermark pill grows or shrinks),
  `menu dim` (`menu_dim`, default off: a dark scrim behind the menu),
  `aim fov scale` (`aim_fov_scale`, default off: the aim FOV in pixels follows
  the camera field of view so the angle stays the same) and `trigger distance`
  (0..200 m, `trigger_distance`, default 0: 0 keeps the aim range, a value
  caps the trigger range). Pure helpers `wraith::watermarkScaleFactor` in
  `src/hud.hpp`, `wraith::scaledAimFov` and `wraith::triggerRange` in
  `src/aim_curve.hpp`.
- **Fixes**: the compass enemy marks now use the `team_color` setting for
  mates; the radar auto range and the radar dot loop skip players with no
  body and non-finite values; `--shot --page` accepts 0..22 (the old limit
  was 19); the rail draws icons for the screen, look, view and search slots.
- **Layout**: the `view` page uses 24 px rows, so the three cards end at 246,
  402 and 558, all above the status toast. The rail fits twenty-three slots
  at 20 px steps and `--page` accepts 0..22; search is page 22.
- **Search**: the index adds the eleven view rows and the aliases
  `radar_last_seen`, `death_mark`, `mark_seconds`, `target_hud_speed`,
  `hud_fov`, `hud_offset_x`, `hud_offset_y`, `watermark_scale`, `menu_dim`,
  `aim_fov_scale` and `trigger_distance`.

## Skipped this round

- Skeleton ESP, names, weapon tags, armor bars and visibility checks: the
  offsets file has no read fields for them.
- Hit markers, damage numbers, killstreak info and sound pings: the overlay
  reads no hit or sound events.
- Cloud configs and share codes: the app has no server.
- Per-weapon profiles: the overlay reads no weapon data.
- Radar drag and scroll: the menu has no drag or wheel input.
- 3D boxes and facing alerts: the overlay has only head and body points and
  no enemy view angles.
