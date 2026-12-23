# Research R102: screen page, stream proof, hold menu key, hide crosshair while aiming and radar health

Date: 2026-12-23

This round looks at what Combat Master cheats and other external overlays ship
for screen capture safety, menu key behavior, hiding the crosshair while
aiming, radar health marks and key list feedback, and adds every missing piece
that fits the read-only overlay.

## Sources

1. Vitality CS2: keybind list, streamproof mode that hides the overlay from
   capture, radar player icon choices (dot, arrow, classic) and radar range
   and zoom.
   https://vitalitycheats.com/cs2
2. Kismit features: stream-proof option that excludes the overlay from
   capture so Discord and OBS do not show the menu or ESP, plus named configs
   and per-module keybinds.
   https://www.kismit.lol/features
3. Eternal 2: configs with rename and refresh, menu key with toggle or hold
   keybinds, stream proof, watermark and overlay FPS limit.
   https://eternal-cheats.com/
4. Reroved CS2 menu: keybinds, a panic key that hides every overlay, and a
   stream-safe menu hidden from broadcast capture tools.
   https://reroved.com/cs2/
5. Lethality CS2: in-game radar with names, health and view lines, hit
   markers, HUD and stream-proof toggle.
   https://lethality.io/cs2-cheats-features/
6. GriefBot: a keybind list that shows every bound key on screen and lights a
   row while it is active.
   https://griefbot.net/
7. Tarkov Raven: hide crosshair when aiming, HUD offset X and Y, and a
   watermark.
   https://mitamers.com/en/shop/escape-from-tarkov-raven
8. CHEATERMAD Combat Master free hack: only show FOV circle when aiming, box
   rounding, skeleton ESP and keybind list.
   https://cheatermad.com/combat-master-free-hack/
9. kawinkp080-ux/combat-master-overlay: radar overlay with enemy heading,
   config loader with named profiles, and stream-proof mode that hides the
   overlay from OBS and Discord capture hooks.
   https://github.com/kawinkp080-ux/combat-master-overlay
10. combatmastercheats.com: stream proof overlay mode in the misc tab hides
    ESP and menus from OBS, Streamlabs and similar capture tools.
    https://combatmastercheats.com/
11. Zadeyo Combat Master cheats guide: stream-proof mode to hide the menu and
    ESP from OBS and capture cards.
    https://zadeyo.com/blog/combat-master-cheats-esp-aimbot-guide
12. Scooby menu guide: every keybind has an activation mode: hold, toggle or
    always, and delete clears the binding.
    https://scoobymenu.cc/guides/megabonk/menu-settings/
13. AJ private Combat Master cheat: radar size and zoom, dot size, keybinds,
    panic key and custom colours.
    https://infocheats.net/threads/aj-private-cheat-for-combat-master-aim-esp-radar.6812/
14. Levo and combatmastercheats guides: general ESP, aimbot and recoil feature
    lists.
    https://combatmastercheats.com/

## What shipped in 1.54.0

- **Screen page**: a new `screen` page (advanced mode, page 19) sits between
  layout and search and holds four cards. Search moves to page 20; the rail
  fits twenty-one slots at 22 px steps and `--page` accepts 0..20.
- **Stream proof**: a `stream proof` switch on the capture card
  (`stream_proof`, default on). It calls `SetWindowDisplayAffinity` with
  `WDA_EXCLUDEFROMCAPTURE` so OBS, Discord and screenshots do not show the
  overlay; off switches the window back to `WDA_NONE` so capture tools can see
  it again. `--capturable` still wins at start. Pure helper
  `wraith::displayAffinityValue` in `src/hud.hpp`; `Overlay::setCaptureSafe`
  in `src/overlay.hpp`.
- **Hold menu key**: a `hold menu key` switch on the menu card (`menu_hold`,
  default off). On keeps the menu open only while the menu key is down and
  closes it on release; a menu closed by escape or panic stays closed until
  the key goes up. Pure helper `wraith::menuNext` in `src/hud.hpp`.
- **Hide crosshair while aiming**: a `hide crosshair` switch on the aim view
  card (`crosshair_aim_hide`, default off) hides the custom crosshair while
  the aim key is held. Pure helper `xhair::hiddenWhileAiming` in
  `src/xhair.hpp`.
- **Radar health**: a `radar health` switch on the radar marks card
  (`radar_health`, default off). Each enemy radar dot gets a thin ring whose
  arc length follows the enemy health and whose colour follows the health
  colour setting. Pure helper `wraith::radarHealthFrac` in `src/radar.hpp`.
- **Fixes and UX**: the binds page now lists the `profile` key from 1.53 and
  keeps the replay hint in the card title, so both cards still end above the
  toast. The key list panel lights a row while its feature or key is on
  (`keys::listLines` reports active flags). The ESP preview now draws the
  health text with the chosen style and stacks the distance over it like the
  overlay does.

## Skipped this round

- Skeleton ESP, names, weapon tags and visibility checks: the offsets file
  has no read fields for them.
- Per-key hold/toggle/always modes on every feature key: the global hold
  switch covers the common case this round.
- Radar player icon styles and click-to-rename configs: no room in the cards
  used this round; the layout page and profiles list stay as they are.
- Capture-safe single key for one screenshot: the stream proof switch can be
  toggled from the menu and the CLI flag still covers tests.
