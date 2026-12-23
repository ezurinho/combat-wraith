# Research R86: box thickness, radar mates and reset settings

Date: 2026-12-22

This round looks at what other external ESP and aim overlays ship for box
drawing, radar teammates and settings management, and adds the missing
pieces to combat-wraith.

## Sources

1. DeepWiki - hzqst/CS2_External Configuration Menu UI: reset to default
   button, trigger mode and radar settings.
   https://deepwiki.com/hzqst/CS2_External/6.3-configuration-menu-ui
2. DeepWiki - hzqst/CS2_External Cheats Menu: create, load, save and delete
   configs plus reset to default.
   https://deepwiki.com/hzqst/CS2_External/7.1-cheats-menu
3. Baam External for CS2 features: radar with enemies and teammates toggled
   separately, circle or square.
   https://baam.solutions/features
4. Kismit CS2 features: named configs and radar top-down dots.
   https://www.kismit.lol/features
5. ElitePVPers - WARDOGS DMA: box full, cornered or filled with adjustable
   thickness and corner length.
   https://www.elitepvpers.com/forum/wardogs-trading/5377471-wardogs-dma-radar-triggerbot-esp-aimbot-supported-config-s.html
6. ElitePVPers - Zorvex WarDogs DMA: box thickness, corner length and head
   dot.
   https://www.elitepvpers.com/forum/wardogs-trading/5373934-wardogs-dma-cheat-zorvex-solutions-esp-aimbot-playtest-closed-beta.html
7. Sint COD External: box thickness, head circle size and health bar side.
   https://sintdma.com/product?slug=sint-cod
8. Hack vs Hack CS2 external: radar show teammates and save / load configs.
   https://hackvshack.net/threads/cs2-external-undetected-multihack-aimbot-triggerbot-esp-norecoil-radar-misc.9666/

## What the references share

- **Box thickness is a common slider.** Players tune the box line width to
  match their screen and resolution.
- **Teammates on the radar are a separate switch.** Some players want the
  team filter on for the ESP but still see where their mates are.
- **A reset to default button is standard.** It clears a bad config in one
  place; a two-click confirm keeps one click from wiping the settings.
- **Settings should survive a crash.** Saving when the menu closes keeps the
  changes without a manual save.

## What changed

- `src/settings.hpp`: two new settings with limits: `box_thickness` (1..4,
  default 2) and `radar_mates` (off by default).
- `src/config.cpp`: the two keys load with clamps, save, export, import and
  are known to `--settings-check`; presets reset them to defaults;
  `resetSettings` restores every default and keeps the view mode.
- `src/esp_shape.hpp`: `boxLineWidth` maps the slider to the line width; 2
  keeps the old 1.6 px line and 2.4 px locked line.
- `src/render.cpp`: the box uses `boxLineWidth`; the radar draws teammates as
  small green dots when `radar_mates` is on; `WinHost::resetSettings` resets
  and saves.
- `src/menu.cpp`: the visuals `elements` card gains `box thickness` and
  `max distance` (the `limits` card merges into it); the radar `world` card
  gains `radar mates`; the info page gains the two-click `reset settings`
  button.
- `src/main.cpp`: closing the menu saves the settings.
- `tests.cpp` adds the box width and reset checks and the two settings;
  `src/menu_test.cpp` adds the box thickness slider, the radar mates row and
  the two-click reset checks.
