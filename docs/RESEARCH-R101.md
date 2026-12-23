# Research R101: key list panel, profile key, health text style, distance side and radar heading

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for the on-screen key list, profile hotkeys, health text, distance text and
radar heading arrows, and adds every missing piece that fits the read-only
overlay.

## Sources

1. unnamedtech.cc wiki: keybind list and active keybinds list show every
   keybind in use, with a keybinds font setting.
   https://unnamedtech.cc/wiki
2. Lynx docs: an always-on watermark, target HUD, keybinds, radar and
   crosshair, plus smooth X/Y aim.
   https://getlynx.cc/docs
3. Scooby CS2 features: keybind list that shows the active feature keybinds,
   and a radar with names and view cones.
   https://scoobymenu.cc/features-list/cs2-features
4. Baam External features: health bar with its percentage, ghost trail and
   radar.
   https://baam.solutions/features
5. Toshi Hood Warfare 2: health bar and health percentage, radar size, scale
   and blip radius controls, directional compass and compass bar markers.
   https://chestercheats.com/store/product/858-toshi-hood-warfare-2-internal-cheat
6. Tarkov Raven: HUD offset X and Y, hide crosshair when aiming and a
   watermark.
   https://mitamers.com/en/shop/escape-from-tarkov-raven
7. Elysium CM: health percentage, target info panel, free move HUD and
   permanent UAV.
   https://veterancheats.com/store/product/786-elysium-cm-lifetime
8. Project Cheats combatmastervip changelog: health percentage, adjustable
   distance position, visible check, names and armor bar.
   https://projectcheats.com/en/changelogs/combatmastervip
9. combat-master-overlay: radar overlay with enemy heading and last-known
   position, and a config loader with named profiles you can hotkey-swap.
   https://github.com/kawinkp080-ux/combat-master-overlay
10. DragonBurn DeepWiki: a radar type that draws directional arrows for the
    view angle.
    https://deepwiki.com/ByteCorum/DragonBurn/4.2.1-visual-features-(esp-and-radar)
11. UnknownCheats CM Internal thread: target info panel and session match
    stats.
    https://www.unknowncheats.me/forum/combat-master/741894-cm-internal.html
12. Hotkeys reference gist: F2 aimbot master, F6 save profile, Insert reload
    config and Delete panic unload.
    https://gist.github.com/VedanshTyagi19/399bd82b5b71d0f4a31c7c983e2d9c5e
13. Mistfall on elitepvpers: a live key list on the info tab.
    https://www.elitepvpers.com/forum/mistfall/
14. Levo and combatmastercheats guides: general ESP, aimbot and recoil
    feature lists.
    https://combatmastercheats.com/

## What shipped in 1.53.0

- **Key list panel**: a new `key list` switch on the binds page
  (`key_list`, default off). It draws a small dark panel with every bound key
  in a fixed order: menu, aim, trigger, overlay, panic, block, esp, aimbot,
  triggerbot, radar, crosshair and profile. Keys set to 0 are skipped. The
  panel sits below the HUD pill at the top corners and above it at the bottom
  corners, lines up on the right edge for the right corners, and stays on
  screen. With the HUD off it takes the corner spot alone. Pure helper
  `keys::listLines` in `src/keys.hpp`.
- **Profile key**: a new `profile key` chip on the profiles name card
  (`profile_key`, 0..255, default 0). A press loads the next saved profile in
  name order and wraps around; the list starts from the default profile when
  one is set. A short toast names the loaded profile, or says
  `no saved profiles` when the list is empty. Pure helper
  `app::nextProfileName` in `src/config.cpp`. `--settings-check` names the
  profile key and the key check counts it.
- **Health text style**: the health text row becomes a four-cell segment:
  `off`, `num`, `%` and `both` (`health_style` 0..2: number, percent, or
  number with percent in brackets). Pure helper `esp::healthLabel` in
  `src/esp_shape.hpp`.
- **Distance side**: the distance row becomes a three-cell segment:
  `off`, `bottom` and `top` (`distance_side` 0..1). `top` puts the distance
  text above the box; with health text on top it stacks above the health
  text. Pure helper `esp::distanceTextY` in `src/esp_shape.hpp`.
- **Radar heading**: a new `radar heading` switch on the layout radar spot
  card (`radar_heading`, default off). Every enemy radar dot gets a small
  arrow that points where the enemy moves, built from the last body spot and
  smoothed a little so a standing enemy keeps its last arrow. Pure helper
  `wraith::radarHeading` and `wraith::RadarArrow` in `src/radar.hpp`.

## Skipped this round

- Enemy names, armor bar, bot flag, visibility check, spawn protection, 3D
  box and weapon text: the offsets file has no read fields for them and the
  overlay stays read-only against that schema.
- Enemy view cones on the radar: there is no enemy yaw read; the heading
  arrows use body movement instead.
- HUD offset and free move HUD, hide crosshair when aiming: the layout page
  has no room left above the toast this round; the radar already has offset
  sliders.
- Compass bar: needs yaw plus bearings on screen; the radar heading arrows
  cover the move direction in a small space.
- Session K/D/Score stats: no read fields for match stats in the offsets
  schema.
- FOV scale with scope and 120 fps option: no scope read; 120 fps would raise
  CPU use, and the rule is to keep CPU low.
