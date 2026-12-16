# Round 67: overlay toggle key, biggest drop card and settings-check exit (1.2.57)

## Sources and gap

- Valorant ESP overlay (<https://github.com/canocscancaps/valorant-esp-overlay>)
  ships a `panic_key` (default `END`) that hides the overlay instantly without
  touching the config, beside a rebindable master toggle.
- Lynx (<https://getlynx.cc/docs/>) documents a panic key that hides every
  overlay at once and a mode choice (hold, toggle, always) per keybind.
- CS2 demo analyzers (Recoil Analytics <https://recoilanalytics.com/demo-viewer>,
  CS2 Analyzer <https://cs2analyzer.whiskeyo.pl/>, pr1maly
  <https://www.pr1maly.com/>) report per-hit damage and time-to-kill numbers in
  the match report.

The overlay already had menu, aim and trigger keys, but no way to hide the
whole draw with one key while the overlay stayed attached. The replay showed
team totals and the largest five-second swing, never the largest single
player health drop between two recorded frames. `--settings-check` printed a
clean file and then fell through into the overlay start path instead of
exiting 0.

## What ships

- **Overlay toggle key** (`overlay_key`, default `F8`, stored as 119): the
  config page has a fourth key chip (`overlay key`) with its own capture slot,
  `--settings-check` prints it in the key line and reports it in the shared-key
  list, the settings file saves and loads it through the same 1..255 clamp, and
  export/import carries it. Pressing it in the overlay hides the ESP boxes, the
  radar, the HUD and the test targets until pressed again; the menu key still
  opens the panel while hidden.
- **Biggest drop card** (`#biggest-drop`): the largest recorded health loss of
  one player between two consecutive frames, named by side and recorded slot
  (`blue 2 -90 hp`), with the window in the note, `data-hp`, `data-side`,
  `data-slot`, `data-time` and `data-frame`, and a `drop-jump` button that
  jumps to that frame. A trace without a same-side pair says `No health drop in
  this trace.` and `no drop`. **Check my setup** gains a `biggest drop` row.
- **`--settings-check` exits 0** on a clean file instead of continuing into
  the overlay path; 6 and 7 still mean a shared key and unknown keys.

## Tests and limits

- `tests.cpp` checks the default F8 key, the three overlay shared-key pairs,
  an unset overlay key and the clamp of `overlay_key` 0 to 1 (native suite).
- `src/menu_test.cpp` clicks the overlay key chip and checks the fourth capture
  slot and the status line.
- `src/replay_test.cpp` adds 10 checks for the card, the jump button, the
  doctor row, the empty state and a non-lethal drop (portable suite: 365).
- `tools/check_settings_check.py` runs the built exe with `--settings-check`
  and a temp file for the clean, clamped, shared-key and unknown-key cases; it
  is registered in `ctest` on Windows.
- `tools/replay_browser_test.js` reads the biggest-drop card, its note and the
  doctor row, presses `drop-jump` and checks the card at 360 px.
- The trace has no player ids, so the card matches players by side and recorded
  order, the same rule the roster and the heatmap use; it does not name a
  weapon or an attacker.
