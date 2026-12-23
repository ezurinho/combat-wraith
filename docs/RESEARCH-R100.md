# Research R100: watermark, layout page, key check and reload

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for the on-screen brand line, radar placement, off-screen arrow rings, menu
size, overlay frame limit, key conflicts and config reload, and adds every
missing piece that fits the read-only overlay.

## Sources

1. Obsidian Cheats features: radar in any corner, FPS counter, clock and
   watermark, profiles that save, switch and share, a key for every feature,
   auto-save on close and a panic key that hides everything.
   https://obsidian-cheats.com/features
2. Reroved CS2 menu: radar Position X and Position Y, HUD info rows for the
   watermark, time, date and FPS, and keybinds where a click picks a key.
   https://reroved.com/cs2/
3. GriefBot: a keybinds page lists every bound key with its mode, marks a key
   that two switched-on features share, and lets a click change it or a
   right-click clear it.
   https://griefbot.net/
4. Eternal 2: configs with load, save, delete, rename, refresh and set as
   default, overlay FPS limit, stream proof and a watermark.
   https://eternal-cheats.com/
5. Kismit features: stream-proof overlay, named configs and per-module
   keybinds with a menu and a detach key.
   https://www.kismit.lol/features
6. RECALL features: radar X and Y position, radar direction arrows and
   visibility colours.
   https://projectrecall.lol/features
7. Surch Cheats - Rob Run out of FOV arrows: arrow radius sets how far from
   the centre of the screen the arrows sit.
   https://surchcheats.com/cheats-rob-run/out-of-fov-arrows
8. Akira HUD docs: arrow radius is the distance from the screen centre where
   the off-screen arrows are placed.
   https://docs.akiraghost.com/product-guides/akira-jni/features/visuals/hud
9. Aegis LITE PUBG: an off-screen arrow radius slider that pushes the arrow
   ring out from the centre.
   https://procheat.pro/en/pubg-cheats/pubg-aegis-lite-cheat
10. ESHUB cheat feature wiki: Off-Screen Arrow Layout and Radar Direction
    Markers definitions.
    https://eshubcheats.com/wiki/
11. LaviCheats Deadlock Delta: radar styles, freely reposition the radar,
    extra stats and HUD with an FPS counter, a watermark and a keybind list.
    https://lavicheats.com/forums/topic/26230-deadlock-delta/
12. Elysium CM - Veterancheats: player ESP and info filters with an arrow
    radius option.
    https://veterancheats.com/store/product/786-elysium-cm-lifetime/
13. Lynx docs: watermark HUD with brand, game, FPS and clock, keybind list HUD
    and panic mode.
    https://getlynx.cc/docs/
14. systemcheats forum feature list: Draw FPS, Draw Time and Draw Watermark.
    https://www.systemcheats.net/forum/showthread.php/553868-Premium-package-only-cheats-list
15. aeonix CS2 menu config: WaterMark plus watermark cheat, fps and time
    switches.
    https://github.com/fr0go1/aeonix-cs2/blob/master/CS2_External/MenuConfig.hpp
16. Kazo FiveM Internal: radar crosshair and grid lines.
    https://kazo-cheats.com/products/internal

## What the references share

- **A watermark names the build on screen.** Obsidian, Reroved, Eternal 2,
  Kismit, Lynx, systemcheats, aeonix and LaviCheats all list a small brand
  line, and most let the user pick whether the FPS and the local time show.
  combat-wraith had no brand line outside the HUD pill. The new `layout` page
  adds `watermark`, `watermark fps`, `watermark clock` and `watermark spot`.
- **The radar can sit anywhere.** Reroved lists Position X and Position Y,
  RECALL lists Radar X and Radar Y, and LaviCheats says "freely reposition the
  radar". combat-wraith only had four corners. The new `radar offset x` and
  `radar offset y` sliders nudge the radar away from its corner and stop at
  the screen edge, and `radar crosshair` draws the cross lines and the centre
  dot from Kazo.
- **Off-screen arrows can sit on a ring near the crosshair.** Surch, Akira,
  Aegis, ESHUB and Elysium all list an arrow radius. The new `arrow radius`
  slider puts the marker on a ring around the screen centre; 0 keeps the old
  screen edge.
