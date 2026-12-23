# Research R85: trigger toggle, trigger jitter and radar fix

Date: 2026-12-22

This round looks at what other external ESP and aim overlays ship for the
triggerbot and the radar, and adds the missing pieces to combat-wraith.

## Sources

1. UnknownCheats - CS2 Cheat Release ESP & Aimbot: triggerbot hold/toggle
   mode selector.
   https://www.unknowncheats.me/forum/counter-strike-2-a/728418-cs2-cheat-release-esp-aimbot.html
2. UnknownCheats - AI Aimbot & Trigger Bot: triggerbot with randomized,
   human-like click and release delays.
   https://www.unknowncheats.me/forum/rainbow-six-siege/685011-ai-aimbot-trigger-bot-outperforms-internal-external-cheats-7.html
3. UnknownCheats - GFusion Closet Cheat feature list: triggerbot cooldown and
   always-on toggle.
   https://www.unknowncheats.me/forum/counter-strike-2-releases/711867-gfusion-closet-cheat-due-rules.html
4. ElitePVPers - WARDOGS DMA: box full, cornered or filled with adjustable
   thickness and corner length, head dot, snap line from bottom, crosshair or
   top.
   https://www.elitepvpers.com/forum/wardogs-trading/5377471-wardogs-dma-radar-triggerbot-esp-aimbot-supported-config-s.html
5. ElitePVPers - Zorvex WarDogs DMA: triggerbot pre-fire delay, burst
   control, switch delay and named profiles.
   https://www.elitepvpers.com/forum/wardogs-trading/5373934-wardogs-dma-cheat-zorvex-solutions-esp-aimbot-playtest-closed-beta.html
6. UnknownCheats - Trent's Tuning RR: toggle mode flips on and off with each
   press, per feature independently.
   https://www.unknowncheats.me/forum/rob-run/782715-trents-tuning-rr-v1-01-undetected-external-read-driver-26.html
7. Lynx Docs: trigger key bind hold, toggle, always or click; delay,
   cooldown, hold and padding timing.
   https://getlynx.cc/docs/
8. Sint COD External: trigger delay, trigger FOV, trigger max distance and
   head circle size.
   https://sintdma.com/product?slug=sint-cod

## What the references share

- **A trigger toggle mode is common.** Players who do not want to hold the
  trigger key can press it once to turn the trigger on and off, the same way
  aim toggle works.
- **Random trigger timing feels less robotic.** A fixed delay between shots
  is easy to spot; a random extra wait per shot is a common legit option.
- **Fine tuning belongs together.** Max step and deadzone are fine tuning
  rows, so they sit on the tuning page next to the other fine tuning rows.
- **A round radar should keep dots inside the circle.** The old square range
  check let a dot in the corner sit outside the round radar.

## What changed

- `src/settings.hpp`: two new settings with limits: `trigger_toggle` (off by
  default) and `trigger_jitter_ms` (0..200).
- `src/config.cpp`: the two keys load with clamps, save, export, import and
  are known to `--settings-check`; presets reset them to defaults.
- `src/aim_curve.hpp`: `triggerWaitMs` adds a random share of the jitter to
  the base delay and clamps the jitter to 0..200 ms.
- `src/radar.hpp`: `radarInRange` checks the round range instead of a square.
- `src/gameplay.cpp`: the trigger step tracks the toggle latch (reset on menu
  open, panic or triggerbot off) and waits the delay plus the jitter.
- `src/render.cpp`: the radar uses `radarInRange`.
- `src/menu.cpp`: the trigger card gains `trigger toggle` and `jitter`; the
  aim card loses `max step` and `deadzone`, which move to the tuning page.
- `tests.cpp` adds the trigger wait and radar range checks and the two
  settings; `src/menu_test.cpp` moves the max step and deadzone checks to the
  tuning page and adds the trigger toggle and jitter checks.
