# 316 — The headland rule (P3) reads the bend at one vertex

- Stage: 4
- Module: INTERPOLATE
- Complexity: medium
- Filed: 2026-12-31
- Relates: #159, #259, #161

## What is wrong

`computeContourBendToDeep` takes the turn between the two chart sides that meet at a vertex. The finer a contour is digitised, the smaller each
turn, so the same headland gets a weaker rule on a better chart. The rule should read the shape at the width of the strip.

## Measured

Trial: the turn between the directions to the places one strip width away along the line, strip width = median way to the next chart object.
Lituya Bay (US5AK1NB): turn 0.18 median, 0.61 at 90 %; effect of the rule 0.03 -> 0.07 m at 95 %, 0.69 -> 1.12 m greatest.
21 NOAA charts with the trial: 0.13 m or less at 99 %. The charted contours already hold the steepness of a headland, so the rule can move
little whichever way it is read.

## To decide

- [x] Take the wider reading, after the hold-out gate #161, or drop the rule if the hold-out shows no gain from it at all. **Taken, 2027-01-01.**

## Done

`lineBends` (`src/interpolate/line_bend.*`) walks one strip width along the line to both sides and adds the two unit vectors; it stops at the end of a
line, at a junction, and half way round a ring. `stripWidths` in `tension_surface.cpp` gives every charted line its width: the median way to the
next chart object, every node counted by the length of line it stands for, so more vertices do not shift it. No new parameter.

Tests: `bend_of_a_headland_does_not_depend_on_its_vertices` (a half circle in 16 to 1024 sides turns the same within 3 %; at one vertex the turn
would fall 64 times), `bend_is_the_same_with_more_vertices_on_the_same_sides`, `bend_goes_no_further_than_the_line`.

## Hold-out gate #161

12 frozen pairs; `backlog/claude/316/holdout_gate.sh` and `holdout/`. Distance of the rebuilt hidden isobath to the true one, m:

| coarse chart | no rule | as it was | wide | way back: no rule | as it was | wide |
|---|---:|---:|---:|---:|---:|---:|
| NO3B1208 | 55.65 | 55.90 | 56.02 | 145.99 | 145.48 | 145.07 |
| JP44MONC | 112.17 | 112.12 | 112.17 | 90.88 | 90.83 | 90.74 |
| JP34NC8G | 357.68 | 357.32 | 357.14 | 383.87 | 383.44 | 383.53 |
| GR3CFQQK | 146.66 | 146.37 | 145.92 | 75.89 | 75.64 | 75.31 |
| GR4APP12 | 102.06 | 100.93 | 99.79 | 111.80 | 110.70 | 109.61 |
| AU439145 | 158.00 | 158.22 | 157.92 | 107.54 | 107.35 | 106.66 |
| US3EC08M | 198.38 | 198.41 | 197.97 | 300.12 | 299.95 | 299.17 |
| mean ratio | 1.0012 | 1 | **0.9976** | 1.0030 | 1 | **0.9962** |

Depth at the soundings of the detailed charts, RMSE ratio: no rule 1.0012, wide 0.9985 (worst pair 1.0010). So the rule gives something, and more when
it is read wide; both effects are small. The strict rule of the gate asks for an interval below 1 and gets 0.9942 to 1.0002. Decision and
reasons: `DECISIONS.md`, #316.

Rules touched: D1, D3, S5, I1; their tests held before and after. Mean turn of the rebuilt isobath: 0.9994 of what it was.
