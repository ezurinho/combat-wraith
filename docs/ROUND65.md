# Round 65: death recap and themes panel (1.2.55)

## Sources and gap

- Better Deaths (FFXIV death review, <https://nainaiowo.github.io/better-deaths/>)
  shows the fatal event and a lead-up window of health and hits before each KO.
- WoW Forever Logs (<https://forever.wowcoach.gg/>) adds a death recap that lists
  what landed on a player in the seconds before the death.
- Grindhouse CS2 replay viewer (<https://grindhouse.gg/docs/replays/>) reviews
  deaths one after another with the path that led to them.
- Better Deaths' repository (<https://github.com/Nainaiowo/better-deaths>) names
  the 10 s, 30 s and 1 minute lead-up windows as the useful choices.

The repo's replay already counted downs, first down and the side scoreboard, but
it never showed what happened in the seconds before a down. The trace records
health per frame and no attacker id, so the honest version is the health each
side lost in the five seconds before each down, next to the down itself.

The UI side gap: the replay had one RGB on/off switch and no named accents,
while the overlay's config page offers carbon, amber, lime, sky, rose and rgb.
The themes panel brings the same accents to the replay and keeps rgb animated.

## What ships

- **Death recap** (`#death-recap`): every recorded down or wipe becomes a row in
  the damage section with the time, the side that went down, the health each side
  lost in the five seconds before it and a **jump** button for that frame. Rows
  carry `data-team`, `data-frame`, `data-time`, `data-blue-lost` and
  `data-red-lost`; the card exposes `data-downs` and `data-shown`, caps at 64
  rows, and appends `Showing 64 of N downs.` when it cuts. A trace without downs
  says `No downs in this trace.` **Check my setup** gains a `death recap` row
  naming the last window's losses.
- **Themes panel** (`#themes-help`): the `themes` button opens a dialog with
  `carbon`, `amber`, `lime`, `sky`, `rose` and `rgb`. Each named accent sets one
  edge and one ink colour on the top rule, the kicker, the section numbers, the
  active toggles and the current event row; `rgb` keeps the animated hue and
  reduce-motion holds it still. The choice is saved through `localStorage`
  (`cw-accent`), the existing `C` / RGB toggle returns to amber when switched
  off, and Escape, the close button or the backdrop closes the panel.

## Tests

- `src/replay_test.cpp`: 37 new checks (recap counts, columns, row values, jump
  button and handler, limit, empty state, doctor row, flat style; themes button,
  dialog, six accents, accent CSS, persistence, rgb toggle, Escape, note),
  portable suite 346 checks.
- `tools/replay_browser_test.js`: reads the recap row, jumps to its frame,
  checks the doctor text; opens the themes panel, picks lime, checks the computed
  ink colour and that the animation stops, reloads to prove the choice survives,
  returns to rgb, reads the hue at two moments to prove it cycles, and closes the
  panel with Escape and the backdrop.
- `tools/render_pages.js`: renders 1920x1080, 1366x768 and 1280x800 with the
  sideways-scroll and viewport checks; all three pass.

## Limits

- The trace has no attacker id, player ids or weapon, so the recap names sides
  and health losses only; it never names a killer.
- The window is a fixed five seconds. The health loss is the drop of a side's
  recorded total between consecutive frames with both frames present.
- Accents change the accent surfaces only; team blue, team red and the amber
  damage bars keep their colours so the charts stay readable in every theme.
