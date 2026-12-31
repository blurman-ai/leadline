# 314 — A wall with a notch where a sounding stands close to an isobath

- Stage: 4
- Module: INTERPOLATE / MESH
- Complexity: medium
- Filed and done: 2026-12-31 (author, on the film storyboard: "this pit is still not repaired")
- Relates: #302, #303, #288, #259

**Seen.** US5LMOEE near (4574, 5405): a dark notch in the side of the channel, two corners in the computed isobaths.

**Cause.** The chart itself has the sounding 5.1 m 11 m from the 3.6 m isobath. The free vertices beside the two stood some 72 m away, so
the step of 1.5 m lay in needles 11 m by 72 m. Along one long side the depth ran straight from 3.6 m, along the other from 5.1 m: a wall
that ended in a point. The pit is no error of the chart and none of the light. First guess, two middles set side by side by rule M3, was
tried and changed nothing.

**Done.** A sounding nearer to a charted line of another depth than a third of a cell is a place for finer cells, as the end of an isobath is
since #302 (`placesOfTightGaps`). The gap sets the cell, at least a third of the cell of a bank. A sounding with room round it asks for
nothing (M4). The isobaths now run past the sounding along the side of the channel; the slope there stays steep because the chart says so.

**Tests.** `mesh_has_no_needles_between_a_sounding_and_an_isobath_close_to_it`: longest edge at the sounding 30.4 m before (fails), 11.1 m
now. `only_a_sounding_close_to_a_line_asks_for_finer_cells`. `channel_bed_opens_a_dam_and_builds_none` compared vertices by number; it now
compares them by place. All 1023 pass.

**Rules.** D1, M3, M4, C1, C2, S5: their tests held before and after. I1, turns of the computed isobaths over 30 / 60 / 90 degrees on chords of
10 m, all of the chart, before -> after (step as exported):

| chart | step | all | within 100 m of such soundings |
|---|---|---|---|
| US5LMOEE | 0.6 m | 259/60/30 -> 248/57/24 | 6/1/0 -> 1/0/0 |
| US5SC1LO | 1 m | 1552/328/104 -> 1570/324/108 | 466/78/24 -> 448/83/20 |
| US4AK5RJ | 5 m | 952/136/31 -> 900/124/26 | 44/11/1 -> 31/5/0 |
| US5AK1NB | 2 m | 287/33/11 -> 286/35/11 | 54/8/3 -> 59/9/4 |

Better on two charts, level on the other two. A limit of a whole cell instead of a third gave fewer turns on US5SC1LO (1510) and
US5AK1NB (277), but put finer cells where there is room, so it was not taken.

**Hold-out gate #161**, run on 2026-12-31 with #316: 12 frozen pairs, master with the sources of this ticket taken back against master
(`backlog/claude/316/holdout/314_against_before.md`). Level: shape 1.0009 (interval 0.9963 to 1.0052, 4 charts better, 3 worse, worst 1.0087), way
back 1.0018, depth 0.9983 (worst pair 1.0084). The rebuilt isobath turns less on all 7 charts.

| coarse chart | hidden isobath, m | rebuilt to true, m | true to rebuilt, m |
|---|---:|---:|---:|
| NO3B1208 | 100 | 55.4 -> 55.9 | 145.6 -> 145.5 |
| JP44MONC | 5 | 112.3 -> 112.1 | 91.1 -> 90.8 |
| JP34NC8G | 20 | 355.2 -> 357.3 | 376.7 -> 383.4 |
| GR3CFQQK | 10 | 146.8 -> 146.4 | 76.3 -> 75.6 |
| GR4APP12 | 100 | 100.3 -> 100.9 | 109.9 -> 110.7 |
| AU439145 | 5 | 159.8 -> 158.2 | 107.3 -> 107.3 |
| US3EC08M | 9 | 198.5 -> 198.4 | 299.9 -> 300.0 |

The one larger number, JP34NC8G on the way back, is one place: the bed around (31700, 24100) is flat within a few centimetres of 20 m, the level of the
hidden isobath. The finer cells moved it by 3 cm (19.97 -> 20.00 m), so a rebuilt ring of 430 by 270 m is gone, and the true line beside it is now some
1000 m from the next rebuilt one. Four squares of 2 km hold 5.4 of the 6.5 m. A level through a flat bed, not a worse bed.
On GR4APP12 the 0.8 m are spread over the chart, no place has more than 0.13 m of them.
