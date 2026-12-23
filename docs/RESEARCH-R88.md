# Research R88: box corners, fill strength, target limits and radar corner

Date: 2026-12-23

This round looks at what other external ESP and aim overlays ship for box
corners, box fill, target limits, distance units, snapline width and radar
placement, and adds every missing piece to combat-wraith.

## Sources

1. iOSGods - Combat Master Mobile mod menu (August 31, 2026): box corner
   length, box fill strength, max targets, hide dead players, distance unit
   (meters or feet), snapline width, health bar on all four sides and radar
   corner (bottom left, top left, top right, bottom right) plus a radar
   background switch.
   https://iosgods.com/topic/218485-combat-master-mobile-20-jailed-cheats-aimbot-esp-boxes-lines-radar-120-fps-unlock-multihack/
2. CheatSeller - LEX for Bloodstrike: corner bracket length, box fill
   opacity, max targets, hide dead, distance in meters or feet, snapline
   width and radar corner.
   https://cheatseller.com/catalog/blood-strike/lex
3. ESHUB Cheat Feature Wiki: corner size, fill strength, target cap, dead
   target filter, distance units, snapline thickness and radar corner.
   https://eshubcheats.com/wiki/
4. ShadowsPlay - Meccha Chameleon: box corner length, fill strength, target
   cap, distance unit and radar corner.
   https://shadowsplay.io/shop/meccha-chameleon/
5. DisconnectCheats - External Wardogs: corner brackets, box fill, max
   targets, hide dead, distance unit and radar background.
   https://disconnectcheats.com/products/wardogs-external/
6. FPSWare - CS2: adjustable boxes, corner length, fill opacity, target cap
   and 2D radar placement.
   https://fpsware.com/products/cs2
7. KernAim - CS2: box corners, fill, snapline width and radar options.
   https://kernaim.to/cheats/cs2

## What the references share

- **Box corners and fill strength are standard box options.** Players pick
  long or short corner brackets and a light or strong fill so the box reads
  well on their screen.
- **A target cap and a dead filter keep the screen clean.** A busy fight
  draws only the nearest few enemies, and downed players do not need a box.
- **Distance fades with range and can show feet.** A far player fades a
  little, and players who think in feet can switch the unit.
- **Snapline width is a common line option.** A thicker line is easier to
  follow on a big screen.
- **Radar corner and background are common radar options.** Players move the
  radar away from the action and turn the dark background off when they want
  a lighter frame.
- **The health bar sits on all four sides.** Left and right are not always
  free; top and bottom keep the bar clear of the box.

## What changed

- `src/settings.hpp`: nine new settings with limits: `corner_size` (10..60 %,
  default 28), `box_fill_alpha` (5..60 %, default 11), `max_targets` (0..32,
  default 0), `hide_dead` (off by default), `fade_distance` (off by default),
  `distance_unit` (0 m, 1 ft, default 0), `snapline_width` (1..4, default 1),
  `radar_corner` (0 bottom left, 1 top left, 2 top right, 3 bottom right,
  default 0) and `radar_bg` (on by default). `healthSideMax` is now 3.
- `src/esp_shape.hpp`: `boxLines` takes a corner percent (28 keeps the old
  0.28 width and 0.18 height arms), `boxFillAlpha` (11 keeps the old 28/255
  fill), `healthBarRect` for all four sides, `maxTargetsCount`,
  `hideDeadPlayer`, `fadeAlpha` (1 at the player, 0.35 at max distance),
  `distanceValue`, `distanceUnitName` and `snaplineWidth` (1 keeps the old
  1.2 px line).
- `src/radar.hpp`: `radarCenter` returns the radar centre for any of the four
  screen corners.
- `src/render.cpp`: the ESP loop hides dead targets, sorts by distance and
  caps the count when `max_targets` is above 0, fades the box, fill, text and
  dots with distance (a locked target stays solid), draws the health bar on
  all four sides, uses the corner size, fill strength, snapline width and
  distance unit, and the offscreen arrows follow the dead filter and the
  distance unit. The radar uses the corner centre and skips the dark fill and
  the inner grid or rings when `radar_bg` is off.
- `src/menu.cpp`: the tuning `esp` card health side segment has four cells
  (`left`, `right`, `top`, `bottom`); the radar card uses 28 px rows and the
  `world` card gains the `corner` segment and the `radar background` switch
  (8 rows at 28 px, ends at 594); a new `esp` page (advanced mode, page 11)
  holds the `targets` card (`max targets`, `hide dead`, `fade with distance`,
  `distance unit`) and the `box and lines` card (`corner size`, `fill
  strength`, `snapline width`). `--page` accepts 0..11.
- `src/config.cpp`: the nine keys load with clamps, save, export, import and
  are known to `--settings-check`; presets and `resetSettings` reset them.
- `tests.cpp` adds the corner size, fill strength, health rect, max targets,
  hide dead, fade, distance unit, snapline width and radar corner checks, and
  the nine settings (clamp, save, load, reset); `src/menu_test.cpp` updates
  the radar and tuning rows and adds the esp page checks; `src/flags_test.cpp`
  checks page 11 and rejects page 12.
