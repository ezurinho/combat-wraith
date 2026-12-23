# Research R103: profile rename and duplicate, radar icon styles and compass bar

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for config management, radar icon choices and compass bars, and adds every
missing piece that fits the read-only overlay.

## Sources

1. Arma Reforger cheat menu misc: create config, load config, rename config
   and delete config.
   https://armacheats.net/features/misc/
2. Eternal 2: configs load, save, delete, rename, refresh and set default;
   menu key toggle or hold; stream proof; watermark and overlay FPS.
   https://eternal-cheats.com/
3. RECALL: saved profiles load, duplicate, rename and delete, plus cloud
   configs and import/export.
   https://projectrecall.lol/features
4. Scooby menu guide: create, save, load, rename and pick a default profile;
   keybind activation mode hold, toggle or always; delete clears a binding.
   https://scoobymenu.cc/guides/megabonk/menu-settings/
5. Vitality CS2: keybind list, streamproof, radar player icon choices (dot,
   arrow, classic), radar range and zoom, background opacity and team/enemy
   colours.
   https://vitalitycheats.com/cs2
6. Sensory CS2: active hotkeys, config manager, monitor selection, VSync, FPS
   limit and radar player direction markers.
   https://sensory.ac/product/cs2-sensory
7. GriefBot: radar intel layers, off-screen arrows, keybind list rows that
   light while active and a config shelf.
   https://griefbot.net/
8. Visor Valorant: aim target ring, offscreen arrows, radar size, per-element
   colours and save/load configs.
   https://cheatsvault.com/valorant-visor/
9. Read1dno/vesta: radar players with view direction and health, Always/Hold/
   Toggle activation, movable watermark, spectator list, keybind list, event
   log and DPI scaling.
   https://github.com/Read1dno/vesta
10. Kismit features: per-module keybinds, stream-proof mode and named configs.
    https://www.kismit.lol/features
11. Baam External: radar circle or square, size and range, names, drag radar
    in game and scroll to resize.
    https://baam.solutions/features
12. yyagix/cs2-external-cheat-2026: custom radar panel, offscreen arrows,
    streamproof, themes, cloud config codes and panic exit.
    https://github.com/yyagix/cs2-external-cheat-2026
13. Toshi Hood Warfare 2: directional compass and a compass bar with player
    and team markers.
    https://chestercheats.com/store/product/858-toshi-hood-warfare-2-internal-cheat
14. CHEATERMAD Combat Master free hack: FOV circle only while aiming, box
    rounding, skeleton ESP and keybind list.
    https://cheatermad.com/combat-master-free-hack/
15. kawinkp080-ux/combat-master-overlay: radar heading, sound-ping decay,
    config loader with named profiles and stream-proof mode.
    https://github.com/kawinkp080-ux/combat-master-overlay
16. Warzone keybinds guide: toggles vs hold keys, and binds saved in a named
    config.
    https://callofdutycheats.net/forum/warzone-cheat-keybinds-explained
17. Arctic Cheats config glossary: a config stores aimbot, ESP, colours and
    keybinds.
    https://arcticcheats.wtf/glossary/config
18. redENGINE changelog: bind two things to the same key and delete a keybind
    with escape.
    https://redengine-docs.instant-modz.com/premium-menu/nexus-menu/changelog
19. MalumMenu issue: search menu and favorites.
    https://github.com/scp222thj/MalumMenu/issues/713
20. WeMod thread: save cheat selection per game.
    https://community.wemod.com/t/save-cheat-selection-per-game/169205

## What shipped in 1.55.0

- **Profile rename**: the profiles page name card gains a fourth row with a
  `rename` button. Click a profile name in the saved list to pick it and copy
  the name into the field, edit the field, then press `rename`. The status
  reports `renamed <old> to <new>` or one of `pick a profile first`, `type a
  profile name first`, `type a new name` and `name already used`. A rename
  moves the default profile to the new name. Helpers
  `app::renameProfile` in `src/config.cpp`;
  `menu::Host::renameProfile`.
- **Profile duplicate**: the same row holds a `duplicate` button. It copies
  the picked profile under the typed name, keeps the source and keeps the
  default as it was. Helpers `app::duplicateProfile` in `src/config.cpp`;
  `menu::Host::duplicateProfile`. The list rows are 33 px high, so six rows
  and the note still end at 592, above the toast, under the taller name card.
- **Radar icon styles**: the screen page `radar marks` card gains a second
  row, `radar icon`, a three-cell segment `dot`, `arrow` and `ring`
  (`radar_icon` 0..2, default 0). The arrow icon points along the radar
  heading when known and up when not; the extra heading arrow is skipped for
  the arrow style; the health ring works with every style. Pure helpers
  `wraith::radarIconKind` and `wraith::radarIconDir` in `src/radar.hpp`;
  the icon drawing in `drawRadar` in `src/render.cpp`.
- **Compass bar**: the hud page gains a `compass` row (row 9, `compass`,
  default off). Rows are 24 px high, so the card ends at 414 and the preview
  stays 170 px tall and ends at 592. The bar is a 360 px strip at the top
  centre with 15 degree ticks, the eight main labels `N` through `NW` and a
  centre tick. A mark sits on the strip for every enemy the ESP shows, placed
  by bearing from the local player and coloured like the ESP; it moves the
  strip down 30 px when the watermark takes the top spot. Pure helpers
  `wraith::compassNormalize`, `wraith::compassOffset`, `wraith::compassX`,
  `wraith::compassBearing` and `wraith::compassCardinal` in
  `src/compass.hpp`; `drawCompass` in `src/render.cpp`.
- **Search**: the index adds `compass` (page 15), `radar icon` (page 19) and
  the profile buttons `rename` and `duplicate` (page 10); the aliases
  `radar_icon` and `compass` find them.
- **Fixes and UX**: the hud page rows are 24 px so the new compass row fits
  above the preview; the profile list uses 33 px rows and the name card keeps
  its field, save buttons and key chip in the same spots; leaving the
  profiles page clears the picked row.

## Skipped this round

- Per-key hold/toggle/always modes on every feature key: the global hold
  switch still covers the common case.
- Skeleton ESP, names, weapon tags and visibility checks: the offsets file
  has no read fields for them.
- Radar drag and scroll resize: the overlay has no mouse cursor over the
  radar.
- Cloud configs and share codes: the app has no server.
- Spectator list and sound pings: the offsets file has no read fields.
- Per-game profile selection: the app targets one game.
