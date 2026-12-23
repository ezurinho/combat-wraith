# Research R104: radar distance rings, radar sweep and target HUD

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for radar range reference, radar motion and target readouts near the crosshair,
and adds every missing piece that fits the read-only overlay.

## Sources

1. ESHUB Cheat Feature Wiki: Radar Distance Rings draws concentric reference
   circles around the radar centre so you can judge range; also aim path, aim
   smoothing profiles, adaptive aim FOV and aim weapon profiles.
   https://eshubcheats.com/wiki/
2. Lynx Docs: radar `Sweep + Sweep Speed` rotating line, target HUD, keybind
   modes (hold, toggle, always, click) and named configs.
   https://getlynx.cc/docs/
3. Wardogs External (Elys): Distance Rings as range reference rings on the
   radar, automatic radar scaling and rotate with view.
   https://elys.win/products/wardogs-public-external
4. ExeEdge Rust External: radar range rings and bearings, size, range and
   markers, view cones, facing arrows and rotating map labels.
   https://exeedge.cx/cheats/rust/external
5. ExeEdge Apex External: radar range rings, bearing markers, player arrows,
   view cones, player labels, distances and health on radar.
   https://exeedge.cx/cheats/apex/external
6. Anchor Cheats Wardogs Feature Guide: radar controls for markers, background
   and range, distance visualizer and automatic distance scaling.
   https://anchorcheats.com/wardogs-cheats-guide
7. Eternal 2: HUD with target info, humanized aim, out-of-FOV arrows, radar,
   custom crosshair and watermark.
   https://eternal-cheats.com/
8. Kismit features: named configs, stream-proof, per-module keybinds, recoil
   control and sniper crosshair.
   https://www.kismit.lol/features
9. Project Cheats Combat Master VIP: ESP boxes, skeleton, name, bot ID,
   distance, health and armor bars, and an interactive preview.
   https://www.projectcheats.com/en/store/combatmastervip
10. Veterancheats Elysium CM: aimbot, FOV circle, smoothing X and Y, human aim
    path, bone selection, 2D radar and proximity threat alert.
    https://veterancheats.com/store/product/786-elysium-cm-lifetime/
11. Combat Master Cheats features: ESP, aimbot, no recoil and a radar minimap
    with adjustable range.
    https://combatmastercheats.com/features/
12. CHEATERMAD Combat Master free hack: box ESP, health bar, radar range slider
    and keybind list.
    https://cheatermad.com/combat-master-free-hack/
13. KyTech Combat Master cheats: FOV, independent X and Y smoothing and team
    checks.
    https://kytech.cloud/product/cm
14. UnknownCheats humanized aimbot thread: small random jitter to simulate
    human movement.
    https://www.unknowncheats.me/forum/counter-strike-2-a/717685-humanized-aimbot.html
15. Cherry Hacks best aimbot settings guide: smoothing and humanization.
    https://cherryhacks.ru/en/blog/best-aimbot-settings-guide/
16. kawinkp080-ux/combat-master-overlay: radar heading, config loader and
    stream-proof mode.
    https://github.com/kawinkp080-ux/combat-master-overlay
17. Read1dno/vesta: radar players with view direction and health, keybind list
    and watermark.
    https://github.com/Read1dno/vesta
18. Baam External: radar circle or square, size and range, names, drag radar
    and pulse.
    https://baam.solutions/features

## What shipped in 1.56.0

- **Radar distance rings**: the screen page `radar marks` card gains a
  `radar rings` row (`radar_rings`, default off). Two rings sit at one third
  and two thirds of the radar range, drawn as circles on a round radar and
  square outlines on a square radar, with a short label in meters (`40 m` and
  `80 m` for a 120 m range) on a dark pill at the top-right diagonal. Pure
  helpers `wraith::radarRingDistance` and `wraith::radarRingLabel` in
  `src/radar.hpp`; the drawing in `drawRadar` in `src/render.cpp`.
- **Radar sweep**: the same card gains a `radar sweep` row (`radar_sweep`,
  default off). A teal line turns around the radar centre once every four
  seconds with four fading tail lines behind it. Pure helper
  `wraith::radarSweepAngle` in `src/radar.hpp`.
- **Target HUD**: the misc page `aim marks` card gains a `target hud` row
  (`target_hud`, default off). A small dark pill near the crosshair shows the
  locked aim target when there is one, else the closest target, with distance
  and health (`target 12 m  hp 87%`, or `target 12 m  hp ?` when health is not
  readable). The pill sits below-right of the crosshair and flips side near
  the screen edge; it hides when there is no target. Pure helper
  `wraith::targetHudText` in `src/targetinfo.hpp`; `drawTargetHud` in
  `src/render.cpp` called from the main loop.
- **Layout**: the screen page `radar marks` card now holds four rows at 24 px
  with the hint `health, icon, rings, sweep` and ends at 591. The misc page
  uses 26 px rows, so the trigger card ends at 278, the aim marks card at 468
  and the team card at 580, all above the toast.
- **Search**: the index adds `radar rings` and `radar sweep` (page 19) and
  `target hud` (page 16); the aliases `radar_rings`, `radar_sweep` and
  `target_hud` find them.

## Skipped this round

- Skeleton ESP, names, weapon tags and visibility checks: the offsets file
  has no read fields for them.
- Hit markers and damage numbers: the overlay reads no hit events.
- Spectator list and sound pings: the offsets file has no read fields.
- Cloud configs and share codes: the app has no server.
- Per-weapon profiles: the overlay reads no weapon data.
- Radar drag and scroll resize: the overlay has no mouse cursor over the
  radar.
- Aim path trail: the aim page is full this round; the target HUD covers the
  near-crosshair readout.
