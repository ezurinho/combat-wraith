# Research R94: aim bones, target switch pause, trigger grounded, fov opacity and search by key

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for aim bones, target switch timing, trigger ground checks, FOV ring opacity
and search by settings key, and adds every missing piece to combat-wraith.

## Sources

1. Project Cheats - Combat Master VIP changelog: aimbot with head, neck, chest
   and waist targeting, target lock and retention, enemy and ally ESP.
   https://www.projectcheats.com/en/changelogs/combatmastervip
2. iOSGods - Combat Master Mobile +20: aim point (head, neck, chest, body),
   FOV circle color and thickness, FOV circle opacity, target lock options.
   https://iosgods.com/topic/218485-combat-master-mobile-20-jailed-cheats-aimbot-esp-boxes-lines-radar-120-fps-unlock-multihack/
3. Vivid Cheats - Legit Aimbot Settings: target switch delay of 150 to 300 ms
   between targets avoids unnatural flicks.
   https://vividcheats.com/blog/legit-aimbot-settings
4. Vivid Cheats - What is target switch delay: a short pause before the aim
   moves from one enemy to the next.
   https://vividcheats.com/glossary/target-switch-delay
5. Sensory - Aimbot: hitboxes for head, neck, chest, pelvis and legs, aim
   delay and kill delay.
   https://sensory.ac/docs/valorant/features/aimbot
6. GriefBot - CS2 triggerbot: fire control with standing only, so the trigger
   holds the shot while the player moves.
   https://griefbot.net/cs2-triggerbot
7. ESHUB - Cheat Feature Wiki: FOV circle color and FOV circle opacity.
   https://eshubcheats.com/wiki/
8. Baam External features: named profiles with a star for the ones you use,
   and a live preview in the menu.
   https://baam.solutions/features

## What the references share

- **The aim point is more than head or body.** The Combat Master cheats offer
  head, neck, chest and waist, and other overlays add legs. The game gives us
  a head point and a chest point, so the extra bones can follow the same
  head-to-body line.
- **A target switch needs a short pause.** A human does not snap from one
  enemy to the next in the same frame. A pause of 150 to 300 ms after the
  locked target changes reads as a reaction, not a machine.
- **The trigger can wait for the ground.** A jump or a fall is a bad moment
  to fire; a grounded check holds the shot while the local player is in the
  air.
- **The FOV ring can fade.** One opacity slider fades the ring, the fill, the
  ticks and the centre dot together, so the ring never hides the game.
- **A search page should find settings keys.** People edit `settings.json`
  and then look for the row by its key, such as `trigger_cooldown_ms` or
  `aim_flick`.

## What changed

- `src/settings.hpp`: `aim_point` now runs 0..4 (0 head, 1 chest, 2 neck,
  3 waist, 4 legs; 1 keeps the old body point) and three new settings:
  `aim_switch_ms` (0..300 ms, default 0), `trigger_ground` (off) and
  `fov_opacity` (20..100 %, default 100).
- `src/targetinfo.hpp`: `aimBonePoint(head, body, point)` builds every bone
  point on the head-to-body line: neck 35% from the head to the body, waist
  55% past the body, legs 110% past the body. `clampAimPoint` and
  `aimPointName` cover all five points, and `pickAimTarget` uses the bone
  point.
- `src/aim_curve.hpp`: `aimSwitchReady(sinceSwitchMs, switchMs)` and
  `localGrounded(prev, cur, dtMs, maxUpSpeed)`.
- `src/esp_shape.hpp`: `fovAlpha(baseAlpha, opacityPct)` scales one FOV
  alpha.
- `src/gameplay.cpp`: the aim pauses after a target switch when the switch
  pause is above 0. The trigger holds the shot while the local player jumps
  or falls when trigger grounded is on.
- `src/render.cpp`: the FOV ring, its fill, the four ticks and the centre dot
  follow the fov opacity slider.
- `src/menu.cpp`: the tuning page aim point segment has five cells in
  top-to-bottom order (head, neck, chest, waist, legs). The more page splits
  into two cards: `aim` (aim axis, aim flick, switch pause) and `trigger and
  look` (trigger still, trigger grounded, fov color, fov opacity, radar
  opacity). The search page treats underscores and dashes as spaces and an
  alias table maps the settings keys whose row name differs, so
  `trigger_cooldown_ms` finds `shot cooldown` and `aim_flick` finds
  `aim flick`.
- `src/config.cpp`: the three keys load with clamps, save, export, import and
  are known to `--settings-check`; presets and `resetSettings` reset them.
- `tests.cpp` adds the aim bone, switch pause, grounded and fov opacity checks
  and the settings (clamp, save, load, reset); `src/menu_test.cpp` updates
  the tuning aim point cells, the more page cards and adds the search key
  alias checks.
