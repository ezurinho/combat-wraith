# Research R98: feature hotkeys, aim 360, team colour and HUD enemies

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for feature hotkeys, wide aim, team colours and the HUD count line, and adds
every missing piece to combat-wraith.

## Sources

1. Elysium CM - Veterancheats: full feature list with toggle hotkeys for ESP,
   aimbot, triggerbot, radar and crosshair, a 360 aimbot option, team colours
   and an arrow radius option.
   https://veterancheats.com/store/product/786-elysium-cm-lifetime/
2. Project Cheats - Combat Master VIP changelog: ally ESP, team colours and
   per-element ESP options.
   https://www.projectcheats.com/en/changelogs/combatmastervip
3. kawinkp080-ux/combat-master-overlay - GitHub: hot-swappable profiles,
   radar overlay and trigger hold key.
   https://github.com/kawinkp080-ux/combat-master-overlay
4. Read1dno/vesta - GitHub: radar activation modes, FOV modes and a full
   feature list for an external overlay.
   https://github.com/Read1dno/vesta
5. Zadeyo - Combat Master cheats guide: ESP, aimbot, triggerbot and radar
   feature list.
   https://zadeyo.com/blog/combat-master-cheats-esp-aimbot-guide
6. Combat Master Cheats - official site: player ESP, aimbot, radar and stream
   proof modules.
   https://combatmastercheats.com/
7. KyTech - Combat Master: aimbot, triggerbot, team checks and ESP options.
   https://kytech.cloud/product/cm
8. Belik-75/External-Combat-Master-Cheats - GitHub: external Combat Master
   cheat feature list.
   https://github.com/Belik-75/External-Combat-Master-Cheats
9. UnknownCheats - Combat Master Fully Featured Internal: aimbot and visuals
   feature list.
   https://www.unknowncheats.me/forum/combat-master/677171-combat-master-featured-internal.html
10. GamingOnSteroids - Combat Master Internal: aimbot, ESP and radar list.
    https://gamingonsteroids.com/topic/1222-gos-free-combat-master-internal-13/

## What the references share

- **Every switch should have a key.** Elysium lists toggle hotkeys for ESP,
  aimbot, triggerbot, radar and crosshair, and Vesta lists hold, toggle and
  always activation for its radar. combat-wraith only had keys for the menu,
  aim, trigger, overlay, panic and trigger block. A new `hotkeys` page holds
  five feature keys (`esp_key`, `aimbot_key`, `triggerbot_key`, `radar_key`,
  `crosshair_key`, 0 = none). A key press flips its switch on the edge, so a
  held key never flips twice.
- **The aimbot can ignore the FOV circle.** Elysium lists a 360 aimbot. The
  new `aim_360` switch on the misc page opens the screen radius, so the aim
  picks any target on screen instead of only the ones inside the FOV circle.
- **Team colours should be a choice.** Elysium and Project Cheats list team
  colours. The new `team_color` segment on the misc page picks blue (the old
  rule), green, cyan or yellow for team ESP boxes, offscreen arrows and radar
  mates.
- **The HUD can count enemies.** The new `hud_enemies` switch on the hud page
  adds an `enemies N` line with the same filter as the ESP shown list.

## What this round adds (1.50.0)

- New settings: `esp_key`, `aimbot_key`, `triggerbot_key`, `radar_key`,
  `crosshair_key`, `aim_360`, `team_color`, `hud_enemies`.
- New hotkeys page (page 17) with the five feature key chips. Search moves to
  page 18 and the rail has 19 slots at 24 px steps.
- The misc page aim marks card gains `aim 360`; the team card gains the
  `team color` segment.
- The hud page gains `hud enemies` as row 6; rows are 27 px and the preview is
  170 px tall, so the card ends at 417 and the preview at 595.
- `--settings-check` names the five feature keys on the key line and reports
  a shared key with the other six keys.
- New tests for the aim 360 radius, the key edge, the team colours, the HUD
  enemies line, the eight settings and the key conflicts, plus menu tests for
  the hotkeys page, the misc and hud rows and the new search keys.

## What this round skips and why

- **Skeleton, names, armor and visible check** need data that the current
  offsets file does not carry. They wait for a new offsets schema.
- **Per-weapon settings, hitmarker, spectator list, kill delay, sound ESP,
  chams, unlock all and movement or weapon patches** need game writes or
  extra memory reads that the read-only overlay does not do.
- **Arrow radius** fits the same idea as the other ESP rows, but the esp page
  has no room left above the preview card. It waits for a layout change.
