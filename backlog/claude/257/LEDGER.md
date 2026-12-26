# State 2026-12-26, night: merged with master `b16d36e1` (#281, #270, #280)

**This section is the current one for numbers.** Merge `f92afd4d`. The model did not change; what counts as "the limiter decided this depth" did: every vertex that ends more than 5 cm from the clamped spline, by the cut or by the bounded solve of
#280, and every vertex on a ramp of #270, also where the ramp comes within 5 cm of the spline. All of these are assumed (`LimiterStats::decided`, tests `limiter_ramps_uniform_10_05_pocket_to_10_1` and
`tension_surface_tells_which_vertices_the_limiter_moved`).

1. **Same bytes as master** in isobaths, GLB positions, depths and indices, and routes: 12 charts, all three the same: US5AK1NB, JP54NC8J, NO5E1209, AU439145, US3EC08M, AU5HIN01, GR4APP12, GR5QQK01, JP44MONC, US5CA1FJ, US5BALAE, US5BALAF (`scripts/same_geometry_and_routes.sh`, routes there at draft 0 from the chart corner). Real routes between soundings, draft 2 and 10 m: 30 of 30 finished runs on 8 charts the same. AU439145 and NO5E1209 real routes not finished; US3EC08M not run.
2. **Share of water**, green / amber / red, %; in brackets the part that the limiter decided, all of it red: JP44MONC 0 / 83 / 17 (7), US5CA1FJ 2 / 81 / 17 (16), GR4APP12 0 / 76 / 24 (11), AU5HIN01 1 / 36 / 63 (3), US5BALAE 0 / 74 / 26 (13),
   US5BALAF 1 / 51 / 48 (10), US5AK1NB 3 / 50 / 47 (39). The rivers of AU5HIN01 and US5BALAF are still red.
3. **Hidden soundings, a regression and not a blind test**: the 80 cells of `scripts/blind_cells_20261226b.txt` had been seen before. The same 6478 points on 70 charts, folds 0 and 4 of 8:

| class | points | median, intervals | 90 %, intervals | over one interval | median, m | 90 %, m | worst, m |
|---|---|---|---|---|---|---|---|
| measured | 27 | 0.10 | 0.37 | 3.7 % (1 point) | 0.38 | 1.43 | 10.7, US4WA1IA |
| bounded | 2673 | 0.10 | 0.41 | 1.1 % | 0.54 | 5.28 | 481, US3NC1AE |
| assumed | 3778 | 0.22 | 0.95 | 8.9 % | 1.56 | 15.01 | 698, US4VI1DE |

   Assumed is worse than bounded in all of 1000 draws of the charts, measured better than bounded in 40 %. US4AK5GN needs more than 400 s a fold on a loaded machine; its two folds were run apart without that limit.
4. **scripts/check.sh** on the merge commit: green, exit 0, all tests pass.

Open question: the inner basin of US5AK1NB (Lituya Bay) is red almost throughout although soundings are dense there, because the limiter changed the depths between them by more than 5 cm.

# State 2026-12-26, evening: three classes by evidence, ready for review, on this branch only

