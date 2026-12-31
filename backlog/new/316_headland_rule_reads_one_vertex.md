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

- [ ] Take the wider reading, after the hold-out gate #161, or drop the rule if the hold-out shows no gain from it at all.
