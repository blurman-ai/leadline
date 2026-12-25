# 265 — Channel bed: fuller section, and the deepest place on the right side of a bend

- Stage: surface quality
- Module: `src/geomorph/channel_bed.*`, tension surface
- Complexity: hard
- Filed: 2026-12-25
- Blocked by: #262 (the same files)
- Relates: #258 (bed along the middle), #118 (thalweg), #259 (check against a survey)
- Literature: `docs/refs/CHANNEL_SHAPE_BEND_DIGEST.md`; measurements and the split of the places: `backlog/claude/265/LEDGER.md`

## Problem

The product lays the bed along the middle of the channel and joins it to the walls by flat faces: a wedge. Against the survey H13770 its bed is too shallow
by the outer bank and too deep by the inner one. In the channel it is deeper than the survey by more than 1 m on **6.2 %** of the water, the plain
triangulation on **2.4 %**.

## What the measurement says (five working places)

- The deepest place moves to the outer bank by about 0.2 W in bends (R/W < 10) of the two alluvial rivers. Inside the deep trough of tidal and dredged
  channels it does not. A shift everywhere by a formula would make those worse.
- Relative to a shallow isobath the shift may be there in a tidal river too; what counts is how deep the wall is against the bed.
- The section is between a wedge and a parabola (fullness 0.55..0.66). A fuller section alone makes the dangerous side worse.

## Rule to try, in this order

1. **Side and place from the chart first**: soundings off the middle and deeper isobaths inside the channel say where the deep water is. The shift is taken only
   where they agree with the outer bank of the bend.
2. **Size**: Merwade & Maidment 2004 as a function of R/W is an upper limit, not the value; only R/W < 10. Without evidence of the chart the bed stays in the middle.
3. **Shape**: compare the moved wedge, the beta section of Merwade (the least dangerous in the two rivers) and Deutsch & Wang 1996. In the middle: between wedge and parabola, chosen by leaving out soundings, as #258 chooses its
   smoothing. The greatest depth stays as in #258/#262; no scour formula: they err on the deep side.
4. Charted points, isobaths and depth areas stay fixed as everywhere.

## Check

- Working places first: H13685, H14202, H14206, H14216 with their charts (the Mississippi has shape only). Then, once, the held-out ones: H13772, H13794, H13962,
  H14218; H13770 is held out too, but its error was seen before the rule.
- Command: `tools/demo/survey_check.sh`, the same three surfaces and the new one.

Accept when, on the held-out places together:
- the median and the 90 % error in the channel are not worse than after #262 and better in bends; the interval by blocks does not cross zero;
- **the share deeper than the survey by more than 1 m is not higher than after #262 on any place, and lower on all of them together**; the aim is that of the
  plain triangulation (2.4 % on H13770);
- isobaths in plan (`survey_isobaths.py`) are not farther;
- invariants of the isobaths hold, bank-to-bank edges do not come back, and before/after pictures of the largest changes were looked at.

If the chart does not tell the side often enough to matter, say so and keep the middle.
