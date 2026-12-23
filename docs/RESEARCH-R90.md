# Research R90: aim line, target marker, smoothing curves, trigger modes and box size

Date: 2026-12-23

This round looks at what other external ESP and aim overlays ship for aim
lines, target markers, smoothing curves, trigger modes, box size and offset,
text size and the FOV ring, and adds every missing piece to combat-wraith.

## Sources

1. iOSGods - Combat Master Mobile +20 Jailed Cheats: trigger hold fire /
   always, trigger on box entry, FOV circle thickness, filled FOV, target
   marker, aimbot line (from, width, extend to target), character height, box
   width ratio, box vertical offset and text sizes.
   https://iosgods.com/topic/218485-combat-master-mobile-20-jailed-cheats-aimbot-esp-boxes-lines-radar-120-fps-unlock-multihack/
2. Project Cheats - Combat Master VIP: alignment line, interactive ESP
   preview, individual colours and target lock and retention.
   https://www.projectcheats.com/en/changelogs/combatmastervip
3. ExeEdge - CS2 External: smoothing Exp / Linear / SmoothStep / EaseOut, aim
   FOV with circle and fill, target indicator and aim line.
   https://exeedge.cx/cheats/cs2/external
4. DeepWiki - borsuczyna/CS2-External-Cheat configuration: smoothing method
   (Linear and others) and draw FOV circle.
   https://deepwiki.com/borsuczyna/CS2-External-Cheat/6-configuration
5. Lynx Docs: trigger key bind Hold / Toggle / Always / Click; delay,
   cooldown, hold and padding timing.
   https://getlynx.cc/docs/
6. LinusWare features: trigger key or always on, tap or hold, tap cooldown.
   https://www.linusware.org/features
7. CookieBunker - CS2 Lethality External: humanization and curvature,
   smoothing, target line and colour, FOV circle draw.
   https://www.cookiebunker.com/product/counter-strike-2-lethality
8. UnknownCheats - Combat Master internal cheat: FOV circle thickness and
   only show the FOV circle when aiming.
   https://www.unknowncheats.me/forum/combat-master/586792-combat-master-internal-cheat.html

## What the references share

- **An aim line shows where the aim is locked.** A line from the crosshair,
  the bottom or the top to the locked target makes the target obvious.
- **A target marker marks the locked aim point.** A ring with four ticks
  around the head or body reads faster than a small dot.
- **Smoothing has curves.** Linear, exp, smoothstep and ease-out move a
  different share of the error each tick, so players can pick the feel.
- **The trigger has more than hold and toggle.** Players ask for an always-on
  mode and for firing only when a target enters the box.
- **Box size and offset are common ESP tuning.** A taller, wider or shifted
  box fits different games and screens.
- **Text size is a real option.** A bigger distance or health number reads
  better on a big screen.
- **The FOV ring has a width and a fill.** A thicker ring and a faint fill
  make the aim circle easy to see.

## What changed

- `src/settings.hpp`: thirteen new settings with limits: `aim_line` (off),
  `aim_line_from` (0 bottom, 1 crosshair, 2 top, default 1), `aim_line_width`
  (1..4, default 1), `target_marker` (off), `aim_smooth_mode` (0 linear,
  1 exp, 2 smoothstep, 3 ease out, default 0), `trigger_mode` (0 hold,
  1 toggle, 2 always, default 0), `trigger_entry` (off), `box_height`
  (50..150 %, default 100), `box_width` (50..150 %, default 100),
  `box_offset_y` (-40..40 px, default 0), `text_size` (10..24 px, default
  17), `fov_thickness` (1..4, default 1) and `fov_fill` (off).
- `src/esp_shape.hpp`: `boxHeight`, `boxWidth`, `boxTop`, `textSize`,
  `fovLineWidth`, `fovFillAlpha`, `markerRadius`, `markerTicks`, and
  `healthTextOffset` takes the text size so a bigger number never overlaps
  the box.
- `src/aim_curve.hpp`: `smoothFactor(mode, smooth)` (linear, exp, smoothstep,
  ease out), `aimStepPixels` takes the mode, `triggerActive(mode,
  triggerToggle, keyDown, latched, wasDown)` and `triggerEntry(inside,
  wasInside, entryOnly)`.
- `src/gameplay.cpp`: the aim step uses the smoothing curve; the trigger uses
  the trigger mode and fires only on box entry when that switch is on.
- `src/render.cpp`: the FOV ring follows the thickness and fill settings; the
  box follows the height, width and offset settings; the distance and health
  text follow the text size; the aim line draws from the chosen origin to the
  locked aim point; the target marker draws a ring and four ticks on the
  locked aim point.
- `src/menu.cpp`: the trigger card `trigger toggle` switch becomes the
  `trigger mode` segment (`hold`, `toggle`, `always`), keeping `trigger_toggle`
  in sync for old files. A new `extras` page (advanced mode, page 12) holds
  the `aim and trigger` card (`aim line`, `line from`, `line width`,
  `target marker`, `smoothing`, `trigger on entry`) and the `overlay` card
  (`box height`, `box width`, `box offset`, `text size`, `fov thickness`,
  `fov fill`). The ESP preview follows the box size, box offset and text size.
  `--page` accepts 0..12.
- `src/config.cpp`: the thirteen keys load with clamps, save, export, import
  and are known to `--settings-check`; presets and `resetSettings` reset them.
- `tests.cpp` adds the box size, box offset, text size, FOV width and fill,
  marker ticks, smoothing curve, trigger mode and trigger entry checks, and
  the thirteen settings (clamp, save, load, reset); `src/menu_test.cpp`
  updates the trigger card and preview text size and adds the extras page
  checks; `src/flags_test.cpp` checks page 12 and rejects page 13.