- **The menu and overlay should scale to the machine.** Eternal 2 lists DPI
  scaling and an overlay FPS limit. The new `menu scale` slider zooms the
  whole panel from 80 to 140 percent and a small window still wins, and
  `overlay fps` picks 30 or 60 frames per second for the read-back loop.
- **A key used by two actions should be visible in the menu.** GriefBot marks
  a key that two switched-on features share. combat-wraith only printed a
  clash in `--settings-check`. The hotkeys page gains a `key check` card that
  names each shared pair and its key, and delete clears the waiting chip to
  none, so the "0 means no key" note is reachable from the menu.
- **A fresh file should load without a restart.** Eternal 2 lists config
  refresh. The config page gains a third button, `reload config`, that reads
  settings.json again and reports the same clamp and skip counts.

## What this round adds (1.52.0)

- New settings: `watermark` (default off), `watermark_fps` (default on),
  `watermark_clock` (default on), `watermark_spot` (0 top, 1 bottom, default
  0), `radar_offset_x` (-400..400 px), `radar_offset_y` (-300..300 px),
  `radar_cross` (default off), `arrow_radius` (0..600 px, 0 keeps the edge),
  `menu_scale` (80..140 %, default 100) and `overlay_fps` (30 or 60, default
  60).
- New page `layout` (advanced mode, page 18) with three cards: `watermark`
  (watermark, watermark fps, watermark clock, watermark spot), `radar spot`
  (radar offset x, radar offset y, radar crosshair) and `screen` (arrow
  radius, menu scale, overlay fps). The search page moves to page 19.
- `drawWatermark` in `src/render.cpp` draws a small pill with the name,
  version and the optional fps and local time at the top or bottom centre.
  Pure helpers `wraith::watermarkText`, `wraith::watermarkOrigin` and
  `wraith::overlayFrameMs` in `src/hud.hpp`.
- `wraith::radarCenter` in `src/radar.hpp` takes the offsets and clamps the
  centre to the screen; `drawRadar` draws the crosshair lines and centre dot.
- `wraith::edgeMarker` in `src/offscreen.hpp` takes a radius and places the
  marker on a ring around the centre, still inside the inset.
- `menu::fitFor` in `src/menu.cpp` takes the menu scale; the overlay and the
  shot renderer pass `menu_scale`. `src/overlay.hpp` sleeps for the interval
  from `wraith::overlayFrameMs`.
- Hotkeys page: a `key check` card lists up to two shared key pairs, or
  `shared keys none` with the note `every key is used once`. `keys::captureAction`
  in `src/keys.cpp` cancels on escape, clears on delete and takes any other
  key; the feature keys note reads `press a key; delete clears; 0 means no key`.
- Config page: `copy config`, `paste config` and `reload config` share the
  last row as three 112 px buttons and the card hint reads `copy, paste and
  reload`. `app::reloadSettingsFromFile` in `src/config.cpp` and
  `menu::Host::reloadConfig`.
- Search index: `watermark`, `watermark fps`, `watermark clock`,
  `watermark spot`, `radar offset x`, `radar offset y`, `radar crosshair`,
  `arrow radius`, `menu scale`, `overlay fps`, `shared keys` and
  `reload config`; the alias `radar_cross` finds `radar crosshair`.
- Tests for the watermark text and spots, the overlay frame interval, the
  radar offsets and clamps, the arrow ring and its edge clamp, the ten
  settings (clamp, save, load, reset), the reload cases, the key capture
  action, the layout page rows and clicks, the key check card, the reload
  button, the menu scale fit and the new search rows.

## What this round skips and why

- **Radar direction arrows, visibility colours and radar names** need the
  enemy yaw and a line-of-sight check, which the current offsets file does
  not carry. They wait for a new offsets schema.
- **Skeleton, names, armor, weapon, visible check, sound ESP, chams, unlock
  all and movement or weapon patches** need data or game writes that the
  read-only overlay does not do.
- **Menu open and close animation** needs a timed window fade and the UI style
  keeps the flat, instant panel.
- **120 fps overlay option** doubles the read-back copy on every frame, which
  goes against the low CPU rule; the 30 fps option covers weak machines.
