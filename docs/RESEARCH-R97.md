# Research R97: trigger tools, aim marks, team ESP and default profile

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for the triggerbot, aim marks, team colors and profile loading, and adds every
missing piece to combat-wraith.

## Sources

1. Project Cheats - Combat Master VIP changelog: triggerbot burst and delay
   options, team check and team colors.
   https://www.projectcheats.com/en/changelogs/combatmastervip
2. Elysium CM - Veterancheats: full feature list with trigger key, trigger
   delay, trigger FOV, team check, aim offset and profile system.
   https://veterancheats.com/store/product/786-elysium-cm-lifetime/
3. KyTech - Combat Master: triggerbot, aimbot FOV circle, team check and ESP
   colors.
   https://kytech.store/
4. Levo Cheats - Combat Master: triggerbot hold, burst and magnet options.
   https://levocheats.com/
5. eManager - Combat Master: profile manager with a default profile loaded at
   start.
   https://emanager.gg/
6. hyper8683/CombatMasterToolkit - GitHub: external toolkit with trigger
   magnet and prediction dot.
   https://github.com/hyper8683/CombatMasterToolkit
7. ZoDDeL/CM-Ultimate - GitHub: Combat Master external with team ESP and
   random bone aim.
   https://github.com/ZoDDeL/CM-Ultimate
8. UnknownCheats - Combat Master Fully Featured Internal: trigger burst,
   trigger circle and team colors.
   https://www.unknowncheats.me/forum/other-fps-games/
9. ExeEdge - CS2 external: prediction dot and aim offset.
   https://exeedge.com/
10. Hexui - CS2: trigger magnet and trigger block key.
    https://hexui.com/
11. Jupiter - CS2: random bone aim and team ESP colors.
    https://jupitergaming.store/
12. Eternal 2 - FiveM: trigger burst shots and pause.
    https://eternalcheats.com/
13. Kazo - FiveM external: aim offset X and prediction dot.
    https://kazocheats.com/
14. RECALL - features: trigger block key, burst and magnet.
    https://projectrecall.lol/features
15. Lynx - documentation: default profile star and auto load at start.
    https://getlynx.cc/docs/

## What the references share

- **The triggerbot needs a block key.** Hexui and RECALL list a key that
  blocks the trigger for a moment, so the player can hold an angle without a
  shot. combat-wraith had no block key. A sixth key slot `block_key` (0 = none)
  stops the trigger while the key is down.
- **One shot is not always enough.** Eternal 2 and Project Cheats list burst
  shots and a pause between bursts. `trigger_burst` (1..5 shots) and
  `trigger_burst_pause` (0..1000 ms) fire a short burst and then rest.
- **The trigger can pull the aim.** Levo and RECALL list a trigger magnet that
  moves the crosshair toward the target while the trigger is on. The new
  `trigger_magnet` slider (0..100 %) pulls the mouse a small step each frame.
- **The trigger FOV should be visible.** KyTech and UnknownCheats draw a ring
  at the trigger radius. `trigger_circle` draws the ring and four ticks around
  the crosshair when the triggerbot is on.
- **Aim marks help tune the aim.** ExeEdge, Kazo and Jupiter list an aim
  offset and a prediction dot. `aim_offset_x` (-40..40 px) shifts the aim
  point left or right, and `prediction_dot` draws a dot where the lead aim
  will land for each shown player.
- **Random bone makes the aim less robotic.** ZoDDeL and Jupiter list random
  bone aim. `aim_random_bone` picks a new bone on each lock instead of always
  the closest one.
- **Teammates should look different.** Project Cheats and ZoDDeL list team
  ESP. `team_esp` draws teammates in blue boxes and blue offscreen arrows when
  the team check is on.
- **The default profile should load by itself.** eManager and Lynx list a
  default profile loaded at start. The profiles page now has a star button
  that sets `default_profile`, and the app loads that profile at start.

## What this round adds (1.49.0)

- New settings: `block_key`, `trigger_burst`, `trigger_burst_pause`,
  `trigger_magnet`, `trigger_circle`, `aim_offset_x`, `prediction_dot`,
  `aim_random_bone`, `team_esp`.
- New misc page (page 16) with three cards: trigger, aim marks and team.
  Search moves to page 17 and the rail has 18 slots.
- Config page keys card has six chips at 27 px rows; the binds page lists the
  block key row.
- Profiles page star button sets or clears the default profile; the app loads
  it at start.
- New tests for the trigger helpers, the aim helpers, the settings and the
  default profile, plus menu tests for the misc page, the star and the new
  search keys.

## What this round skips and why

- **Skeleton, names, armor and visible check** need data that the current
  offsets file does not carry. They wait for a new offsets schema.
- **Per-weapon settings, hitmarker, spectator list, kill delay, sound ESP,
  chams, unlock all and movement or weapon patches** need game writes or
  extra memory reads that the read-only overlay does not do.
