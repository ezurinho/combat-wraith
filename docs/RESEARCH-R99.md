# Research R99: clipboard config share, hold feature keys, quick save and copy report

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for sharing configs, saving profiles and key modes, and adds every missing
piece that fits the read-only overlay.

## Sources

1. Elysium CM - Veterancheats: the menu and config list names config profiles,
   save and load config, export to clipboard, import from clipboard, colour and
   theme customisation, in-menu search and the five feature toggle hotkeys.
   https://veterancheats.com/store/product/786-elysium-cm-lifetime/
2. Ketamine Rust External - CoreLabs: config slots, load config on start,
   share config (clipboard import and export), config presets and menu search.
   https://corelabs.ac/product/ketamine-rust-external
3. ROB RUN Cheat Menu - DisconnectCheats: clipboard config export and import.
   https://disconnectcheats.com/blogs/rob-run-cheat-menu/
4. DBD Intel - Cheat Menu and Config Options: save and share configs, menu key,
   unload key, theme, DPI scale and watermark.
   https://dbdhack.com/blog/cheat-menu-config/
5. Fortnite Internal - Modding Central: config system with copy config to
   clipboard and paste config from clipboard.
   https://moddingcentral.net/store/product/1210-fortnite-internal/
6. Baam External for CS2: feature list with save to clipboard and a live
   preview in the menu.
   https://baam.solutions/features
7. Eternal 2 - external CS2 cheat: toggle or hold on every keybind, right-click
   a keybind to switch between toggle and hold.
   https://eternal-cheats.com/
8. unnamedtech Cheat Wiki: aim keybind hold, toggle or always.
   https://unnamedtech.cc/wiki
9. Combat Master cheats gist (VedanshTyagi19): hotkey table with F4 aim key
   (hold), F6 save profile (overwrites current slot) and F7 screenshot-safe.
   https://gist.github.com/VedanshTyagi19/399bd82b5b71d0f4a31c7c983e2d9c5e
10. privatesolution Apex: quick save button, watermark and cloud configs.
    https://privatesolution.org/apex-cheats/
11. Kazo FiveM Internal: radar self marker and facing direction, radar
    crosshair and grid, marker size and facing colours.
    https://kazo-cheats.com/products/internal
12. Jupiter CS2 feature list: dormant ESP, head dot radius, snaplines and
    per-weapon profiles.
    https://jupitercheats.com/docs/features-cs2

## What the references share

- **Configs travel as text.** Elysium CM, Ketamine, ROB RUN, DBD Intel, the
  Fortnite internal and Baam all list clipboard export and import. combat-wraith
  only wrote `settings.export.json` beside the exe, so sharing a config meant
  finding and sending a file. The config page now has `copy config` and
  `paste config` buttons next to export and import.
- **One click saves the active profile.** privatesolution lists a quick save
  button and the Combat Master gist lists F6 save profile that overwrites the
  current slot. combat-wraith had a typed save and a default profile star, but
  no one-click save into the default profile. The profiles page now has
  `quick save`.
- **Every keybind can hold or toggle.** Eternal 2 and unnamedtech list hold and
  toggle on every keybind. combat-wraith had hold and toggle for the aim and
  trigger keys, but the five feature keys only flipped on a press. The hotkeys
  page now has a `key mode` card with `hold feature keys`.
- **Support needs the process state as text.** The info page already shows the
  pid, module, base, static block, local player, players, camera, aim target and
  patches. A `copy report` button copies that short block for a bug report.

## What this round adds (1.51.0)

- New setting: `feature_keys_hold` (bool, default false).
- Config page: `copy config` and `paste config` buttons in the appearance card
  (advanced mode). The note row is replaced by the two buttons and the card
  hint reads `copy and paste share text`. `app::exportSettingsText` and
  `app::importSettingsText` in `src/config.cpp` share one import path with the
  file buttons; the Win32 clipboard code in `src/render.cpp` opens no window and
  retries a busy clipboard five times. `menu::Host::copyConfig`, `pasteConfig`
  and `copyText` carry the actions.
- Hotkeys page: a second card `key mode` holds `hold feature keys` and the note
  `hold keeps a switch on while the key is down`. The feature keys card now
  uses the key cap icon instead of the search icon. `wraith::featureKeyNext` in
  `src/aim_curve.hpp` picks toggle or hold; the main loop uses it.
- Profiles page: a third button `quick save` writes the current sliders into
  the default profile. With no default profile the status says
  `star a profile first`. The list note reads `the star loads at start; quick
  save writes it`.
- Info page: a `copy report` button copies the version, pid, module, base,
  static block, local player, aim target, players, camera and patches to the
  clipboard. The note reads `version and process state`.
- Search index: `hold feature keys`, `copy config`, `paste config`,
  `quick save` and `copy report`; the alias `feature_keys_hold` finds
  `hold feature keys`.
- New tests for the key mode helper, the text export and import round trip, the
  empty, bad, missing block, clamp and skip cases, the new setting, the quick
  save overwrite, the config copy and paste buttons, the key mode card, the
  quick save button, the copy report button and the new search rows.

## What this round skips and why

- **Arrow radius, radar crosshair, radar facing size and menu scale** need a
  free row on the esp, radar or config page. Every card already ends above the
  status toast, so they wait for a layout change or a new page.
- **Skeleton, names, armor, weapon, visible check, sound ESP, chams, unlock all
  and movement or weapon patches** need data or game writes that the read-only
  overlay does not do.
