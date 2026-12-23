# Research R84: aim offset, smooth variation and head dot

Date: 2026-12-22

This round looks at what other external ESP and aim overlays ship for aim
feel and head markers, and adds the missing pieces to combat-wraith. It also
fixes the health number when the health bar is off and moves the world rows
to the radar page.

## Sources

1. UnknownCheats - GFusion Closet Cheat feature list: downward aim offset,
   smooth base and variation, head ESP circles.
   https://www.unknowncheats.me/forum/counter-strike-2-releases/711867-gfusion-closet-cheat-due-rules.html
2. UnknownCheats - GHax feature list: smooth variation, random smoothing and
   head circles.
3. UnknownCheats - xhook external: humanisation with reaction time and
   randomised aim paths.
4. ElitePVPers - external aimbot threads: Y offset (up / down) and smooth
   variation sliders.
5. GitHub CS2 external overlays: head dot / head circle ESP and health text
   that draws without the health bar.
6. GitHub aim humanization code: per-tick smoothing variation and small
   random rolls so the aim path is not a straight line.

## What the references share

- **A vertical aim offset is a common slider.** Players use it to aim a
  little above or below the chosen point, for example the neck instead of
  the head. Positive values aim lower, negative values aim higher.
- **Smooth variation makes the aim path less robotic.** Instead of one fixed
  smoothing value, the value moves up or down a little each tick, so the
  path is not a perfect line. 0 keeps the old fixed smoothing.
- **A head dot is a small, cheap visual.** A dot on every enemy head reads
  faster than a full box when the screen is busy, and the locked target
  keeps its gold ring.
- **Health text should not depend on the health bar.** Some players want
  the number alone, without the bar next to the box.
- **World options belong together.** The FOV circle, FOV-only-while-aiming
  and north-up radar are all world options, so they sit on the radar page.

## What changed

- `src/settings.hpp`: three new settings with limits: `aim_offset_y`
  (-40..40), `aim_smooth_var` (0..50), `head_dot` (off by default).
- `src/config.cpp`: the three keys load with clamps, save, export, import
  and are known to `--settings-check`; presets reset them to defaults.
- `src/aim_curve.hpp`: `aimOffsetError` adds the offset to the vertical
  error; `aimSmoothWithVariation` moves the smoothing value up or down by
  the chosen share and never drops below 1.
- `src/gameplay.cpp`: the aim step applies the offset and the smooth
  variation with a small fixed random roll per tick.
- `src/render.cpp`: the head dot draws on every enemy head; the health
  number draws even when the health bar is off.
- `src/menu.cpp`: the tuning page gains `aim offset`, `smooth variation`
  and `head dot`; the radar page `world` card gains `fov only aim` and
  `radar north up`.
- `tests.cpp` adds the aim offset and smooth variation checks and the three
  settings; `src/menu_test.cpp` updates the tuning page checks and moves the
  world row checks to the radar page.

## Update helper fix

The first 1.36.0 release run failed in `combat-wraith-update-test`: the
rollback helper stopped after `apply failed` and left the staging folder
behind. The cause was a file lock race. The test polls `update.log` with a
plain `std::ifstream` handle, and PowerShell `Add-Content` opens the log with
`FileShare.Read` only, so an append that lands while the test is reading
fails with "used by another process". The helper runs with
`$ErrorActionPreference = 'Stop'`, so that log error killed the script in the
middle of the rollback.

The fix has two parts:

- `src/update_apply.hpp`: `Write-Log` retries the append five times and never
  throws; the rollback retries the old exe restore and the staging cleanup
  (`Remove-Stage`); a failed failed-record write or restart start no longer
  stops the rollback.
- `src/update_test.cpp`: `readBytes` opens the file with
  `FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE`, so polling the log
  never blocks the helper; the script checks cover the retries and the wait
  timeouts are 30 seconds.
