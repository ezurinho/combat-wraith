# Research R93: pinned rows, aim axis, aim flick, trigger still, fov color and radar opacity

Date: 2026-12-23

This round looks at what other cheat menus and overlays ship for menu search
and favorites, aim axis, aim flick, trigger standing checks, FOV circle color
and radar opacity, and adds every missing piece to combat-wraith.

## Sources

1. MalumMenu issue 713 - "Suggestion: search menu + favorites cheat toggle
   menu": a search field and a separate favorites list so a player reaches
   the toggles they use without walking every page.
   https://github.com/scp222thj/MalumMenu/issues/713
2. GorillaWare - Favorites and search: pin any mod, then find it again from
   the favorites list or the search box.
   https://gorillaware.xyz/guides/favorites-search
3. Project Cheats - Combat Master VIP: the Combat Master mod menu feature
   list, the closest reference to this game.
   https://www.projectcheats.com/en/ui/combatmastervip
4. Akira - Aim Assist: flick chance, how often a fast flick is used instead
   of a smooth guided swing, plus reaction delay and curves.
   https://docs.akiraghost.com/product-guides/akira-jni/features/combat/aim-assist
5. GriefBot - CS2 triggerbot: fire control with standing only, so the
   trigger holds the shot while the player moves.
   https://griefbot.net/cs2-triggerbot
6. Hexui - CS2 Triggerbot: timing and hitchance, the trigger waits on the
   player state before it fires.
   https://hexui.com/cheats/cs2/triggerbot/
7. ESHUB - Cheat Feature Wiki: FOV circle color and FOV circle opacity.
   https://eshubcheats.com/wiki/
8. Vanish - Roblox External Client: radar opacity, health bar rounding and
   text shadow options.
   https://vanish.re/
9. RECALL External features: humanized aim with soft aim, flick and
   stickiness options.
   https://projectrecall.lol/features
10. Eternal 2 - Premium External CS2 Cheat: aim humanization with reaction
    time and target switch delay.
    https://eternal-cheats.com/

## What the references share

- **A search page needs pins.** A long menu with sixteen pages is slow to
  walk. A star on every search row pins the rows a player changes most, and
  the pinned rows show first when the search field is empty.
- **The aim can move on one axis.** Some players want horizontal only or
  vertical only aim, so the other axis never moves.
- **A new target lock can flick.** A flick chance snaps the aim to a new
  target on the lock tick instead of gliding in, which reads as a fast hand
  movement.
- **The trigger can wait for a still player.** A standing check holds the
  shot while the local player moves, so the trigger never fires mid run.
- **The FOV ring can change color.** Gold is the default; enemy, white and
  cyan keep the ring readable on any map.
- **The radar panel can be more see through.** A radar opacity slider fades
  the dark panel so the game stays visible under the radar.

## What changed

- `src/settings.hpp`: five new settings with limits: `aim_axis` (0..2,
  default 0 both), `aim_flick` (0..100 %, default 0), `trigger_still` (off),
  `fov_color` (0..3, default 0 gold) and `radar_opacity` (20..100 %, default
  100).
- `src/aim_curve.hpp`: `aimAxisStep(dx, dy, axis)`, `aimFlickRoll(flickPct,
  roll01)` and `localStill(prev, cur, dtMs, maxSpeed)`.
- `src/esp_color.hpp`: `fovColor(mode, enemy)` and `fovColorName(mode)`.
- `src/esp_shape.hpp`: `radarBgAlpha(pct)` scales the old 190 alpha.
- `src/gameplay.cpp`: the aim step drops the other axis when aim axis is
  horizontal or vertical. On a new target lock the aim rolls the flick
  chance and uses smooth 1 for that tick. The trigger tracks the local body
  point and holds the shot while the player moves when trigger still is on.
- `src/render.cpp`: the FOV ring, its fill, ticks and centre dot follow the
  fov color segment. The radar background alpha follows the radar opacity
  slider. The live host reads and toggles pinned rows.
- `src/menu.cpp`: a new `more` page (advanced mode, page 14) holds the `more
  options` card with `aim axis`, `aim flick`, `trigger still`, `fov color`
  and `radar opacity`. The search page moves to page 15 and gains a star on
  every row: a click pins or unpins the row, pinned rows show first when the
  field is empty and the results card explains the pins. The rail fits
  sixteen slots at 29 px steps.
- `src/config.cpp`: the five keys load with clamps, save, export, import and
  are known to `--settings-check`. Pinned rows live in `settings.json` under
  `favorites` as a list of row names, at most 24, and survive a settings
  save.
- `src/flags.cpp`, `src/usage.cpp`, `src/menu_shot.cpp`: `--page` accepts
  0..15.
- `tests.cpp` adds the aim axis, flick, still, fov color and radar opacity
  checks, the five settings (clamp, save, load, reset) and the favorites
  storage checks; `src/menu_test.cpp` adds the more page, the pin star and
  the pinned-first search checks; `src/flags_test.cpp` checks pages 14 and
  15 and rejects page 16.
