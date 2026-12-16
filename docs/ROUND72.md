# Round 72: bookmark labels and down navigation (1.2.62)

Date: 2026-12-16

The replay already saved bookmarks and jumped between events, but a bookmark was
only a timestamp and a down was mixed with every hit in the event stepper.

## Sources

1. Grindhouse CS2 2D demo viewer - timeline marks for kills and rounds with
   labels on hover and click-to-jump.
   https://grindhouse.gg/docs/replays/
2. ReplayDojo CS2 demo viewer - jump straight to a kill or round from the
   timeline; key moments link to the right round and time.
   https://www.replaydojo.com/cs2
3. Iron Curtain replay design docs - named bookmarks with a default label,
   persistent bookmark sidecar, and keyboard navigation between bookmarks.
   https://iron-curtain-engine.github.io/iron-curtain-design-docs/player-flow/replays.html
4. CS Demo Manager playback UI - previous/next kill buttons beside the
   timeline.
   https://cs-demo-manager.com/docs/guides/cs2-demo-playback-ui
5. Outplayed bookmarks - a bookmark marks a point on the timeline and jumps
   back to it.
   https://support.overwolf.com/en/support/solutions/articles/9000208995-how-to-use-outplayed

## What shipped

1. **Bookmark labels.** Each bookmark chip gains a `label` button and an
   inline text field capped at 40 characters. Enter or blur saves, Escape
   cancels, empty clears. Labels stay in `cw-bookmark-labels` keyed by frame,
   apart from the frame list in `cw-bookmarks`; removing a bookmark removes
   its label. The chip reads `2.0 s · label`, the event-list row reads
   `bookmark · label` and stays searchable, the manifest object carries
   `label`, and the HTML report adds a `label` column.
2. **Down navigation.** `#prev-down` and `#next-down` jump between unique
   recorded `down` or `wipe` event frames, skipping hits. Both disable at the
   ends and follow every draw; `,` and `.` run the same step from the focused
   stage and are named in the shortcuts line and key list.

## Verification

- `src/replay_test.cpp`: 10 new checks (431 total) for buttons, down-only
  frame set, handlers, keys, label storage, editor cap, manifest and report.
- `tools/replay_browser_test.js`: inline edit/cancel/40-char cap/clear,
  persistence after reload, labeled event row, manifest label, down buttons,
  disabled ends and `,`/`.` keys at 1440 and 390 px.
- `tools/render_pages.js`: renders at 1920x1080, 1440x900, 1366x768,
  1280x800, 1024x768 and 390x844; all fit with no sideways scroll.

## Limits

- Labels are local to the browser profile that saved them; the manifest
  carries them but does not import them back.
- Down navigation uses recorded down and wipe events only; it does not infer a
  death from health values.
- No live game or MuMu session was used; the fixture trace is synthetic.
