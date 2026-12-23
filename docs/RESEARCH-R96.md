# Research R96: HUD page, human timing and head ring

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for the HUD line, human timing and head markers, and adds every missing piece
to combat-wraith.

## Sources

1. RECALL - External features: soft aim, latency lead, reaction timing and the
   full aim controller list.
   https://projectrecall.lol/features
2. PowerAim - triggers: Fire Max Delay randomizes the press-to-release hold
   between 0 and the slider, and anti-trigger keys block a shot.
   https://poweraim.de/features/triggers/
3. Moonlight - client settings reference: manual override delay, humanizer
   strength and the grouped settings cards.
   https://moonlight.zip/docs/overviews/moonlight-client-settings-overview
4. ESHUB - cheat feature wiki: head circle, 3D boxes, advanced no recoil with
   separate axes.
   https://eshubcheats.com/wiki/
5. Lynx - documentation: target HUD, keybinds overlay, reaction delay, pixel
   offset and humanizer shake.
   https://getlynx.cc/docs/
6. Elysium CM - Veterancheats: HUD position, proximity threat alert, target
   info panel, speed display, hold time and menu key display.
   https://veterancheats.com/store/product/786-elysium-cm-lifetime/
7. Avalon AI - features: min and max hold time picked at random per shot.
   https://avalon.ai/features
8. Sylnar - CS2 DMA: spot time, minimum and maximum reaction, target-switch
   cooldown and kill hold, one timing per stage.
   https://sylnar.com/cs2
9. RawCheats - what is a humanized aimbot: reaction time variance between the
   key press and the aim start.
   https://rawcheats.com/answers/what-is-a-humanized-aimbot
10. Baam External - features: named profiles with a star for the ones you use,
    and a live preview in the menu.
    https://baam.solutions/features
11. GriefBot - CS2 aimbot: recoil humanisation with strength jitter and
    reaction time.
    https://griefbot.net/cs2-aimbot
12. Project Cheats - Combat Master VIP changelog: interactive ESP preview and
    per-element options.
    https://www.projectcheats.com/en/changelogs/combatmastervip
13. Pellix - CS2 external: humanize and head circle options.
    https://gcscheats.com/counter-strike-2-cheats/pellix/
14. Lethality - CS2 external: aim humanization and RCS.
    https://lethality.io/store/lethality-cs-2-external.4/
15. iOSGods - Combat Master Mobile +20: aim point, priority and FOV circle
    options.
    https://iosgods.com/topic/218485-combat-master-mobile-20-jailed-cheats-aimbot-esp-boxes-lines-radar-120-fps-unlock-multihack/

## What the references share

- **The HUD line should move out of the way.** Elysium lists a HUD position
  option, and the combat-wraith HUD was fixed at the top left. A corner pick
  and a size slider let it sit where the game UI is free.
- **The HUD can carry more than one line.** Target info, local speed, the
  active keys and a proximity alert are common HUD extras. A near alert turns
  the pill red when an enemy is close, so the eye catches it without reading.
- **The HUD switch belongs in the menu.** `hud` was saved in settings.json
  since the first build but had no row, so it could only be changed by hand.
- **Timing should not be a fixed number.** RawCheats and Sylnar describe
  reaction time variance, PowerAim and Avalon randomize the press hold, and
  Elysium keeps the aim for a short hold time after the key goes up. One fixed
  delay reads like a machine.
- **A head ring marks the head without hiding it.** ESHUB, Elysium and Pellix
  all list a head circle. A ring around the head sits outside the head dot, so
  both can be drawn together.

## What changed

- `src/settings.hpp`: ten new settings: `aim_delay_var` (0..200 ms, default
  0), `aim_hold_ms` (0..300 ms, default 0), `trigger_hold_var` (0..100 ms,
  default 0), `hud_corner` (0..3, default 0), `hud_target` (on), `hud_speed`
  (off), `hud_keys` (off), `near_alert` (0..100 m, default 0), `hud_scale`
  (80..140 %, default 100) and `head_ring` (off).
- `src/hud.hpp`: new pure helpers `hudScaleFactor`, `hudOrigin`,
  `nearAlertActive`, `localSpeedMps`, `hudSpeedText`, `hudNearText` and
  `hudKeysText`.
- `src/aim_curve.hpp`: `aimDelayWaitMs(delayMs, varMs, roll01)`,
  `clampAimHold`, `aimHoldReady(nowMs, releaseAtMs)` and
  `triggerHoldWithVar(holdMs, varMs, roll01)`.
- `src/esp_shape.hpp`: `headRingRadius(size)`.
- `src/gameplay.cpp`: each aim start rolls its own start delay, the aim keeps
  moving for the hold time after the key goes up, and each shot rolls its own
  hold time.
- `src/render.cpp`: the HUD pill moves to the chosen corner, scales with the
  size slider and draws up to five lines: status, target, speed, near alert
  and keys. The near alert turns the pill border, the bar and the dot red. The
  ESP draws a ring around every enemy head.
- `src/menu.cpp`: a new `hud` page (advanced mode, page 15) holds the `hud`
  card with eight rows (`hud`, `hud corner`, `hud side`, `hud target`,
  `hud speed`, `hud keys`, `near alert`, `hud scale`) and a live preview card
  that moves the mock pill to the chosen corner. The search page moves to page
  16 and the rail fits seventeen slots at 27 px steps. The visuals card gains
  `head ring` (fifteen rows at 27 px, the max distance hint moves into the
  title), the tuning aim card gains `aim delay var` (eleven rows at 27 px, the
  max distance hint moves into the title), the extras trigger card gains
  `hold variance` (six rows at 27 px, the cooldown hint moves into the title)
  and the more aim card gains `aim hold` (seven rows at 27 px).
- `src/config.cpp`: the ten settings clamp, save, load, reset and start at
  their defaults on every preset.
- `src/flags.cpp` and `src/menu_shot.cpp`: `--page` accepts 0..16.
- `tests.cpp`: `testRound148Settings` covers the delay variance, aim hold,
  hold variance, HUD helpers, head ring and the ten settings.
- `src/menu_test.cpp`: adds the hud page checks, updates the visuals, tuning,
  extras, more and search pages and the rail arrows, and adds the new search
  keys.

## What was skipped and why

- Skeleton ESP, player names, armor bar, visible check, per-weapon settings,
  hitmarker, spectator list, kill delay, sound ESP, chams, unlock all and
  movement or weapon patches beyond the existing patch table need data the
  overlay does not read today (bone list, name string, armor, raycast, weapon
  id, hit events, spectator list, sound events, material pointers). They stay
  out until offsets.json carries those fields.
- A default profile star on the profiles page needs a saved default name and
  an auto-load step at start; it is planned for a later round.
- A trigger block key needs a sixth key chip and a wider binds card; it is
  planned for a later round.
