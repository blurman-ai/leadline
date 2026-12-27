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
