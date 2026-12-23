# Research R83: tuning page and trigger delay fix

Date: 2026-12-22

This round looks at what other external ESP and aim overlays ship for Combat
Master and other shooters, and adds the missing fine tuning to combat-wraith.
It also fixes the trigger delay slider at 150% window scale.

## Sources

1. UnknownCheats - GFusion Closet Cheat feature list: target switch delay,
   aim start delay, target bone, snapline position, health text and FOV
   overlay.
   https://www.unknowncheats.me/forum/counter-strike-2-releases/711867-gfusion-closet-cheat-due-rules.html
2. Kismit CS2 features: aimbot target selection (head / shoulder / body),
   FOV ring, stream-proof overlay and named configs.
   https://www.kismit.lol/features
3. ExeEdge CS2 external: box styles, health bars, snaplines (top / crosshair
   / bottom), off-screen arrows and stream-proof capture exclusion.
   https://exeedge.cx/cheats/cs2/external
4. Sensory aimbot docs: aim delay, target switch delay and stickiness.
   https://sensory.ac/docs/valorant/features/aimbot
5. aimbuddy: sticky target presets that keep the current target for a short
   hold before switching.
   https://github.com/1337Xcode/aimbuddy
6. UnknownCheats - Combat Master internal cheat: aim bone dropdown, FOV
   circle, snaplines and health bar.
   https://www.unknowncheats.me/forum/combat-master/586792-combat-master-internal-cheat.html
7. UnknownCheats - Combat Master fully featured internal: dynamic box,
   rotatable preview and aim settings.
   https://www.unknowncheats.me/forum/combat-master/677171-combat-master-featured-internal.html
8. Project Cheats Combat Master: head, neck, chest and waist targeting,
   snaplines and box options.
   https://www.projectcheats.com/en/changelogs/combatmastervip
9. UnknownCheats - screen capture protection with SetWindowDisplayAffinity:
   WDA_EXCLUDEFROMCAPTURE hides a window from OBS and Discord. combat-wraith
   already sets it by default unless `--capturable` is passed.
   https://www.unknowncheats.me/forum/printthread.php?t=723001
10. Microsoft - SetWindowDisplayAffinity: WDA_EXCLUDEFROMCAPTURE is supported
    from Windows 10 version 2004.
    https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowdisplayaffinity

## What the references share

- **Aim point is a real setting.** Most aim tools let the user pick the head
  or the body (chest) point instead of always using one.
- **Sticky target and switch delay stop the aim from flipping.** A short hold
  on the current target before switching to a better one keeps the aim calm
  when two enemies are close.
- **A start delay makes the aim feel less robotic.** Waiting a moment after
  the key goes down is a common legit setting.
- **Snaplines start where the user wants.** Bottom, crosshair or top edge.
- **Health text and FOV-only-while-aiming are common visual options.**
- **A north-up radar is a common choice** for players who read the minimap
  like a map instead of a compass.
- **Stream proof is already covered.** combat-wraith hides its window from
  capture by default, so no new setting is needed there.

## What changed

- `src/settings.hpp`: seven new settings with limits: `aim_point` (0..1),
  `aim_sticky_ms` (0..1000), `aim_delay_ms` (0..500), `snapline_origin`
  (0..2), `health_text`, `fov_only_aim`, `radar_north`.
- `src/config.cpp`: the seven keys load with clamps, save, export, import and
  are known to `--settings-check`; presets reset them to their defaults.
- `src/targetinfo.hpp`: `pickAimTarget` takes the aim point and an optional
  root; `pickAimTargetSticky` holds the current target inside the switch
  delay and drops it at once when it dies or leaves the FOV.
- `src/aim_curve.hpp`: `aimDelayReady` checks the start delay.
- `src/esp_shape.hpp`: `snaplineStart` returns the bottom, center or top
  start point.
- `src/radar.hpp`: `radarAxes` and `radarFacing` cover the rotate and
  north-up modes.
- `src/gameplay.cpp`: the aim step tracks the active state (`gAimActive`),
  the start delay, the sticky target and the aim point; the trigger uses the
  aim point too.
- `src/render.cpp`: the FOV circle can follow the active aim, the health
  number draws above the box, the snapline uses the chosen origin and the
  radar uses the axes and facing helpers.
- `src/menu.cpp`: a new `tuning` page (page 9, advanced mode) holds the seven
  rows; the trigger delay slider now uses the shared slider row, which fixes
  the 150% drag bug and gives the same drag feedback as every other slider.
- `src/flags.cpp`, `src/usage.cpp`, `src/menu_shot.cpp`: `--page` accepts
  0..9.
- `tests.cpp` adds `testTuning`; `src/menu_test.cpp` adds the tuning page
  checks and the 150% trigger delay drag; `src/flags_test.cpp` checks page 9
  and rejects page 10.
