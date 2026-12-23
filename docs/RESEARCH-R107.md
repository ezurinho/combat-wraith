# Research R107: fov page, aim line look and target marks

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for FOV circle shape and offset, aim edge fade, aim line colour and opacity,
target marker size, offscreen arrow size and fill, radar self mark and menu
opacity, and adds every missing piece that fits the read-only overlay.

## Sources

1. iOSGods Combat Master mod menu (+20 features): FOV circle with size and
   position, aim line colour and opacity, target marker size, offscreen arrow
   scale and menu opacity.
   https://iosgods.com/
2. Whiteout feature list (92 features): FOV circle offset and height, aim
   edge fade, aim line dot, marker thickness and radar self mark.
   https://whiteout.gg/features
3. RECALL External features: FOV circle shape, aim line colour, arrow size
   and menu opacity.
   https://projectrecall.lol/features
4. Elysium CM (Veterancheats): FOV circle offset, aim edge and marker look
   for Combat Master.
   https://veterancheats.com/
5. kawinkp080-ux/combat-master-overlay: radar self mark, arrow fill and menu
   opacity options.
   https://github.com/kawinkp080-ux/combat-master-overlay
6. Combat Master Cheats: FOV circle height, aim line dot and target marker
   thickness.
   https://combatmastercheats.com/cheats/
7. Combat Master ESP VisionX: FOV ring, aim line and marker colours.
   https://github.com/EduardoAbaD/CombatMaster-ESP-VisionX
8. Project Cheats Combat Master VIP: FOV circle offset, aim edge and arrow
   look.
   https://www.projectcheats.com/en/store/combatmastervip
9. ESHUB Cheat Feature Wiki: FOV circle shape, aim line opacity and radar
   self mark.
   https://eshubcheats.com/wiki/
10. CHEATERMAD Combat Master free hack: menu opacity, FOV circle height and
    arrow scale.
    https://cheatermad.com/combat-master-free-hack/
11. Eternal 2 Combat Master cheats: FOV circle, aim line and marker options.
    https://eternal-cheats.com/
12. Lynx docs: external overlay FOV circle and menu options.
    https://getlynx.cc/docs/
13. Vesta Combat Master cheats: FOV circle offset, aim edge and marker size.
    https://vestacheats.com/
14. KyTech Combat Master: FOV circle, aim line and radar self options.
    https://kytech.gg/
15. UnknownCheats Combat Master forum: external overlay FOV circle and aim
    line threads.
    https://www.unknowncheats.me/forum/combat-master/

## What shipped in 1.59.0

- **Fov page**: a new `fov` page (advanced mode, page 22) sits between view
  and search and holds three cards at 24 px rows.
- **Fov circle**: the `fov circle` card holds `fov offset x` (-400..400 px,
  `fov_offset_x`, default 0) and `fov offset y` (-300..300 px, `fov_offset_y`,
  default 0): the ring centre moves from the screen centre and the aim pick
  uses the same centre; `fov height` (50..150 %, `fov_height`, default 100):
  the ring becomes an ellipse and the aim pick uses the same shape; `aim edge`
  (0..100 %, `aim_edge`, default 100): the aim step fades near the ring, 100
  keeps full strength everywhere. Pure helpers `wraith::clampFovHeight`,
  `wraith::fovRadiusY`, `wraith::fovNormDistance` and `wraith::aimEdgeFactor`
  in `src/aim_curve.hpp`; the pick in `src/targetinfo.hpp` and the step in
  `src/gameplay.cpp`; the drawing in `drawFov` in `src/render.cpp`.
- **Aim line**: the `aim line` card holds `line color` (`target`, `enemy`,
  `white`, `cyan`, `aim_line_color` 0..3, default 0), `line opacity`
  (20..100 %, `aim_line_opacity`, default 100) and `line dot` (`aim_line_dot`,
  default off: a dot sits on the target point). Pure helpers
  `esp::aimLineColor` and `esp::aimLineColorName` in `src/esp_color.hpp`.
- **Markers**: the `markers` card holds `marker size` (6..20 px,
  `marker_size`, default 12), `marker thickness` (1..4 px, `marker_thickness`,
  default 2), `arrow scale` (50..150 %, `arrow_scale`, default 100),
  `arrow filled` (`arrow_filled`, default on: off draws an outline only) and
  `radar self` (`radar_self`, default on: off hides the own facing mark on the
  radar). Pure helpers `esp::markerRadius`, `esp::markerLineWidth` in
  `src/esp_shape.hpp` and `wraith::arrowScaleFactor` in `src/offscreen.hpp`.
- **Look extras**: the view page `look extras` card gains `menu opacity`
  (60..100 %, `menu_opacity`, default 100): the menu surfaces fade as one
  piece. The card now holds five rows and ends at 582.
- **Fixes**: the radar auto range, the radar dot loop, the radar origin, the
  death mark, the target speed, the HUD speed and the watermark origin now
  use the body point, which always holds a value (it falls back to the head),
  instead of skipping players with no body; the radar auto range and the
  radar dot loop skip dead players when `hide dead` is on; the track map,
  the prediction samples and the speed samples drop old entries, so they
  never grow across matches.
- **Layout**: the `fov` page uses 24 px rows, so the three cards end at 270,
  402 and 582, all above the status toast. The rail fits twenty-four slots
  at 19 px steps and `--page` accepts 0..23; search is page 23.
- **Search**: the index adds the twelve fov rows and `menu opacity`, and the
  aliases `fov_offset_x`, `fov_offset_y`, `fov_height`, `aim_edge`,
  `aim_line_color`, `aim_line_opacity`, `aim_line_dot`, `marker_size`,
  `marker_thickness`, `arrow_scale`, `arrow_filled`, `radar_self` and
  `menu_opacity`.

## Skipped this round

- Skeleton ESP, names, weapon tags, armor bars and visibility checks: the
  offsets file has no read fields for them.
- Silent aim, magic bullet, no recoil and no spread: they write game memory
  or need data the overlay does not read.
- Custom RGB colour pickers: the menu has no colour wheel input.
- 3D boxes and facing alerts: the overlay has only head and body points and
  no enemy view angles.
- Spawn protection and bot checks: the overlay reads no spawn or bot data.
