# Round 53 research

## Sources

1. Warcraft Logs, "How to Navigate Through Logs". A fight review starts with a
   summary, then damage done and damage taken, and every chart can be read next
   to a table. <https://articles.warcraftlogs.com/help/how-to-navigate-through-logs>
2. Warcraft Logs, "Getting Started". A combat log is a list of events: who used
   an ability, who took damage and who healed. <https://www.warcraftlogs.com/help/start>
3. CombatScribe. A local combat log viewer puts meters, a timeline and an event
   log on one page, with no upload. <https://github.com/daemonp/CombatScribe>
4. gladlog. An arena report pairs team health curves with death markers, and a
   click on a marker jumps to the replay at that moment.
   <https://github.com/mingjianliu/gladlog>

## Three ideas for this repo

1. **Alive count over time.** The page says how long a team held a man
   advantage, but not when the count changed. A step chart of living players per
   team, with a dashed line at each down, shows the shape of the fight. The
   trace already has health and team for every frame, so this needs no new game
   read. This is the idea I built in 1.2.41.
2. **Death recap.** For each down, list the health each side lost in the five
   seconds before it. This follows the gladlog death recap. It needs a clear
   label that the trace has no attacker id, so the page cannot name the killer.
   It is a good next step, not part of this round.
3. **Shareable fight card.** A short text summary with the duration, first hit,
   first down, damage lead and map share, ready to paste into a chat. It would
   use the numbers the page already computes and add no chart. It stays on the
   list for a later round.

## What the sources changed

The sources agree on two rules: put a table or a text value next to a chart, and
do not claim more than the events support. The alive chart therefore has a data
table and a note that it counts recorded frames only. The page still does not
name an attacker, a weapon or an objective.
