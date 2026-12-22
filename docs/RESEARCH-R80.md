# Research R80: panic hide, aim max step and deadzone

Date: 2026-12-22

This round adds two features a player reaches for in a match: one key that
clears the screen and stops aim and trigger, and two aim limits that keep the
move smooth. It also fixes small rough edges found in the code.

## Sources

1. SickoMenu hotkeys and controls (DeepWiki) - Panic Mode hides every overlay
   and disables active features at once; the key is rebindable.
   https://deepwiki.com/g0aty/SickoMenu/2.3-hotkeys-and-controls
2. ePOE - Toggle overlay and Panic Hide: one hotkey hides every window and
   the next press brings them all back.
   https://epoe.io/blog/epoe-feature-toggle-overlay
3. Eli6Overlay - a panic key hides the overlay at once.
   https://github.com/EliseyRotar/Eli6Overlay
4. hgeegres aim assist movement - a per-frame `max_step_px` cap, a
   `stop_tolerance_px` radius that stops the aim near the target, and a note
   that integer rounding causes the classic "stuck just short" jitter.
   https://github.com/toxicccccccc/hgeegres/blob/main/native/include/aimassist/movement.hpp
5. grinder-updated-offsets aimbot notes - smoothing divides the angle step and
   a deadzone zeroes small increments.
   https://deepwiki.com/dakishhh/grinder-updated-offsets/4.1-aimbot
6. Spectra AI aim assist docs - deadzone in pixels ignores small error and an
   output clamp caps the correction size.
   https://spectra-2.gitbook.io/spectra-ai/setup/environment-setup-and-software-installation/capture-detection-aim-and-recoil/aim-assist-and-algorithms
7. MiDNiGHT aimbot docs - max horizontal and vertical steps limit how far the
   aim may move on one tick; smooth x and y set the speed.
   https://docs.midnight.software/rivals/detailed_descriptions/
8. TaFFe.dev - aimbot smoothing with a proportional control clamps the output
   to a maximum speed.
   https://taffe.dev/posts/aimbot-smoothing-using-a-proportional-control/
9. TATE smoothing curves - ease-out starts fast and slows near the target.
   https://tateware.com/blog/apex-smoothing-curves-explained-2026
10. Arctic Cheats glossary - aim smoothing: keep the value high enough that
    the aim moves like a hand.
    https://arcticcheats.wtf/glossary/aim-smoothing

## What the references share

- **Panic hide is one key, not a menu trip.** Every overlay with the feature
  hides all its windows and turns its active features off on one press, and
  the next press puts them back. It is separate from a plain show/hide toggle
  because aim and trigger must stop too.
- **A step cap keeps a far target from teleporting the aim.** The aim tools
  that feel smooth cap how many pixels one tick may move, and the cap applies
  to the whole step, not each axis.
- **A deadzone stops the aim from fighting the last pixel.** A small radius
  around the target where the aim holds still kills the back-and-forth jitter
  that integer rounding and tiny errors create.
- **Both limits are optional.** Zero means off, so the old rule (error divided
  by smoothing) stays the default.

## What changed

- `src/panic.hpp` adds `wraith::panic::State`, `press`, `hidesDraw` and
  `blocksInput`. One press turns panic on and remembers whether the overlay
  draw was hidden; the next press turns it off and puts that back.
- `src/aim_curve.hpp` adds `wraith::aimStepPixels`: each axis moves
  `error / smooth`, a deadzone holds still inside its radius, and `maxStep`
  caps the length of the whole step. Junk input never moves the aim.
- `src/settings.hpp` adds `panic_key` (default `END`, 0x23), `aim_max_step`
  (0..200 px, default 0) and `aim_deadzone` (0..20 px, default 0). All three
  are clamped on load, saved, exported, imported and known to
  `--settings-check`.
- `src/gameplay.cpp` uses `aimStepPixels` for the mouse aim method. The aim
  toggle latch now resets when the menu opens, panic is on or the aimbot is
  off, so closing the menu never resumes an aim the user did not ask for.
  Panic also blocks the triggerbot.
- `src/overlay.hpp` adds `setVisible` and keeps a hidden window hidden in
  `fitToGame` (it used to pass `SWP_SHOWWINDOW` every frame).
- `src/main.cpp` polls the panic key: one press closes the menu, hides the
  overlay window and skips every draw; the next press shows the window again
  and restores the overlay draw state. `--settings-check` prints the panic key
  and reports a shared key with it.
- `src/menu.cpp`: the config keys card has a fifth row (`panic key`, capture
  slot 4) and its note moved into the card hint so the appearance card ends at
  594, above the status toast. The binds page lists `panic hide`. The aim page
  uses 28 px rows and gains `max step` and `deadzone` sliders (nine rows, card
  ends at 470; the trigger card ends at 618). The simple visuals preview is
  104 px tall so the toast never covers its bottom edge.
- `src/render.cpp` `drawHud` uses `matchVisible` for the match line, the same
  rule as `--verify --wait` and `--trace --wait`: one raw root is the menu's
  own profile object, not a match.
- `src/config.cpp` fixes the `saveSettings` brace line and adds the panic key
  pairs to `keyConflictReport`.
- `src/update_apply.hpp` keeps the saved restart args when the helper starts
  the old exe again (old process still running, or rollback after a failed
  start).

## Limits

- No live game or real match was used. Panic hide is covered by the pure state
  machine, the settings round trip and the menu click tests; the window hide
  and the key poll are Windows-only code.
- The aim limits are covered as pure math. The mouse move itself still needs
  the game to see.
- The HUD match line shares `matchVisible`, which the existing tests cover.
