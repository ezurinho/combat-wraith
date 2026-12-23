# Research R109: feel page, aim pull and trigger target

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for aim feel, trigger targeting and the small fixes around them, and adds
every missing piece that fits the read-only overlay.

## Sources

1. Elysium CM (Veterancheats): aim path, smoothing X and Y, target priority,
   bone selection, closest bone, random bone, sticky target, switch cooldown,
   hold time, recoil control and triggerbot options for Combat Master.
   https://veterancheats.com/store/product/786-elysium-cm-lifetime/
2. RECALL External features: target mode, strength, soft aim, response curves
   (linear, smooth, spring), settle time, damping, distance falloff, falloff
   shape, edge strength, vertical scale, trigger target (head, chest, both,
   full entity), hitbox slack and fire delay.
   https://projectrecall.lol/features
3. iOSGods Combat Master mod menu (+20 features): aim point, priority,
   smoothing, max turn per frame, trigger on box entry, FOV circle options,
   target lock, prediction, marker and line colours.
   https://iosgods.com/topic/218485-combat-master-mobile-20-jailed-cheats-aimbot-esp-boxes-lines-radar-120-fps-unlock-multihack/
4. Project Cheats Combat Master VIP: aimbot with target lock and retention,
   bone selection, interactive ESP preview and individual colours.
   https://www.projectcheats.com/en/store/combatmastervip
5. Project Cheats Combat Master changelog: aimbot bones, ESP elements and
   individual colours for every element.
   https://www.projectcheats.com/en/changelogs/combatmastervip
6. Whiteout feature list: independent H/V smoothing, sticky aim, hitbox
   selector, auto closest bone and smart trigger.
   https://www.whiteoutexternal.com/features
7. kawinkp080-ux/combat-master-overlay: aimbot with smoothing curve and bone
   priority, triggerbot with delay and hold key.
   https://github.com/kawinkp080-ux/combat-master-overlay
8. Combat Master cheats gist (VedanshTyagi19): smooth aim, bone priority,
   FOV ring and trigger settings.
   https://gist.github.com/VedanshTyagi19/399bd82b5b71d0f4a31c7c983e2d9c5e
9. Combat Master Cheats features: aimbot with FOV and bone priority, radar
   minimap and ESP filters.
   https://combatmastercheats.com/features/
10. Levo Cheats Combat Master: player ESP, aimbot with FOV cap, radar and
    stream-proof overlay.
    https://levocheats.com/combat-master-cheats
11. Zadeyo Combat Master cheats guide: aimbot bones, FOV circle, smoothing,
    recoil control and triggerbot delay settings.
    https://zadeyo.com/blog/combat-master-cheats-esp-aimbot-guide
12. GamingOnSteroids Combat Master Internal 1.3: aimbot, triggerbot, ESP,
    radar, crosshair, configs and themes.
    https://gamingonsteroids.com/topic/1222-gos-free-combat-master-internal-13/
13. Baam External features: ESP elements, live preview, ghost trail and
    death ESP.
    https://baam.solutions/features
14. UnknownCheats aimbot smoothing threads: human aim paths, random smooth
    values and tracking corrections.
    https://www.unknowncheats.me/forum/programming-for-beginners/376590-aimbot-smoothing.html
15. UnknownCheats aimbot humanization thread: randomized smooth values and
    human-like corrections.
    https://www.unknowncheats.me/forum/3882505-post1.html

## What shipped in 1.61.0

- **Feel page**: a new `feel` page (advanced mode, page 24) sits between trail
  and search and holds three cards at 24 px rows.
- **Aim pull**: the `aim pull` card holds `aim strength` (10..100 %,
  `aim_strength`, default 100: scales the whole aim step), `vertical scale`
  (0..200 %, `aim_vertical`, default 100: scales the vertical step) and
  `edge curve` (`soft`, `linear`, `sharp`, `aim_edge_curve` 0..2, default 0:
  shapes the aim edge fade). Helpers `wraith::aimStrengthFactor`,
  `wraith::aimVerticalFactor` and `wraith::aimEdgeFactor` with a curve.
- **Aim spring**: the `aim spring` card holds `spring` (`aim_spring`, default
  off: a damped spring moves the aim instead of the smooth step), `settle
  time` (60..600 ms, `aim_settle`, default 160) and `damping` (30..150 %,
  `aim_damping`, default 100: under 100 overshoots a little, 100 lands clean
  and over 100 drags). Helpers `wraith::clampAimSettle`,
  `wraith::clampAimDamping` and `wraith::aimSpringStep`.
- **Trigger target**: the `trigger target` card holds `trigger target`
  (`aim`, `head`, `chest`, `box`, `trigger_target` 0..3, default 0: the
  trigger tests the aim point, the head, the chest or the whole screen box
  the ESP draws), `box slack` (0..20 px, `trigger_slack`, default 0: extra
  pixels around the trigger box) and `react var` (0..200 ms,
  `trigger_react_var`, default 0: a random extra wait on top of the react
  delay). Helpers `wraith::pickTriggerTarget`, `wraith::clampTriggerTarget`,
  `wraith::triggerTargetName`, `wraith::triggerReactWaitMs` and
  `esp::boxRect`.
- **Fixes**: the aim line, the target marker and the prediction dot now sit
  on the real aim bone point (neck, chest, waist and legs) instead of only
  head or body; the radar view cone and the radar last seen ring follow the
  radar colour; the HUD speed line drops its old sample when it is off; the
  compass hides dead players with the same rule as the ESP.
- **Layout**: the `feel` page uses 24 px rows, so the three cards end at 246,
  378 and 510, all above the status toast. The rail fits twenty-six slots at
  17 px steps and `--page` accepts 0..25; search is page 25.
- **Search**: the index adds the nine feel rows and the aliases
  `aim_strength`, `aim_vertical`, `aim_edge_curve`, `aim_spring`,
  `aim_settle`, `aim_damping`, `trigger_target`, `trigger_slack` and
  `trigger_react_var`.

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
