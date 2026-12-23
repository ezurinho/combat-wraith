# Research R92: trigger cooldown and hit chance, aim overshoot and stickiness, box outline and text outline

Date: 2026-12-23

This round looks at what other external ESP and aim overlays ship for trigger
timing, aim humanization, sticky targets, box readability and text
readability, and adds every missing piece to combat-wraith.

## Sources

1. Project Sombra - Triggerbot: reaction delay, min interval / shot cooldown
   between shots, flick fire style and target rules.
   https://docs.project-sombra.net/features/triggerbot
2. Vape - Triggerbot: extra delay, mouse over delay, hit chance and early hit
   chance, so the click timing is not fixed.
   https://docs.vape.gg/features/modules/combat/Triggerbot
3. Hexui - CS2 Triggerbot: activation keys, configurable delays and
   hitchance.
   https://hexui.com/cheats/cs2/triggerbot/
4. LinusWare features: trigger key or always on, tap or hold, tap cooldown.
   https://www.linusware.org/features
5. Akira - Aim Assist: humanization with overshoot chance and amount, curves,
   speed variation and settle.
   https://docs.akiraghost.com/product-guides/akira-jni/features/combat/aim-assist
6. RECALL External features: stickiness, how far past the FOV radius a target
   you are already on is kept before the assist lets go.
   https://projectrecall.lol/features
7. iOSGods - Combat Master Mobile +20 Jailed Cheats: box outline, outline
   colour, text outline and text size.
   https://iosgods.com/topic/218485-combat-master-mobile-20-jailed-cheats-aimbot-esp-boxes-lines-radar-120-fps-unlock-multihack/
8. UnknownCheats - Combat Master internal cheat: box rounding, ESP flags and
   snap lines.
   https://www.unknowncheats.me/forum/combat-master/586792-combat-master-internal-cheat.html

## What the references share

- **The trigger needs a cooldown and a chance.** A shot cooldown spaces two
  shots so the trigger never fires on every tick, and a hit chance skips a
  share of the ready shots so the timing looks less like a machine.
- **Aim humanization adds an overshoot.** On a big snap the crosshair can
  pass the target by a small share and correct back on the next tick.
- **A sticky target can stay past the FOV edge.** A stickiness percent keeps
  the locked target a little outside the circle instead of dropping it at the
  edge, so the aim does not flick between two enemies.
- **The box outline can be turned off.** A dark outline under the box lines
  keeps the box readable on bright scenery, and some players want the clean
  lines alone.
- **The text can have a full outline.** A dark copy on all four sides keeps
  the distance and health text readable on a bright background.

## What changed

- `src/settings.hpp`: six new settings with limits: `trigger_cooldown_ms`
  (0..1000 ms, default 0), `trigger_chance` (0..100 %, default 100),
  `aim_overshoot` (0..30 %, default 0), `aim_stick_pct` (0..300 %, default
  100), `box_outline` (on) and `text_outline` (off).
- `src/aim_curve.hpp`: `triggerCooldownReady(nowMs, lastShotMs, cooldownMs)`,
  `triggerChanceRoll(chancePct, roll01)`, `aimOvershootFactor(overshootPct,
  errorPx, roll01)` and `stickyFov(fovPx, stickPct)`.
- `src/esp_shape.hpp`: `textOutlineDirs()` returns the four dark copies up,
  down, left and right of a text line.
- `src/targetinfo.hpp`: `pickAimTargetSticky` takes a stick percent and uses
  the wider FOV for the held target only, so a locked target stays a little
  past the FOV edge. 100 keeps the old FOV edge.
- `src/gameplay.cpp`: the aim step takes the overshoot factor on a big snap.
  The trigger waits for the shot cooldown after the last shot and rolls the
  hit chance before it fires.
- `src/render.cpp`: the dark outline under the box lines and the corner ticks
  follow the box outline switch. The distance, health and offscreen text draw
  four dark copies when text outline is on, and the old one-pixel shadow when
  it is off.
- `src/menu.cpp`: the extras page aim card gains `aim overshoot` (0..30 %)
  and the trigger card gains `shot cooldown` (0..1000 ms) and `hit chance`
  (0..100 %). The overlay page box card gains `box outline` and `bar
  thickness` (moved from the tuning page), and the text and fov card gains
  `text outline`. The tuning page aim card gains `aim stick` (0..300 %) and
  the esp card keeps `snapline from` and `health side`. The search page picks
  a row with the up and down keys and Enter opens the picked row. The ESP
  preview follows the box outline and text outline switches.
- `src/config.cpp`: the six keys load with clamps, save, export, import and
  are known to `--settings-check`; presets and `resetSettings` reset them.
- `tests.cpp` adds the cooldown, chance, overshoot, sticky FOV and text
  outline checks and the six settings (clamp, save, load, reset);
  `src/menu_test.cpp` updates the extras, overlay, tuning and search pages
  and adds the arrow key picking checks.
