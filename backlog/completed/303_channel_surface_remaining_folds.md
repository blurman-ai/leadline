# 303 — Explain and repair remaining channel-surface folds on US5LMOEE

- Stage: 4
- Module: INTERPOLATE / CHANNEL BEDS / CURVED SURFACE / EXPORT
- Complexity: hard
- Filed: 2026-12-28, author request during #259 visual review
- Status: done 2026-12-28 (Claude Opus 5.6); the author still has to look at the images before the film resumes.
- Relates: #259, #295, #282, #161; local ODT correction integrated by author request in `90cf6883`.

Why does the reconstructed channel retain visible folds and angular features after the local sliver correction,
and what general correction removes the actual defects without contradicting the chart?
The author rejected the remaining surface as unsuitable for the film. Repair the surface, not the presentation.

## Evidence and known result

[Evidence bundle](../../gates/303_channel_surface/evidence.zip) includes the author's marked ROI, matched images,
matched before/after GLBs, parameter provenance, measurements and a candidate-patch snapshot.
Extract under `data/demo259/`; initial input/chart and film materials also exist in `gates/259_film_handoff/materials.tar.gz` of the film repository.
Live local evidence: `data/demo259/luna_surface_diagnosis_v1/`.
The local correction is integrated in master (`90cf6883`); reproduce remaining defects on that baseline.
The archived candidate patch is historical evidence; do not reapply it. See the [handoff](https://github.com/blurman-ai/leadline/blob/13589d2a/gates/259_film_handoff/INTEGRATION.md).

Chart US5LMOEE; base `4517ace7`; matched CLI interval/max-depth `0.6 / 9`; fixed camera/light/vertical exaggeration 30×.
Clean baseline GLB reproduced v3 byte-for-byte. Initial reviewed ROI: XY `(5902.499087,5890.032967)`,
product face 141501; raw on-TIN faces 50205/27511. Earlier 42450/23174 were filtered-water indices, not raw IDs.
The original sliver was 56.76 m long with 0.595 m altitude, bed endpoints 5.1 m and a computed neighbor 5.8 m.
Exact cubic evaluation showed rapid local slope variation, not merely a lighting artifact.
The candidate adds one ODT relocation of eligible computed neighbors after bed insertion and before solve/clamp.
It removes the selected spike in matched exports; nearby depth changes reach about 0.6 m. Other facets/folds remain.
The candidate changes default execution behavior and is NOT evidence of global smoothness or depth accuracy.

## Investigation and acceptance

- [x] Reproduce the remaining visible defects and identify their exact XY/faces on the corrected candidate.
- [x] Distinguish legitimate source-supported relief, solver/constraint effects, curved-patch behavior and display sampling.
- [x] Explain each selected defect with matched sections and actual evaluator/mesh evidence; do not infer from lighting alone.
- [x] Repair demonstrated defects generally, with production-path regressions that fail on the original visible failure.
- [x] Name affected [surface rules](../../docs/SURFACE_RULES.md), show checks before/after, and retain exact source constraints.
- [x] Compare identical inputs/settings with the previous product, nearby controls and the applicable hold-out gate;
      follow J1/J2/J3/J5 and #161. Naive TIN is explanatory context, not the acceptance baseline.
- [x] Inspect the whole target channel segment for remaining/new defects, including resulting isobaths, not only one pixel.
- [x] Deliver reproducible matched images from the unchanged camera and a justified verdict before resuming the film.

Follow [BRIEF](../../BRIEF.md), [engineering](../../docs/ENGINEERING.md) and [research loop](../../docs/RESEARCH_LOOP.md).
Do not hide defects with normals, image smoothing, a different camera, reduced exaggeration or a different site.
The exported detector axis has local turns near 90–108 degrees and is not the bed-construction axis; validate any section path.
Source conflicts and weak evidence remain explicit. No navigational, tide or vessel-clearance claim.
First bound the causal investigation to one agent-day; split further independently verifiable repairs if needed.
No full-film rendering or parallel model launches are part of this ticket. Model selection/launch is a separate action.

## Outcome

Baseline `7e1f0ebb`; it reproduced the earlier "after" GLB byte for byte (sha256 `fe8da2bd...`). New GLB: `cadcf274...`.

| Defect | Where | Cause | Repair |
|---|---|---|---|
| Ridge with teeth, flat angular patches | x 5650-6200, y 5750-6090, and along the channel | Solver constraint. The bed is at 5.1 m by the soundings; the floor of narrow dredged lanes (5.8-6.1 m) held single vertices beside it at 6.0 m. All 12 bed vertices there had deeper neighbours, by up to 0.90 m. | floor only within the bracket of the charted lines |
| False shelf at 3.60 m, covered until then by that floor | x 2435-4064, 1.8 km | The bed had no depth: its pair did not read the 5.8 m sounding of the next pair of the same channel. | soundings of the pairs where the channel goes on |
| Dam | (2400, 4350) | The wedge between the ends of two pairs belongs to neither. | the line is led through the wedge |
| Ripple along the bed | the whole bed | A crease on a computed line with vertices at uneven distances beside it. | no crease on the bed |

They are defects of the mesh depths: the same steps are in the vertices, so neither the curved patches nor the display make them.
Source relief is what stays: the rise to 4.8 m at station 5200 of the axis and the steep side at the charted wall (upper right).

Depth along the bed axis, every 100 m from station 4000 to 6000 (m): before 5.79 to 5.80 all along, which the chart does not say; now
5.24 5.68 5.73 5.74 5.78 5.79 5.75 5.76 5.72 5.45 5.23 5.09 4.76 4.86 4.93 5.33 5.59 5.70 5.80 5.54 5.50.

**Rules, before -> after.**

| Rule | Check | Before | After |
|---|---|---|---|
| D1 | `tension_surface_originals_exact_invariants_and_determinism` | held | held |
| D4 | `tension_surface_dredged_area_does_not_pass_the_contour_cap` | fails | passes |
| S5 | `channel_bed_is_no_ridge_between_the_vertices_of_dredged_lanes` (the real place) | fails, 11 of 12 bed vertices, 0.70 m | passes, 0.01 m |
| S5 | `channel_bed_has_even_sides`, spread along a straight channel | 0.223 m | 0.120 m |
| C1, C2 | `channel_bed_goes_on_from_one_pair_of_a_channel_to_the_next` | fails | passes |
| C1, C2 | the other tests of `tests/channel_bed_test.cpp` | held | held |
| I1 | corners of computed isobaths without a charted cause, > 30/45/60/90 degrees | 296/207/159/109 | 173/123/89/50 |

**Hold-out (frozen list, `crossband_bench --variant tension --holdout 0`), before -> after.** By J5 it is written down and does not
decide. The errors change little and on the whole get a touch larger: geometric mean of after / before is 1.0031 for soundings, 1.0036 for depth
on the true isobaths, 0.9953 for their distance. Worst: AU439145 -> AU5HAS01, +2.1 % at soundings; US3EC08M -> US5BALAE, +2.0 % on isobaths.

| Pair | RMSE at soundings, m | true isobaths: mean depth error, m | mean way off, m |
|---|---|---|---|
| GR3CFQQK -> GR5QQK08 | 6.876 -> 6.871 | 4.751 -> 4.747 | 214.6 -> 214.5 |
| GR4APP12 -> GR5V6K03 | 7.304 -> 7.301 | 3.807 -> 3.808 | 16.0 -> 16.0 |
| JP34NC8G -> JP54NC8J | 12.965 -> 12.927 | 4.841 -> 4.838 | 239.4 -> 234.1 |
| NO3B1208 -> NO5D1211 | 19.375 -> 19.435 | 15.457 -> 15.488 | 246.2 -> 246.3 |
| NO3B1208 -> NO5D1311 | 19.020 -> 19.022 | 17.647 -> 17.650 | 464.2 -> 456.2 |
| NO3B1208 -> NO5E1209 | 17.204 -> 17.206 | 17.659 -> 17.661 | 506.9 -> 506.9 |
| US3EC08M -> US5BALAE | 0.991 -> 0.995 | 0.351 -> 0.358 | 1018.5 -> 1003.7 |
| US3EC08M -> US5BALAF | 1.277 -> 1.285 | 1.077 -> 1.080 | 902.5 -> 909.5 |
| AU439145 -> AU5HAS01 | 1.352 -> 1.381 | 0.916 -> 0.927 | 97.3 -> 97.3 |
| AU439145 -> AU5HIN01 | 1.804 -> 1.804 | 1.285 -> 1.285 | 121.5 -> 121.5 |

The two JP44MONC pairs have no soundings in common; their hidden isobath lies 113.76 -> 113.78 m off within the bracket and 160.23 ->
158.96 m outside it.

**Other charts, corners without a charted cause > 30/45/60/90 degrees, step 1 m to 50 m.** Better or level: JP34NC8G 9706/4863/2786/1067 ->
9503/4721/2716/1056, JP44MONC 1113/582/337/128 ->
1057/550/331/126, AU5HAS01 287/165/118/52 -> 277/155/109/46, JP54MOND 109/73/49/16 -> 106/68/46/11, US5BALAF 77/49/37/16 -> 74/43/32/15,
US5BALAE, US5BALAD, GR4APP12, GR5QQK01, NO5D1311, JP54NC8J. Unchanged: GR5V6K02, GR5V6K03, trench_80. A little worse: RU5NTL01
1187/775/467/172 -> 1198/790/482/185, AU5HIN01 56/31/22/10 -> 60/33/27/15, 8T62B201 1081/643/439/193 -> 1084/648/440/195, GR5QQK08
1746/933/496/130 -> 1749/936/498/132. JP54NC8H
7333/4186/2379/775 -> 7359/4204/2364/776. Not run: the five biggest charts (AU439145, NO3B1208, US3EC08M, NO5E1209, GR3CFQQK).

**Tests.** 1009 passed, 0 failed, in Debug and in Release with the real charts of `data/` present.

**Reproduce.** `leadline export US5LMOEE.chart out 0.6 9 --format all --surface tension` on both revisions, then
`data/demo259/claude_303/render.py` (same camera, light and 30x as `luna_stills_v3`). Images: `data/demo259/claude_303/r_*/`,
side by side `gates/303_channel_surface/before_after.png` (not committed).

**Verdict.** Self-review, no independent critic: the marked fold, its teeth and the flat patches are gone from the matched frame, and
nothing new shows in the channel. Fit for the film as to this channel, if the author agrees on sight. No claim of depth accuracy.

**Left.** 13 bed vertices in other, narrow channels have a neighbour more than 1 cm deeper, the worst by 0.42 m at (379, 4343); teeth in
the narrow side channel x 6200-6400, y 4600-5500, which were there before: #304. What the author said about dredged depths at a quay is in `DECISIONS.md`.