On origin/master `fb59bcdb`. The model as it is now, numbers before the merge above; all sections below describe earlier models. Decision and sources: DECISIONS 2026-12-26 (#257). Outputs: `docs/CONFIDENCE_FORMATS.md`. Code: classes and number in
`src/geomorph/confidence.cpp`, isobaths in `depth_evidence.cpp`, triangles of charted depths and the local gap in `charted_triangles.cpp`.

1. **Share of water**, green / amber / red, %: JP44MONC 0 / 83 / 17, US5CA1FJ 2 / 81 / 18, GR4APP12 0 / 80 / 20, AU5HIN01 1 / 35 / 64, US5BALAE 0 / 73 / 27, US5BALAF 1 / 48 / 51. The rivers of AU5HIN01 and US5BALAF are red between
   their soundings, but for a piece of AU5HIN01 near (-600, 2300) where three soundings across the channel agree.
2. **Prototype**, working charts (147, 18292 points), strict variant against triangles that may have an isobath corner: amber 0.48 / 3.99 m and 0.48 / 3.98 m (median / 90 %), red 0.66 / 4.87 and 0.73 / 5.11.
3. **Blind** (`scripts/blind_cells_20261226b.txt`, frozen at `a0efe14c`, `scripts/hide.sh` and `scripts/score.py`):

| class | points | median, intervals | 90 %, intervals | over one interval | median, m | 90 %, m | worst, m |
|---|---|---|---|---|---|---|---|
| measured | 30 | 0.10 | 0.64 | 10 % | 0.40 | 1.91 | 10.7, US4WA1IA |
| bounded | 2979 | 0.10 | 0.44 | 1.7 % | 0.64 | 7.34 | 481, US3NC1AE, 3030 m deep |
| assumed | 3469 | 0.22 | 0.94 | 8.7 % | 1.46 | 13.83 | 699, US4VI1DE, 3877 m deep |

4. **Corpus**, master `fb59bcdb` against the branch (`scripts/same_geometry_and_routes.sh`): 92 charts, 85 the same bytes in isobaths (without the confidence columns), GLB positions, depths and
   indices, and passability of every face (draft 0). 7 are read by neither: US5NYCKG, US5NYCLG, US5FAVCB, US5NYCMG, US5ME1KO, US5MD1EC, US5PSMCC. That run found no routes, its end points were at the chart corner. Real routes were
   compared apart, on 4 charts (AU5HIN01, GR4APP12, JP44MONC, US5CA1FJ; draft 2 and 10 m, 15 runs of 3 modes, 42 of 45 routes found): all files the same.
5. **Tests**: 897 pass. 8 mutations of the engine caught: channel, agreement within an interval, shore corner, side across a mouth, local gap, mean of an isobath segment, surface off the chart by a step, limiter of #267.
6. **scripts/check.sh**: green, whole script, exit 0. `parity.py`, `densify` against the service worker: US5CA1FJ, 43691 segments, no class differs, worst difference of the number 1e-10.

7. **Review fixes** (after the numbers above, which were not measured again): `report` and `headline_stage4` count the assumed class instead of numbers under 0.55; the web client takes the hue and the hatch from the class; the limit
   of 135 degrees at a bend and "on a charted isobath" are decided on the grid, both hung on rounding before; VTK has the class per face. The unlimited search for a sounding outside all lines costs nothing: 148 calls, under 1 ms on
   AU439145, none on NO3B1208.

Known: two soundings abreast in a channel hide the banks from each other, so the triangles beside them can be amber (test `confidence_channel_with_soundings_abreast_is_a_known_limit`). To look past the second sounding would also turn
a wide bay with two rows of soundings red.

Known: a sounding on a steep slope is not green, by the slope rule; in a narrow channel it is even red. Among the 30 green points one missed by 10.7 m. Green is 0 to 2 % of the water.

# State 2026-12-26: ready for review, on this branch only

On #262/#267 (`4c625654`). **This section is the current one; the older ones below describe earlier models.** Decision and sources: DECISIONS 2026-12-26 (#257). Formats: `docs/CONFIDENCE_FORMATS.md`.

What changed: `C = min(h / (1 + (m/r)^2), L / (L + d))`, `L` = 3 depths or 25 m (IHO S-44), and `m` counts 20 m of error in the position of the nearest charted depth (CATZOC A2).

1. **Finding 5.** JP44MONC 5700 14665 is now 0.04 (was green, 658 m from data). The farthest green face of the 85 charts lies 379 m from an isobath at 263 m of depth (`trench_80`), next 248 m at 350 m (NO3B1208);
   half a survey spacing at those depths is 395 and 297 m. In less than 8 m of water green ends at 12.5 m.
2. **Bands.** Choice of the model on 60 working charts, median green / amber / red: before 0.27 / 0.28 / 0.76; with position error 0.18 / 0.26 / 0.70; with distance limit too 0.18 / 0.31 / 0.59. All 80 working charts, 13309 points: 0.20 / 0.32 / 0.78.
   **Blind** (80 NOAA cells drawn with seed 257 from cells no project file names, list in `scripts/blind_cells_20261226.txt`, frozen at `7b2fb1e0`, one run, 75 with points): 0.20 / 0.13 / 0.72 m, 90 % 1.49 / 0.77 / 8.64, 41 / 779 / 7929 points. Green and amber do not differ. Two bands
   (1/3, measured or bounded ground against the rest): working 0.31 / 0.77, 90 % 0.92 / 4.95; the same blind cells, no longer blind for this, 0.29 / 0.65, 90 % 0.94 / 8.16. Order broken on 2 of 5 charts with 20 points in two bands.
3. **US5CA1FJ 7.14 m:** a class, not one chart. A sounding of 43.8 m lies 1 m from the 36.6 m line on a slope of 0.26; 20 m in the plane are 5 m of depth there. Closed by the position error.
4. **#267:** faces that its limiter moves by more than 5 cm: 47235 on the first 43 charts, 473 of them green under the first version of this model. Now the surface tells which vertices it moved and such places are assumed: 309698 faces on 85 charts, 0 green. A charted sounding there
   stays measured.
5. **Router**, master `4c625654` against the branch, all charts of the two folders (92): 85 compared, the other 7 no version can read (crossing features). Caution to Go: 0 faces; no confidence rises; geometry the same.
   The price: 2296947 of 2329427 Go faces (98.6 %) become Caution. In practice the advisory router no longer says Go.
6. **Parity:** `densify`, worker `solve` and `recompute` on US5BALAE, US5CA1FJ, AU5HIN01, JP44MONC: all 98782 segments found, numbers equal to 5e-13, no class differs (`scripts/parity.py`).
7. **Browser export:** GLB and GeoJSON are read back and compared value by value; 5 mutations of the exporter caught. 6 mutations of the engine caught (distance limit, position error, limiter rule and its exception, both conditions of the router).
8. **Cost**, loaded machine: `densify` GR4APP12 29 and 28 s, master 52 and 42 s. `scripts/check.sh` at `d824274c`: all gates green; 859 tests.

**What the map looks like now:** 75 to 99 % of the water area is red on the six charts of the picture, green 0 to 2 %. A chart gives soundings hundreds of metres apart, and a survey spacing is 25 m in shallow water.

Commands: `hide.sh OUT DIR CHART...` and `score.py OUT` (hidden soundings), `confidence_probe --chart C --rows moved` (#267), `parity.py BUILD CHART...`, `routes_and_green.sh CHART` (paths of both builds at the top).

# PAUSED 2026-12-25, work in progress

The surface goes first. The branch sits on #268 (`0eeabe9a`). **Sections below this one describe the first model; where they differ, this one is right.** The branch is not ready to merge.

Closed in code and tests (review findings by number):
1. Borders of depth areas are no evidence. 2. Neatline support is no evidence. 3. Between soundings is assumed and stays under 2/3; "at a sounding" is 20 m (CATZOC A2).
4. The strip between a shore and an isobath is assumed.
6. The router keeps the field of #173 and takes the lesser of the two; Go also needs green on the map. Real router, master against branch: the 35 charts compared before the run was stopped (list of 104) have 0 faces
   Caution -> Go and the same geometry. The price: 693129 faces went from Go to Caution. The threshold is not justified yet.
7. Class and number are in ISO2 (7th column), FGB, GeoJSON, GLB, VTK, `/recompute`, service and web client. The format documents and the web client tests are still to be written.
8. The second hold-out of the first model was not independent.
10. Cost: `densify` GR3CFQQK 58 s -> 28 s on a loaded machine (sounding search nearest first, no restart of the face search, 4 threads). Not measured against #268 on a quiet machine.

New hidden soundings, model frozen at `4a7ef4e2`, a **blind** run: 62 charts of `data/demo259/cand` never used for tuning (US5VA1WE and US5HPWCM left out: used for #268), folds 0 and 4 of 8. 55 charts scored; the other 7
cannot be read by master either (crossing features). Error, green / amber / red: median 0.29 / 0.36 / 0.83 m, 90 % 0.92 / 1.10 / 5.36 m, 518 / 982 / 4556 points. Of 21 charts with 20 points in two bands 2 have the order broken.
Worst green: US5CA1FJ 7.14 m at 2711.1 85.7, 1 m from an isobath. These charts are no longer blind for the next change.

Open:
- **5, only partly closed.** "At most 58 m" was wrong. The assumed flat of the review is no longer green and no assumed face is green beyond 20 m from a sounding, but bounded ground is still green far from data where the
  levels are close: JP44MONC 658 m at 5700 14665, US5BALAE 442 m at 1357 1372, JP34NC8G 439 m at 28434 7379. Decide whether that is allowed. The search covers part of the corpus only.
- 9: tests for the browser GLB and GeoJSON round trip, mutations of the new tests.
- DECISIONS, GLOSSARY and the ticket still describe the first model. Format documents. Pictures of the changed places, parity of service and `/recompute` with `densify` after the change, `scripts/check.sh` (not run on this branch).

Commands, from the repository root, `B=build/release` of this branch, `M` a release build of `0eeabe9a` (the paths at the top of the scripts point to `/tmp/257w` and `/tmp/268m`; change them):
- `FOLDS="0 4" T=400 bash backlog/claude/257/scripts/hide.sh OUT data/demo259/cand CHART...`, then `python3 backlog/claude/257/scripts/score.py OUT`
- `ls data/enc/crossband/*.chart data/demo259/cand/*.chart | xargs -P 5 -n 1 bash backlog/claude/257/scripts/routes_and_green.sh` (over 10 minutes; statuses 0 NoGo, 1 Caution, 2 Go)
- `$B/leadline_tests` (832 pass; run one at a time, two share files), `scripts/check.sh`

# 257 — ledger

## 1. The field before the change (measured first)

Area of assumed places (flat in a triangulation of the charted lines alone) with the old confidence above a limit:

| chart | assumed, share of water | mean confidence there | above 0.55 | above 0.75 |
|---|---|---|---|---|
| AU5HIN01 | 62 % | 0.50 | 49 % | 35 % |
| US5BALAF | 51 % | 0.83 | 89 % | 75 % |
| AU5CPT01 | 28 % | 0.68 | 71 % | 49 % |
| GR5QQK01 | 64 % | 0.15 | 13 % | 8 % |
| GR5V6K02 | 57 % | 0.13 | 10 % | 5 % |

The suspicion of the ticket holds: creeks and coves were green because a shore is near. On 6922 hidden soundings of five tune charts neither the old number nor the plain distance ranked the error
(rank correlation 0 to 0.1); slope times distance did (0.3 to 0.47).

## 2. What is published and what is ours

Published: error grows with distance to the nearest sounding, thinner soundings and rougher ground, and distance alone is not enough (Amante & Eakins 2016). 1 m + 2 % is the depth accuracy of CATZOC
A2 and B (IHO S-57). A source class beside every value (GEBCO TID). Colour value reads as uncertainty (MacEachren et al. 2012).
Ours: the composition, green from 2/3 and amber from 1/3, the 135 degree bend (limit of #119), the hold of one local width, the triangulation of lines alone.

## 3. Hidden soundings

Every 8th sounding hidden, 8 folds, soundings on one spot together, soundings on a charted line not scored (rule of #254). Mean absolute error in m.

Tune charts (AU5CPT01, GR5QQK01, GR5V6K02, JP54NC8H, US5BALAD), 6922 points: old green/amber/red 1.17 / 1.60 / 1.72, new 0.49 / 0.74 / 1.78.

Charts not used for tuning, one run with the model frozen at 6ee3136, 14 charts, 20246 points, 95 % bootstrap interval:

| | green | amber | red |
|---|---|---|---|
| old | 1.18 [1.15, 1.22], n 11043 | 1.59 [1.49, 1.69], n 3138 | 2.72 [2.58, 2.86], n 6065 |
| new | 0.44 [0.42, 0.47], n 3902 | 0.71 [0.68, 0.74], n 3287 | 2.33 [2.27, 2.41], n 13057 |

Rank correlation with the error, mean of the 14 charts: 0.06 -> 0.29. Per chart the order does not always hold. Green is not the best band on AU5HAS01 (1.27 / 0.87 / 1.06, 34 green points),
NO5D1211 (20 green), NO5D1311 (5 green, 4.62 m), NO5E1209 (32 green) and by a hair GR5QQK08 (0.84 / 0.78 / 1.32) and 8T62BD06 (0.32 / 0.31 / 1.32). The old field ranked better on AU5HAS01, NO5D1211 and NO5E1209.

Seen before the run, therefore apart: AU5HIN01 0.97 / 0.89 / 0.89 (no order), US5BALAF 0.25 / 0.34 / 0.46.

The maps then showed a flat triangle of 15 ha without a sounding, green at 0.76 because a sounding 230 m away was in sight (8T62BD06, around x 478, y 941). Rule added: where the chart's own
triangle is flat between lines and touches no sounding, assumed ground stays below 2/3. It can only lower a value and has no fitted number, but it was made after the blind run. Second run, same
points: green 0.44 [0.42, 0.47] n 3885, amber 0.72 [0.69, 0.75] n 3169, red 2.32 [2.24, 2.39] n 13192.

## 4. Flat pockets on every chart

`confidence_probe --rows pockets`: product faces where the chart's own TIN is flat between lines and no corner is a sounding. 28 charts, 849 587 faces.
Before the rule above 4208 of them were green because of a sounding in sight, 1379 of these also bends. After it, none of the wide ones: what is green is the bend of a line (angle over 135 degrees, 60812 faces), which
belongs to the strip in front of it, and 199 faces beside an isobath, a median of 2 to 27 m and, on the seven charts measured (refuted for the corpus, see the top), at most 58 m from it with the next level farther (seven charts measured), where a sounding
turned the chart triangles.

## 5. The bed of #258

The class is taken from charted lines, so an estimated bed never counts. Points every 5 m along the beds, share of green: AU5HIN01 0.76 -> 0.19, and no green point is farther than 58 m from a sounding;
US5BALAF 0.75 -> 0.50, green in open flat water beside soundings and the 1.8 m line, red in creeks.

## 6. No depth changes

28 charts, `7ccefc9` against the branch: vertex positions, depths and triangles of the GLB, geometry and levels of the isobath and axis GeoJSON, coordinates and order in `.iso` are the same bytes. Only
confidence and evidence differ. The FGB was compared by size only (it grows by the new column).

## 7. Mutations

Each of these changes makes a test fail: assumed counted as bounded, coast counted as an isobath, line of sight ignored, no bend rule, flat triangle beside a sounding, vertex not the least, land not
known, no possible miss, no departure, service without the layer, service without the split of isobaths.

## 8. Open

- On steep charts almost all water is red (GR4APP12 96 %): with 1 m + 2 % as the ruler a slope of 1:10 is lost after 10 m. That is what the hidden soundings say as well, but the map is little help there.
- Triangles outside the charted water (hull of the TIN) are drawn, red.
- The river scene of the tests is slow because the channel search of the product takes seconds even on a few hundred nodes; not caused here.
