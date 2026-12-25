# 265 — Channel bed: fuller section, and the deepest place on the right side of a bend

- Stage: surface quality
- Status: **known debt, parked** (author, 2026-12-26). A question of hydrography, not of geometry: do not take it up without a stronger method
- Module: `src/geomorph/channel_bed.*`, tension surface
- Complexity: hard
- Filed: 2026-12-25, started 2026-12-25, deferred 2026-12-26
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

1. **Side: two votes more on one side** (rule M of the ledger) of four signs of the chart: the deepest sounding within 2 widths lies 0.1 W or more off the middle;
   the next shallower isobath is 1.5 times nearer on one side; the outer bank where R/W < 10; the dredged area lies off the middle. On the working places it speaks on
   26 % of the sections, right 71 %, bed in the middle 19 %, wrong 10 %. The bend alone is not enough (52 % right, 22 % wrong). Otherwise the bed stays in the middle.
2. **Size**: 0.2 W, the measured one. Merwade & Maidment 2004 is an upper limit.
3. **Shape**: where the bed is moved, compare the wedge with the beta section of Merwade (0.04 m more error, 1.4 points less of the dangerous share). Where it is
   not moved, keep the wedge: a fuller section in the middle is more dangerous. The greatest depth stays as in #258/#262; no scour formula: they err on the deep side.
4. Charted points, isobaths and depth areas stay fixed as everywhere.

## Check

- Working places first: H13685, H14202, H14216, F00880, H13780 with their charts (Pocomoke has no isobaths in the river, the Mississippi chart is made from its survey). Then, once, the held-out ones: H13772, H13794, H13962,
  H14218; H13770 is held out too, but its error was seen before the rule.
- Command: `tools/demo/survey_check.sh`, the same three surfaces and the new one.

Accept when, on the held-out places together:
- the median and the 90 % error in the channel are not worse than after #262 and better in bends; the interval by blocks does not cross zero;
- **the share deeper than the survey by more than 1 m is not higher than after #262 on any place, and lower on all of them together**; the aim is that of the
  plain triangulation (2.4 % on H13770);
- isobaths in plan (`survey_isobaths.py`) are not farther;
- invariants of the isobaths hold, bank-to-bank edges do not come back, and before/after pictures of the largest changes were looked at.

With the depth taken from the chart the fall of the dangerous share is **not proved yet** (-1.1 points, -2.7..+0.7); the error falls (-0.14 m, -0.23..-0.05). If the
held-out places do not show it, keep the middle and close this.

## Result (2026-12-26): deferred, the bed stays in the middle

- Tried: two votes more of four signs of the chart move the bed 0.2 W to that side, with a beta section there. Code, tests and numbers stay on the branch `t/265-bed-side`.
- Numbers: in the channel the mean error falls by 0.001 to 0.019 m on four working surveys of five, the share deeper by more than 1 m by 0.08 to 0.40 points; hidden soundings are level.
- Why not taken: bends hardly gain (H13685 1.454 -> 1.430 m, the rest by 0.007 m at most), and there the share deeper by more than 1 m rises, H14216 +0.21 points, H13685 +0.47 (not certain).
- Missing: the greatest depth of the channel, which makes most of the error, and a surer sign of the side: the chart tells it on about a quarter of the sections.
- The held-out surveys were not opened; they are kept for a stronger method. Ledger: `backlog/claude/265/LEDGER.md`.

## Known debt

In bends of a river the product keeps the bed in the middle, while the river runs by the outer bank. So the water by the inner bank is drawn too deep, which is the dangerous side, and by the outer bank too shallow.
Against the survey H13770 (Rappahannock) the share deeper than the survey by more than 1 m is 8.0 % of the channel, the median error 1.19 m, in the two worst bends 2.5 to 3.2 m.

**Come back when** there is a method for the greatest depth of a channel, or for its side on more than a quarter of the sections. The demo (#259) shows no river bend.
