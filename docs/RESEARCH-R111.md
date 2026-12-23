# Research R111: filters page, dynamic fov and aim marks

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for target filters, dynamic fov, deadzone feedback and bone cycling, and adds
every missing piece that fits the read-only overlay.

## Sources

1. Kernaim Call of Duty features explained: "Focus Downed: enables targeting
   of downed enemies", "Dynamic FOV: automatically expands the FOV when
   enemies are nearby", "Max Dynamic FOV: sets the maximum expansion cap" and
   "Distance Max: maximum distance at which the aimbot locks onto a target".
   https://help.kernaim.to/hc/help-center/articles/1773499933-call-of-dutu-features-explained
2. PROOFCORE docs feature explanation: "Ignore Groggy / DBNO: ignores players
   that are in a downed state", "Deadzone: a secondary, smaller FOV within the
   main FOV; inside this zone the aimbot stops adjusting", "Show Deadzone
   FOV: draws a visible circle for the deadzone" and "Bone Switch Delay: how
   fast the aimbot automatically cycles through selected bones".
   https://docs.proofcore.io/guides/features-explained
3. Whiteout feature list: "Visibility check, ignore NPCs/dead, friend
   filter", "Hitbox selector (head, neck, chest) or auto closest bone" and
   "Full FOV, hitbox, distance, and visibility controls".
   https://www.whiteoutexternal.com/features
4. RECALL External features: the Deadzone option ("off, the aim always trails
   a strafing enemy"), Reaction time, Target bone and distance falloff.
   https://projectrecall.lol/features
5. TSUKI Deadlock features: "Low HP priority: prioritizes low-health targets,
   with a configurable health threshold", "Bone selection: target head,
   chest, neck and other bones with configurable priorities", a deadzone in
   lock-on tuning and "Aim marker and FOV circle".
   https://tsuki.gg/products/deadlock/features
6. Project Cheats Combat Master VIP store: "Aimbot with visibility check and
   aiming at 4 bones", "Bone selection: Head, Neck, Chest and Waist",
   distance ESP and health bar.
   https://www.projectcheats.com/en/store/combatmastervip
7. Project Cheats Combat Master VIP changelog: "Adjustable maximum ESP
   distance", "Adjustable Distance position" and "Adjustable Health Bar
   position".
   https://www.projectcheats.com/en/changelogs/combatmastervip
8. Combat Master Cheats features: "Team and enemy filters", "FOV and bone
   priority" and distance and health readouts.
   https://combatmastercheats.com/features/
9. iOSGods Combat Master mod menu (+20 features): "Ignore Dead", "Max
   Distance", "Priority (Closest to FOV / Nearest / Lowest HP)" and "FOV
   Center X / Y".
   https://iosgods.com/topic/218485-combat-master-mobile-20-jailed-cheats-aimbot-esp-boxes-lines-radar-120-fps-unlock-multihack/
10. Baam External features: "Time in milliseconds, deadzone and maximum step
    in pixels, so it never moves further in one frame than a hand would" and
    the FOV circle drawn on screen.
    https://baam.solutions/features
11. externals.gg Nova features: Targeting ("filter targets with wall and
    visibility checks"), Target priority (crosshair, nearest, lowest health),
    FOV and lock indicator, and Hitbox Visualizer ("shows the active hitbox
    area while you tune targeting").
    https://externals.gg/docs/features
12. Levo Cheats Combat Master: aimbot with FOV cap, radar minimap and
    stream-proof overlay.
    https://levocheats.com/combat-master-cheats
13. Zadeyo Combat Master cheats guide: distance limits, FOV circle,
    smoothing and triggerbot delay settings.
    https://zadeyo.com/blog/combat-master-cheats-esp-aimbot-guide
14. GamingOnSteroids Combat Master Internal 1.3: aimbot, triggerbot, ESP,
    radar, crosshair, configs and themes.
    https://gamingonsteroids.com/topic/1222-gos-free-combat-master-internal-13/
15. CM-Ultimate releases (ZoDDeL): Combat Master table with ESP and aimbot
    extras and the public ESP + aimbot build.
    https://github.com/ZoDDeL/CM-Ultimate/releases

## What shipped in 1.63.0

- **Filters page**: a new `filters` page (advanced mode, page 26) sits
  between colors and search and holds three cards at 24 px rows: `target`,
  `dynamic fov` and `aim marks`.
- **Target**: the `target` card holds `focus downed` (`focus_downed`,
  default off: the aim and the trigger can pick a downed enemy), `min
  distance` (0..200 m, `min_distance`, default 0: skip enemies closer than
  this), `health filter` (`off`, `low`, `high`, `health_filter` 0..2,
  default 0) and `filter health` (1..100 %, `filter_health`, default 50:
  `low` keeps enemies at or below this health, `high` keeps enemies at or
  above it). The aim pick and the trigger pick use the same filter.
- **Dynamic fov**: the `dynamic fov` card holds `dynamic fov` (`dynamic_fov`,
  default off: the aim fov grows when the nearest enemy is closer than the
  range), `dynamic range` (10..200 m, `dynamic_range`, default 40) and
  `dynamic max` (100..300 %, `dynamic_max`, default 150: the fov at zero
  distance, 100 keeps the base fov).
- **Aim marks**: the `aim marks` card holds `deadzone ring` (`deadzone_ring`,
  default off: a small circle at the crosshair shows the aim deadzone radius)
  and `bone cycle` (0..2000 ms, `bone_cycle`, default 0: above 0 the aim bone
  steps through head, neck and chest every cycle ms; 0 keeps the picked
  bone).
- **Fixes**: the trigger react wait now re-rolls when the target under the
  crosshair changes, so a new enemy gets a fresh wait even when the box never
  went empty; the FOV ring follows the dynamic fov, so what you see is what
  the aim pick uses; the target marker, the aim line, the prediction dot and
  the trigger mark follow the bone cycle through one shared bone.
- **Layout**: the `filters` page uses 24 px rows, so the three cards end at
  270, 402 and 510, all above the status toast. The rail fits twenty-eight
  slots at 16 px steps and `--page` accepts 0..27; search is page 27.
- **Search**: the index adds the nine filters rows and the aliases
  `focus_downed`, `min_distance`, `health_filter`, `filter_health`,
  `dynamic_fov`, `dynamic_range`, `dynamic_max`, `deadzone_ring` and
  `bone_cycle`.

## Skipped this round

- Skeleton ESP, names, weapon tags, armor bars and visibility checks: the
  offsets file has no read fields for them.
- Facing cone and facing alert: the overlay reads no enemy view angles.
- Silent aim, magic bullet, no recoil and no spread: they write game memory
  or need data the overlay does not read.
- Sound pings and hit markers: the overlay reads no sound or hit events.
- Per-weapon profiles: the overlay reads no weapon data.
- Backtrack aim: it needs a longer position history in the aim loop and a
  ping read the overlay does not have.
- Track velocity and latency lead: they need a stable target velocity table
  in the aim loop; the prediction lead already covers the common case.
- ADS dynamic fov: the overlay reads no aim-down-sights flag, so the dynamic
  fov grows with distance instead.
