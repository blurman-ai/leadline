# 298 — The slope springs press down the strip beside an isobath

- Stage: 4
- Module: TENSION
- Complexity: medium
- Filed and started: 2026-12-27
- Relates: #230, #227, #289

## Fault

On US5AK1NB the strip between the islet at (4305, 2651) and the 5.4 m isobath bulged down. The spring of `addFcEdgePenalty`
aimed at `z_line + d * slope at the line` over the whole mesh edge. The slope at the line is the harmonic mean of its two
sides, almost flat where a steep strip meets a plain, so a vertex far across the strip was asked for the depth of the line.

## Target

Against the branch of #230 on US5AK1NB, US5VDZGF, NO5D1211, AU5HIN01, JP44MONC: fewer vertices stand out of their
neighbours, turns of 1 m isobaths do not grow, no new hollow over 0.1 m, no moat, bed depth kept, time at most 10 % up.

## Result (2026-12-27, awaits review)

The spring aims at the cubic of Fritsch and Carlson over the strip. Numbers, the price and what was tried: `DECISIONS.md`, #298.
Test: `tension_surface_slope_at_a_line_does_not_press_down_the_strip_beside_it` (0.62 m too deep before, none after).

- [x] fewer vertices stand out on all five charts; no new hollow over 0.1 m; bed depth kept; time 0 to 7 % up
- [x] turns over 30 degrees do not grow beyond the rounding of the count (AU5HIN01 873 -> 875, the others fall)
- [ ] turns over 90 degrees grow on four charts by 1 to 5
- [ ] open: slope breaks at the charted lines grow by 12 to 17 %
- [ ] not run: hold-out of #161; bed depth on US5AK1NB and US5VDZGF, which have no bed vertices
