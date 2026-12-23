# Research R87: aim prediction, health bar options and radar shape

Date: 2026-12-23

This round looks at what other external ESP and aim overlays ship for moving
targets, health bars, head markers and the radar frame, and adds every missing
piece to combat-wraith.

## Sources

1. iOSGods - Combat Master Mobile mod menu (August 31, 2026): aim point,
   priority, smoothing, max turn per frame, prediction, prediction strength,
   health bar side (left / right / top / bottom), health bar thickness, head
   circle radius, box thickness and 2D radar options (size, range, dot size,
   background, rotate with camera).
   https://iosgods.com/topic/218485-combat-master-mobile-20-jailed-cheats-aimbot-esp-boxes-lines-radar-120-fps-unlock-multihack/
2. LunarCheats - MW4 Aimbot on PC: Smoothing, FOV and Prediction Explained
   (October 24, 2026): aim prediction leads moving targets, so shots land on
   players who run, slide or strafe instead of where they were a moment ago.
   https://lunarcheats.gg/blog/mw4-aimbot-pc-smoothing-fov-prediction
3. ESHUB Cheat Feature Wiki: health bar position (left, right, top, bottom)
   and radar shape (square, circle, hexagon, octagon).
   https://eshubcheats.com/wiki/
4. CheatSeller - LEX for Bloodstrike: health bar left / right / top / bottom
   and thickness; radar shape square / circle; radar dot size.
   https://cheatseller.com/catalog/blood-strike/lex
5. CheatSeller - CONNECT for Wardogs: health bar side, health bar bottom,
   radar player size and show team.
   https://cheatseller.com/catalog/wardogs/connect
6. ElitePVPers - CFF for Hunger: health bar side and health bar thickness.
   https://www.elitepvpers.com/forum/unlisted-games-trading/5392772-cff-hunger-aimbot-player-esp-loot-esp.html
7. DisconnectCheats - External Wardogs: side and bottom health bars.
   https://disconnectcheats.com/products/wardogs-external/
8. ShadowsPlay - Meccha Chameleon: health bar dock orientation (left, right,
   top, bottom) and radar shapes (circle, square and more).
   https://shadowsplay.io/shop/meccha-chameleon/
9. BlastAim - BO7 / Warzone External: aim prediction, recoil control and
   radar options.
   https://blastaim.com/en/store/cod/blastaim-bo7-external
10. KernAim - CS2: aim prediction, triggerbot delay, visibility check and
    2D radar.
    https://kernaim.to/cheats/cs2
11. FPSWare - CS2: aim prediction, adjustable boxes, health indicators and
    2D radar.
    https://fpsware.com/products/cs2

## What the references share

- **Aim prediction is a standard aim option.** It leads a moving target by its
  speed times a short lead time, so the aim does not trail behind a running or
  strafing player.
- **Health bar side and thickness are common ESP options.** Players move the
  bar to the right when the left side is busy, and make it wider on a large
  screen.
- **Head dot size is a common ESP option.** A small dot is subtle; a bigger
  one is easy to see at range.
- **Radar shape and dot size are common radar options.** Some players prefer a
  square frame, and bigger dots read better on a big screen.
- **Named profiles are a standard config option.** Players save a few named
  setups (legit, main, rage) and load one in a click instead of moving every
  slider again.

## What changed

- `src/settings.hpp`: six new settings with limits: `aim_prediction` (0..200
  ms, default 0), `health_side` (0 left, 1 right, default 0),
  `health_thickness` (1..5 px, default 3), `head_dot_size` (2..8, default 4),
  `radar_square` (off by default) and `radar_dot_size` (2..8, default 3).
- `src/aim_curve.hpp`: `LeadVec`, `aimVelocity` and `aimLeadPoint`. The speed
  comes from two positions and the time between them; a gap outside 1..250 ms
  or a speed above 25 m/s gives no lead, so a teleport or a bad read never
  throws the aim away. The lead time clamps to 200 ms.
- `src/gameplay.cpp`: the aim keeps the last body point and time of every
  player on every tick, even while the menu is open, and leads the aim point
  by the target speed times the prediction time.
- `src/esp_shape.hpp`: `healthBarX` (left or right of the box),
  `healthBarWidth` (1..5 px) and `headDotRadius` (2..8, 4 keeps the old 2.8 px
  dot).
- `src/radar.hpp`: `radarInRangeShape` (circle or square), `radarDotRadius`
  and `radarDotOuter` (3 keeps the old 3.2 px normal dot and 4.5 px locked
  dot).
- `src/render.cpp`: the health bar follows the side and thickness settings,
  the head dot follows the head size slider, the radar draws a square frame
  with grid lines when `radar_square` is on and keeps dots inside the square,
  and the radar dots follow the dot size slider.
- `src/menu.cpp`: the visuals `elements` card uses 28 px rows and gains `head
  dot` and `head size` (13 rows, ends at 558); the tuning `aim` card gains
  `prediction` (8 rows at 28 px), the tuning `esp` card holds `snapline from`,
  `health text`, `health side` and `bar thickness` (4 rows at 28 px, ends at
  574); the radar `world` card gains `radar square` and `dot size` (6 rows at
  28 px, ends at 562).
- `src/config.cpp`: the six keys load with clamps, save, export, import and
  are known to `--settings-check`; presets and `resetSettings` reset them.
- **Named profiles**: a new `profiles` page (advanced mode, page 10) holds a
  name field, `save profile`, `clear name` and a list of up to six saved
  profiles with `load` and `delete` buttons. `app::cleanProfileName`,
  `profileNames`, `saveProfile`, `loadProfile` and `deleteProfile` in
  `src/config.cpp` keep the profiles in `settings.json` under `profiles`, so
  a normal save never drops them. The overlay window never takes focus, so
  `pollTypedText` in `src/render.cpp` polls the keyboard for the name field
  (letters, digits, space, dash, underscore, backspace and enter).
  `--page` accepts 0..10.
- `tests.cpp` adds the lead, health side, health width, head size, radar shape
  and radar dot checks, the six settings (clamp, save, load, reset) and the
  profile name, save, load, list and delete checks; `src/menu_test.cpp` updates
  the visuals, radar and tuning rows and adds the new clicks and the profiles
  page checks; `src/flags_test.cpp` checks page 10 and rejects page 11.
