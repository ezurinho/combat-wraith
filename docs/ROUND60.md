# Round 60: accent, aim axes, box style, config files and the replay scoreboard

## Sources

- KyTech and Project Cheats Combat Master listings: aim smoothing on both axes, box style choices and per-element colours.
- Brawl Stars / shooter overlay trackers: top-of-screen scoreboards with damage, downs and k/d per side.
- BleachBit and similar desktop tools: one settings file the user can move between machines.

## What shipped in 1.2.49

- `src/accent.hpp` holds six accent palettes. `carbon` is the flat slate default, the old violet value is gone from `theme.hpp` and `menu.cpp`, and `rgb` derives its hue from the clock (the clock returns 0 when Windows animations are off).
- `src/esp_shape.hpp` returns the segments for a full box or four corner brackets; `render.cpp` draws them plus an optional faint fill.
- `aimSmoothY` separates vertical smoothing from horizontal. `applyPreset` copies the preset smoothing into both axes and `detectPreset` treats a mismatch as custom with a named reason.
- `exportSettingsToFile` writes `settings.export.json` beside the exe; `importSettingsFromFile` validates the document, calls the same clamping loader and reports clamped or skipped values. Broken, missing or blockless files are refused with a reason and change nothing.
- The replay gains a **side scoreboard** with hits taken, damage dealt, downs and k/d per side. The trace records health, teams and positions only, with no player ids or attacker ids, so the table is by side and says so in the note. No per-player kill credit is invented.

## Limits

- The overlay was not run against a live Combat Master match on this machine.
- The scoreboard is per side until the trace format records player slots or attacker ids.
