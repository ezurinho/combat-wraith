# Research R110: colors page, trigger mark and spring fix

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for per-element colours, trigger feedback and aim spring feel, and adds every
missing piece that fits the read-only overlay.

## Sources

1. Project Cheats Combat Master VIP changelog: "Individual colors for every
   ESP element", adjustable name, distance and health bar positions and an
   interactive ESP preview.
   https://www.projectcheats.com/en/changelogs/combatmastervip
2. Project Cheats Combat Master VIP store: enemy and ally ESP, 2D box styles,
   distance, health bar, individual colours and an interactive preview.
   https://www.projectcheats.com/en/store/combatmastervip
3. Whiteout feature list: "Full color customization for every element",
   "Rainbow ESP", head circle and head dot markers.
   https://www.whiteoutexternal.com/features
4. Baam External features: name with its own colour, health bar with a
   position and a dynamic colour, live preview in the menu.
   https://baam.solutions/features
5. RECALL External features: the Colours section (name, distance, target and
   FOV colours, RGB toggles, "RGB speed: how fast the rainbow cycles, for
   everything using it") and "Show hitbox: draw the circle the trigger
   actually tests, green when a shot would pull. Same call as the firing
   test, so what you see is what fires."
   https://projectrecall.lol/features
6. Elysium CM (Veterancheats): colour customisation, theme customisation,
   locked-target highlight, low-HP flash and target info panel.
   https://veterancheats.com/store/product/786-elysium-cm-lifetime/
7. iOSGods Combat Master mod menu (+20 features): marker and line colours,
   FOV circle options and trigger on box entry.
   https://iosgods.com/topic/218485-combat-master-mobile-20-jailed-cheats-aimbot-esp-boxes-lines-radar-120-fps-unlock-multihack/
8. kawinkp080-ux/combat-master-overlay: ESP with distance fade and team
   colour separation, radar overlay with enemy heading and last-known spot.
   https://github.com/kawinkp080-ux/combat-master-overlay
9. Combat Master cheats gist (VedanshTyagi19): FOV ring, corner style,
   configurable thickness and configurable curve.
   https://gist.github.com/VedanshTyagi19/399bd82b5b71d0f4a31c7c983e2d9c5e
10. Combat Master ESP VisionX: player ESP, health bar overlay, distance
    indicator and name tag list.
    https://github.com/EduardoAbaD/CombatMaster-ESP-VisionX
11. Belik-75 External Combat Master Cheats: external feature list.
    https://github.com/Belik-75/External-Combat-Master-Cheats
12. GamingOnSteroids Combat Master Internal 1.3: aimbot, triggerbot, ESP,
    radar, crosshair, configs and themes.
    https://gamingonsteroids.com/topic/1222-gos-free-combat-master-internal-13/
13. Levo Cheats Combat Master: player ESP, aimbot with FOV cap, radar minimap
    and stream-proof overlay.
    https://levocheats.com/combat-master-cheats
14. Zadeyo Combat Master cheats guide: box ESP, distance limits, FOV circle,
    smoothing and triggerbot delay settings.
    https://zadeyo.com/blog/combat-master-cheats-esp-aimbot-guide
15. UnknownCheats external cool features thread: what external overlay users
    ask for beyond the basics.
    https://www.unknowncheats.me/forum/rust/597921-external-cool-features.html

## What shipped in 1.62.0

- **Colors page**: a new `colors` page (advanced mode, page 25) sits between
  feel and search and holds three cards at 24 px rows.
- **Box and lines**: the `box and lines` card holds `box color`,
  `snapline color` and `text color` (`enemy`, `white`, `cyan`, `gold`,
  `pink`, saved as `box_color`, `snapline_color` and `text_color` 0..4,
  default 0: 0 keeps the enemy colour). The box lines and fill, the snapline
  and the distance text follow their own tint. The locked target keeps the
  target colour and mates keep the team colour.
- **Marks**: the `marks` card holds `head color` (`head_color`), `radar dot
  color` (`radar_dot_color`) and `offscreen color` (`offscreen_color`). The
  head dot and head ring, the radar dots, radar trail and heading arrow, and
  the offscreen arrows with their distance text follow their own tint.
- **World**: the `world` card holds `trail color` (`trail_color`),
  `compass color` (`compass_color`) and `rgb speed` (10..400 %,
  `rgb_speed`, default 100: scales the rainbow turn of the enemy colour, 100
  keeps the old 6 second cycle). The ESP trail and the compass marks follow
  their own tint.
- **Trigger mark**: the feel page `trigger target` card gains `trigger mark`
  (`trigger_mark`, default off: draws the trigger target in green when the
  trigger sees it, a ring on the aim, head or chest point or the box outline
  in box mode, using the same pick as the trigger).
- **Fixes**: the aim spring now gets the scaled error, so `aim strength` and
  `vertical scale` below 100 no longer make the spring overshoot; a switch
  pause drops the old spring speed, so the new target starts from rest; the
  ESP preview follows the per-element colours.
- **Layout**: the `colors` page uses 24 px rows, so the three cards end at
  246, 378 and 510, all above the status toast. The feel page trigger card
  now has four rows and ends at 534. The rail fits twenty-seven slots at
  16 px steps and `--page` accepts 0..26; search is page 26.
- **Search**: the index adds the nine colors rows, `trigger mark` and the
  aliases `box_color`, `snapline_color`, `text_color`, `head_color`,
  `radar_dot_color`, `offscreen_color`, `trail_color`, `compass_color`,
  `rgb_speed` and `trigger_mark`.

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
