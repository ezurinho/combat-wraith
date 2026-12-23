# Research R95: recoil pull, lock strictness, aim tremor, closest bone, radar trail, low hp mark and search highlight

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for recoil control, target lock strictness, aim humanization, closest bone
aiming, radar trails, low health marks and search highlighting, and adds every
missing piece to combat-wraith.

## Sources

1. GriefBot - CS2 aimbot: recoil control removes 0 to 100% of vertical and
   horizontal recoil while you spray; aim humanisation with curves, reaction
   delay, jitter, path bend and tremor; nearest to crosshair.
   https://griefbot.net/cs2-aimbot
2. Synthar - changelog: lock strictness (how much closer another enemy must be
   before the lock switches); search finds any setting on any page and opens
   it highlighted.
   https://synthar.cc/changelog
3. Elysium CM - Veterancheats: recoil control, closest bone, low-HP flash,
   target info panel, HUD position and interactive ESP preview.
   https://veterancheats.com/store/product/786-elysium-cm-lifetime/
4. FPSWare - CS2: nearest-bone targeting, recoil control and humanized aim
   paths.
   https://fpsware.com/products/cs2
5. Baam External - features: ghost trail showing where a player came from, and
   a live preview in the menu.
   https://baam.solutions/features
6. Project Cheats - Combat Master VIP changelog: aim bones, target lock and
   retention, interactive ESP preview.
   https://www.projectcheats.com/en/changelogs/combatmastervip
7. Lethality - CS2 external: RCS (recoil control) and aim humanization.
   https://lethality.io/store/lethality-cs-2-external.4/
8. Pellix - CS2 external: RCS (recoil control) and humanize.
   https://gcscheats.com/counter-strike-2-cheats/pellix/
9. RawCheats - what is a humanized aimbot: reaction time variance of 80 to
   250 ms between the key press and the aim start.
   https://rawcheats.com/answers/what-is-a-humanized-aimbot
10. iOSGods - Combat Master Mobile +20: aim point, priority and FOV circle
    options.
    https://iosgods.com/topic/218485-combat-master-mobile-20-jailed-cheats-aimbot-esp-boxes-lines-radar-120-fps-unlock-multihack/

## What the references share

- **Recoil pulls the mouse down while you shoot.** Every aim tool with a
  recoil control slider runs from 0 to 100% and works while the left button is
  held, so it covers both the trigger and a manual spray.
- **A locked target should not flip to a slightly closer enemy.** Lock
  strictness makes another target beat the held one by a share, so two enemies
  side by side never steal the lock.
- **A hand is never perfectly still.** Tremor adds a slow wobble on both axes,
  separate from the random jitter, so the path reads like a hand.
- **Closest bone aims where the crosshair already is.** When the crosshair
  sits on the legs, the aim goes to the legs instead of pulling up to the head.
- **The radar can show where a player came from.** A short trail of fading
  dots behind each enemy reads at a glance.
- **A low health target should stand out.** A red blinking health bar marks a
  nearly dead enemy without changing the box colour.
- **Search should land on the row.** Opening a row from the search page and
  highlighting it on its own page saves the second look.

## What changed

- `src/settings.hpp`: six new settings: `aim_lock_pct` (100..350 %, default
  100), `aim_tremor` (0..5 px, default 0), `aim_closest` (off), `recoil_pull`
  (0..100 %, default 0), `radar_trail` (off) and `low_hp` (0..100 %, default
  0).
- `src/aim_curve.hpp`: `aimTremorPx(tremorPx, nowMs, phase)` and
  `recoilStep(pullPct, roll01, dtMs)`.
- `src/targetinfo.hpp`: `clampLockPct`, `lockKeepsHeld`, closest bone in
  `pickAimTarget` and the lock strictness and closest bone parameters in
  `pickAimTargetSticky`.
- `src/radar.hpp`: `radarTrailLifeMs`, `radarTrailStepMs` and
  `radarTrailAlpha(ageMs, lifeMs)`.
- `src/esp_shape.hpp`: `lowHpActive(health, thresholdPct)` and
  `lowHpAlpha(baseAlpha, health, thresholdPct, clockSec)`.
- `src/gameplay.cpp`: the aim passes the lock strictness and closest bone
  settings, adds the tremor to both error axes, and `recoilStep` pulls the
  mouse down while the left button is held.
- `src/render.cpp`: the health bar and health text turn red and blink on a low
  target; the radar draws a fading trail behind each enemy.
- `src/menu.cpp`: the more page aim card gains `lock strictness`, `aim tremor`
  and `closest bone` (six rows) and the trigger and look card gains `recoil
  pull` (six rows plus the note); the radar card gains `radar trail` and the
  world card uses 27 px rows; the overlay box card gains `low hp mark` and the
  text and fov card uses 27 px rows with the scale hint in the title; the
  search page highlights the opened row on its own page for 1.6 s.
- `src/config.cpp`: the six settings clamp, save, load, reset and start at
  their defaults on every preset.
- `tests.cpp`: `testRound147Settings` covers the tremor, recoil, lock
  strictness, closest bone, radar trail, low hp mark and the six settings.
- `src/menu_test.cpp`: updates the radar, overlay and more page checks and adds
  the search highlight checks.

## What was skipped and why

- Skeleton ESP, player names, armor bar, visible check, per-weapon settings,
  hitmarker, spectator list and kill delay need data the overlay does not read
  today (bone list, name string, armor, raycast, weapon id, hit events,
  spectator list). They stay out until offsets.json carries those fields.
