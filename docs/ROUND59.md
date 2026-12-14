# Round 59 research: the comeback

Date: 2026-12-14

## Sources

1. S. Gabel and S. Redner, **Safe Leads and Lead Changes in Competitive Team
   Sports**, arXiv:1503.03509. A lead change is a recorded change of the
   leading side, not a feeling about momentum, and its timing says more than
   the final margin. The paper also shows that a lead change is cheap to read
   from the score timeline.
   <https://arxiv.org/abs/1503.03509>
2. Tampere University PlayLab, **Snowballing and Comebacks in MOBA games**.
   A comeback is a change of the recorded advantage, and the study splits the
   match into parts to find it. It does not guess a winner from momentum.
   <https://blogs.tuni.fi/playlab/game-research-highlights/snowballing-and-comebacks-in-moba-games-visual-analytics-for-developers>
3. W3C WAI, **Complex images**. A chart needs a text alternative that carries
   the same numbers, so the card is not the only copy of the data.
   <https://www.w3.org/WAI/tutorials/images/complex/>

## Three ideas

1. **Comeback count.** Count the times a side took the damage lead back after
   losing it, with the second of each one, a counted tie and an even state.
   **Shipped in 1.2.48.** The rule counts a change of the leading side. A move from even
   back to the same side is not a comeback, and the first side to lead is not
   one either.
2. **Comeback marks on the timeline.** A third mark type would put each
   comeback on the clock. Not built: a hit and a down can already share a
   second, and a third mark at 360 px would stack on top of them.
3. **Lead share by block.** Split the trace into five-second blocks and say who
   led in each block. Not built: the time in lead card already gives the three
   shares, and a block table would repeat them at 360 px.

## What shipped

- `comebacks` reads the existing lead samples, so it adds no file read and no
  network call.
- The card reuses the flat lead surface: one large count, one note, solid
  fills, no gradient and no shadow. It stays inside 360 px.
- **Check my setup** reports the same count, the tie and both empty states.
- The health control strip says when it shows 120 of N recorded seconds, so a
  long fight is not read as a short one.
- The team spread and team pressure lines keep a small inset, so a flat run at
  the maximum no longer sits on the chart border.
- 23 new native checks; the portable suite has 171.
