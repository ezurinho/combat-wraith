# Research R89: enemy colour, aim range, aim activation, aim curve and ESP preview

Date: 2026-12-23

This round looks at what other external ESP and aim overlays ship for enemy
colours, aim range, downed targets, aim activation, aim curves and live ESP
previews, and adds every missing piece to combat-wraith.

## Sources

1. Project Cheats - Combat Master VIP: enemy colour picker, aim max distance,
   ignore downed, aim key mode (hold, toggle, always), aim curve and a live
   ESP preview.
   https://www.projectcheats.com/en/changelogs/combatmastervip
2. iOSGods - Combat Master Mobile mod menu (August 31, 2026): ESP colour
   options, aim distance, aim activation modes, aim curve and a preview box.
   https://iosgods.com/topic/218485-combat-master-mobile-20-jailed-cheats-aimbot-esp-boxes-lines-radar-120-fps-unlock-multihack/
3. Platinmods - Combat Master Mobile FPS mod menu: ESP lines, boxes, distance
   and aimbot with a FOV check.
   https://platinmods.com/threads/combat-master-mobile-fps-ver-0-30-4-mod-menu-apk-esp-aimbot-unlock-all-more.318298/
4. UnknownCheats - Combat Master fully featured internal: dynamic box,
   rotatable preview and aim settings.
   https://www.unknowncheats.me/forum/combat-master/677171-combat-master-featured-internal.html
5. UnknownCheats - Combat Master internal cheat: aim bone dropdown, FOV
   circle, snaplines and health bar.
   https://www.unknowncheats.me/forum/combat-master/586792-combat-master-internal-cheat.html
6. Lynx Docs: aim key bind hold, toggle or always; aim smoothing and curve.
   https://getlynx.cc/docs/
7. UnknownCheats - BO3Z Toolbox Overlay: customisable locked target colour,
   target lock retention and ESP colour options.
   https://www.unknowncheats.me/forum/call-of-duty-black-ops-3-a/784110-bo3z-toolbox-overlay-aimbot-esp-radar.html
8. UnknownCheats - SurrounDead: toggle box, name and distance ESP with colour
   options.
   https://www.unknowncheats.me/forum/other-fps-games/722344-surroundead.html
9. hack.sale - cheats for online games: feature lists for Combat Master
   overlays with aim, ESP, radar and colour options.
   https://hack.sale/en/

## What the references share

- **Enemy colour is a standard ESP option.** Players pick a fixed colour
  (red, green, cyan, white) or a cycling hue so the box reads well on every
  map, and some keep the old team rule.
- **Aim range is separate from the ESP range.** A player may want boxes out to
  400 m but the aim only out to 120 m, so the aim needs its own distance cap.
- **Downed players are skipped by the aim.** A player on the floor is not a
  threat, so the aim moves to the next standing enemy.
- **Aim activation has more than hold and toggle.** Players ask for either key
  (aim key or trigger key) and for an always-on mode.
- **An aim curve makes the path less robotic.** A straight line to the target
  is easy to spot; a small bend that straightens as the aim gets close looks
  more natural.
- **A live ESP preview shows the result before the game.** A small preview
  box in the menu draws the box, fill, corners, health bar, head dot,
  snapline and distance text with the current settings.

## What changed

- `src/esp_color.hpp` (new): `esp::Rgb`, `esp::enemyColor(setting, team,
  seconds)` (0 team rule, 1 red, 2 green, 3 cyan, 4 white, 5 rgb cycle every
  6 s), `esp::enemyColorName` and `esp::healthColor(hp)` (green at full,
  amber near half, red at zero).
- `src/settings.hpp`: four new settings with limits: `esp_color` (0..5,
  default 0), `aim_distance` (0..1000 m, default 0 uses max distance),
  `aim_mode` (0..2, default 0), `aim_curve` (0..100 %, default 0).
- `src/aim_curve.hpp`: `wraith::AimVec`, `wraith::aimCurveStep(dx, dy,
  curvePct)` (bends the step up to 0.45 rad while the error is large and
  keeps its length), `wraith::aimActive(mode, aimToggle, aimKeyDown,
  triggerKeyDown, latched, wasDown)` and `wraith::aimRange(aimDistance,
  maxDistance)`.
- `src/gameplay.cpp`: the aim and the trigger use `aimActive` and `aimRange`;
  the aim step goes through `aimCurveStep` after `aimStepPixels`. Downed
  players were already skipped by `pickAimTarget` when health reads, and a
  sticky target drops at once when it dies; the existing tests cover both.
- `src/esp_shape.hpp`: `distanceTextOffset(side, thickness, barOn)` and
  `healthTextOffset(side, thickness, barOn)`, so a bottom or top health bar
  never overlaps the distance text or the health number.
- `src/render.cpp`: the ESP box, fill, snapline, distance text, head dot,
  offscreen arrows, radar enemy dots and the HUD closest line use
  `enemyColor`; the health bar uses `healthColor`; the distance and health
  text use the new offsets.
- `src/menu.cpp`: the esp page `box and lines` card gains the `enemy color`
  segment (`team`, `red`, `green`, `cyan`, `white`, `rgb`) and a live
  `preview` card under it (`espPreview`). The aim page gains the `activation`
  segment (`hold`, `toggle`, `either`, `always`) in simple and advanced mode,
  the `aim curve` slider in advanced mode and the preset segment moves into
  the aim card as row 0. The tuning page aim card gains `aim distance`
  (0..1000 m) with the note `0 m uses the max distance`; the `health text`
  switch moves to the visuals elements card next to `health bars`.
- `src/config.cpp`: the four keys load with clamps, save, export, import and
  are known to `--settings-check`; presets and `resetSettings` reset them.
- `tests.cpp` adds the aim curve, aim activation, aim range, enemy colour,
  health colour and text offset checks, and the four settings (clamp, save,
  load, reset); `src/menu_test.cpp` updates the aim, visuals, tuning and esp
  rows and adds the activation, aim curve, enemy colour and preview checks.
