# Combat Wraith research, round 40

The trace already stores time, team and health. The next feature should use that
data without new offsets or new game reads.

## Ideas

1. **Event marks on the replay timeline** (chosen). Mark a health drop and a
   player down. Click a mark to jump to its frame. Similar viewers do this:
   [Parsertime](https://docs.parsertime.app/docs/maps/replay) shows a timeline
   and an event feed, [cs2-demo-viewer](https://github.com/skkwowee/cs2-demo-viewer)
   has a timeline slider with kill markers, and the
   [Iron Curtain replay design](https://iron-curtain-engine.github.io/iron-curtain-design-docs/player-flow/replays.html)
   lists automatic event markers above the bar.
2. A heat map of health loss. It is useful, but it hides the moment of each
   fight on a scrubber.
3. A per-team damage summary. It is easy to read, but it adds another panel and
   does not help navigation.

## Why the timeline marks

They answer a direct question: where did the fight turn? The page already has a
scrubber, and the trace already has the health values. The marks add no game
read and no network call. A test can build them from fixed frames.
