# Research R91: trigger timing, aim jitter, box rounding, text scale, health colour and menu search

Date: 2026-12-23

This round looks at what other external ESP and aim overlays ship for trigger
timing, aim humanization, box rounding, text scale, health bar colour and
finding a setting in a long menu, and adds every missing piece to
combat-wraith.

## Sources

1. DeepWiki - ByteCorum/DragonBurn combat features: aimbot humanization with
   micro-movements, jitter, curved paths, temporal smoothing and reaction
   delays, and smoothing that follows the distance.
   https://deepwiki.com/ByteCorum/DragonBurn/4.2.2-combat-features-(aimbot-rcs-triggerbot)
2. UnknownCheats - Aimbot Humanization: detection vectors and the small
   random offsets that make an aim path look less like a machine.
   https://www.unknowncheats.me/forum/anti-cheat-research/766811-aimbot-humanization.html
3. GuidedHacking - Humanized Aimbot: a path between the current mouse point
   and the target instead of a straight jump.
   https://guidedhacking.com/threads/humanized-aimbot-undetectable-aim-assist.20561/
4. Lynx Docs: trigger key bind Hold / Toggle / Always / Click, and trigger
   delay, cooldown, hold and padding timing.
   https://getlynx.cc/docs/
5. LinusWare features: trigger key or always on, tap or hold, tap cooldown.
   https://www.linusware.org/features
6. iOSGods - Combat Master Mobile +20 Jailed Cheats: scale text with
   distance, box rounding, health bar colour and text sizes.
   https://iosgods.com/topic/218485-combat-master-mobile-20-jailed-cheats-aimbot-esp-boxes-lines-radar-120-fps-unlock-multihack/
7. UnknownCheats - Combat Master internal cheat: box rounding slider, health
   bar full and empty colour and FOV circle colour.
   https://www.unknowncheats.me/forum/combat-master/586792-combat-master-internal-cheat.html

## What the references share

- **The trigger has a timing, not just a switch.** Players ask for a short
  wait after a target enters the box (a reaction delay) and for a hold time
  that keeps the mouse button down for a moment instead of a quick tap.
- **Humanization adds a small random offset.** A tiny jitter on the aim error
  makes the path less like a machine, and it is a slider so it can stay off.
- **Boxes can have rounded corners.** A rounding slider is a common ESP
  option next to the box style and the corner size.
- **Text can shrink with distance.** A far target reads better with a smaller
  distance and health number, so the screen stays clean.
- **The health bar colour can be fixed.** Auto (green to red), green, red or
  white covers the common requests.
- **A long menu needs a search.** With fifteen pages, a field that finds any
  row by name and jumps to its page is the fastest way to a setting.

## What changed

- `src/settings.hpp`: six new settings with limits: `trigger_react_ms`
  (0..500 ms, default 0), `trigger_hold_ms` (0..200 ms, default 0),
  `aim_jitter` (0..10 px, default 0), `box_rounding` (0..12 px, default 0),
  `text_scale` (off) and `health_color` (0 auto, 1 green, 2 red, 3 white,
  default 0).
- `src/aim_curve.hpp`: `triggerReactReady(insideMs, reactMs)`,
  `triggerHoldMs(holdMs)`, `triggerReleaseDue(nowMs, releaseMs)` and
  `aimJitterPx(jitterPx, roll)`.
- `src/esp_shape.hpp`: `boxLines` takes a rounding value and draws four
  edges and four three-segment arcs for a rounded full box; `boxRadius`
  clamps the radius to 0..12 px and half the shorter side; `scaledTextSize`
  shrinks the text to 60% at max distance.
- `src/esp_color.hpp`: `healthColor(hp, mode)` adds green, red and white
  modes; `healthColorName(mode)` names them.
- `src/gameplay.cpp`: the aim error takes the jitter offset on both axes.
  The trigger waits for the react delay after a target enters the box and
  holds the mouse button down for the hold time across ticks, so the aim
  never waits on a sleep. The button is released when the trigger turns off
  and when the loop stops.
- `src/render.cpp`: the box fill and lines follow the rounding; the distance
  and health text follow the text scale; the health bar and health number
  follow the health colour mode.
- `src/menu.cpp`: the extras page keeps the aim and trigger rows and gains
  `aim jitter`, `react delay` and `hold time`. A new `overlay` page
  (advanced mode, page 13) holds `box height`, `box width`, `box offset`,
  `box rounding`, `health color`, `text size`, `text scale`, `fov thickness`
  and `fov fill`. A new `search` page (advanced mode, page 14) has a text
  field and a list of matching rows; a click or Enter opens the row's page.
  The rail fits fifteen slots at 31 px steps. The status toast hides after
  four seconds on a running clock, so it never sits over the bottom rows
  forever. `--page` accepts 0..14.
- `src/config.cpp`: the six keys load with clamps, save, export, import and
  are known to `--settings-check`; presets and `resetSettings` reset them.
- `src/flags.cpp`, `src/usage.cpp`, `src/shot.cpp`, `src/menu_shot.cpp`: the
  page range is 0..14 and `--query <text>` types a search query for a shot.
- `tests.cpp` adds the react, hold, jitter, rounding, text scale and health
  colour checks and the six settings (clamp, save, load, reset);
  `src/menu_test.cpp` updates the extras page, adds the overlay page, the
  search page, the search index coverage check, the fifteenth rail slot and
  the toast hide checks; `src/flags_test.cpp` checks pages 13 and 14, rejects
  page 15 and checks `--query`.
