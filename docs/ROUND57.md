# Round 57 research

Date: 2026-12-14

## Sources

1. TU/e, *The Importance of Dashboard Elements During Esports Matches to
   Players, Passive-Viewers and Spectator-Players*.
   https://pure.tue.nl/ws/portalfiles/portal/368929149/978-3-031-20212-4_23.pdf
   It measures which match facts spectators rank first and asks for one
   readable layer before the detail. I used it for a single large number on the
   new card.

2. LHM.gg, *How to Design a CS2 Tournament HUD for Esports Broadcasts*.
   https://lhm.gg/blog/how-to-design-cs2-tournament-hud
   It says health must be readable in under a second and that not every fact
   deserves the same weight. I used it for the half-health threshold and the
   quiet note under it.

3. Iron Curtain, *Replays* design documentation.
   https://iron-curtain-engine.github.io/iron-curtain-design-docs/player-flow/replays.html
   It keeps the transport bar, the playhead and the event marks on one line.
   I used it to keep the new card in the existing flat card rhythm, not as a
   second timeline.

4. Arne Mertz, *Large C++ Legacy Applications: Planned Refactoring*.
   https://arne-mertz.de/2016/09/planned-refactoring-large-applications
   It says to factor out one responsibility at a time. I used it for the
   replay.cpp split.

5. meta/hermes, *Split JitEmitter.cpp into logically separated translation
   units*.
   https://github.com/meta/hermes/blob/static_h/doc/superpowers/specs/2026-08-18-jitemitter-split-design.md
   A real split of a very large C++ file by what each part emits, with the
   output kept identical. I used the same rule: move code, do not change it.

## Three ideas

### 1. Half health (shipped)

The swing card says when the lead turned. It does not say when a team lost
half of its opening health, which is the first point where a fight looks
decided. The new card reads the recorded totals, finds the first second each
team reached 50 percent, names the earlier side and writes one large number.
A trace where no team gets there says so and does not invent a time.

Built in `src/replay_page.cpp` (data and card), checked in `src/replay_test.cpp`
and `tools/replay_browser_test.js`.

### 2. Event density rail (not built)

A thin rail under the timeline could group marks by second, so a burst of
damage reads as one block. It needs a new scale and a second focus path. The
timeline marks already carry the same data, so this stays for a later round.

### 3. Split replay.cpp by responsibility (shipped)

`replay.cpp` held text formatting, the whole stylesheet, the client script,
the page and the file I/O. This round moves each part to one file:

- `src/replay_util.cpp`: HTML and script text formatting.
- `src/replay_css.cpp`: the stylesheet.
- `src/replay_script.cpp`: the client script.
- `src/replay_page.cpp`: page assembly from the trace.
- `src/replay.cpp`: map control and trace file I/O.

The page bytes and the native checks stay the same. `CMakeLists.txt` and
`tools/replay_browser_test.js` build the new files.

## Not tested

- The `.exe` and the overlay were not run on a real Windows desktop.
- No real Combat Master trace was recorded in this round; the checks use
  saved fixtures.
