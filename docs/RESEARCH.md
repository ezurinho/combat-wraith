# Combat Wraith research, round 50

## Ideas for round 50

1. **Damage lead over time** (chosen). Plot the running difference between
   blue damage and red damage, with a zero line, the final lead and the largest
   lead. This is the same idea as the team souls and gold-difference charts in
   match reports: a single line answers who was ahead at each moment.
   [ReplayDojo souls graph](https://www.replaydojo.com/deadlock/guides/deadlock-souls-graph),
   [Riot win probability and gold difference](https://lolesports.com/news/dev-diary-win-probability-powered-by-aws-at-worlds).
2. **Fight tempo.** Plot the gap between damage events or the time each team
   spent attacking. The trace has no attacker id and no shot event, so the
   number would be a guess. Reject.
3. **Objective control.** Show who held an objective and for how long. The
   trace has no objective id or position, so the chart would invent data.
   Reject.

## Why damage lead

It uses the health values already in the trace. Two teams in one frame produce
one signed sample, and a frame without both sides is skipped. It adds no offset,
no game read and no network call. The chart is plain SVG, has a text summary
for screen readers, and has an empty state for a trace with no damage.

The idea also differs from the existing panels: damage share and dealt-versus-
taken show totals, team health shows remaining room, and the lead shows the
order of the fight. A fixed trace can prove the final value and the peak.
