# Round 58 research: the longest lead

Date: 2026-12-14

## Sources

1. Government Analysis Function, **Data visualisation: testing dashboards for
   design and accessibility**. A dashboard needs one clear headline, no
   horizontal scroll and a stable layout.
   <https://analysisfunction.civilservice.gov.uk/policy-store/data-visualisation-testing-dashboards-for-design-and-accessibility/>
2. W3C WAI, **Tables tutorial**. A table needs real header cells and a logical
   reading order, so the same data is not a picture only.
   <https://www.w3.org/WAI/tutorials/tables/>
3. Nielsen Norman Group, **10 usability heuristics for user interface design**.
   Show the system state in plain words and keep the user in control.
   <https://www.nngroup.com/articles/ten-usability-heuristics/>

## Three ideas

1. **Longest lead.** Name the side that held the damage lead for the longest
   continuous stretch, with the seconds and the share of the trace. It answers
   "who controlled the fight?" with recorded data. **Shipped in 1.2.46.**
2. **Comeback count.** Count the times a side took the lead back after losing
   it. It needs a new event rule and a test for a tie; it stays for a later
   round.
3. **Lead chart.** Draw the lead line over the full trace. The page already
   has the damage lead and the time in lead cards; a third view would repeat
   the same data at 360 px. **Not built.**

## What shipped

- `longest lead` reads the existing lead samples, so it adds no file read and
  no network call.
- The card is flat, uses one large number and one note, and stays inside
  360 px. It has no gradient and no shadow.
- **Check my setup** reports the same run, and a trace without damage says so.
