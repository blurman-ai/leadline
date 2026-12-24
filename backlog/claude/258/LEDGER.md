# 258 — ledger

## 2026-12-24 — edges from wall to wall, before and after a middle line

Tool: `tools/channel_bed_lab.cpp`, plan geometry only, no depth. Channels: the outermost pairs of #255 (`efd011a`, not reviewed yet).
Middle line: chordal axis of the channel polygon (Prasad 1997, known here from the project notes): midpoints of the edges that join the walls in the constrained Delaunay
triangulation of the polygon alone, in order, put into the chart TIN as constrained edges.

27 charts, 574 channel parts:

| | chart TIN | with the middle line |
|---|---|---|
| edges from wall to wall | 17321 | 1 (RU5NTL01, cause not looked at) |
| channel parts with such an edge | 370 | 1 |
| AU5HIN01 river | 361 | 0 |
| flat area (all three corners on walls) of channel 0, 4, 8 of AU5HIN01 | 31.8 % | 0.5 % |

Flat area on the other charts: 0 to 2.9 % after (NO3B1208 worst). What is left are triangles with all corners on one wall, in coves and bends: rule 2 of the ticket is not met yet.

Open:
- The line is made of the vertices of the walls, so it is dense and uneven and wiggles with them; needs an even spacing by the local width.
- Solved in part the same day: nodes one half width apart, and at an isobath the line goes through a vertex of it. See v3 below.
- Lines of neighbouring channel parts can cross; the later link is left out.
- Depth: nothing done. Literature on cross-sections comes first.

## 2026-12-24 — the product surface has the same edges; the line alone does not make a bed

`scratch/product_with_line.cpp.txt`: product surface (`tension`, defaults) of AU5HIN01, and the same solve after the middle lines are put into its mesh (nodes free, edges constrained).

| AU5HIN01 | chart TIN | product | product + line |
|---|---|---|---|
| edges from wall to wall | 405 | 405 | 0 |
| links of the river middle (782) at 0 m | 340 | 340 | 0 |

So the free nodes of the product do not break these edges. With the line the solver fills the river, but between two soundings the bed still rises to 0.1 to 1 m, and it stands on
the 2 m level where the strip clamp holds it. Edges are solved, the bed is not.

One sounding hidden at a time (`scratch/loo.py`), depth below the wall level, mean absolute error in m. Predictors: neighbours along the line, each read through the section
shape at its own offset u (0 middle, 1 wall), then put back at the offset of the hidden one.

| | n | product | + line | flat section | 1-u^2 | 1-u^4 |
|---|---|---|---|---|---|---|
| AU5HIN01 | 32 | 2.37 | 2.30 | 1.54 | **1.05** | 1.22 |
| US5BALAD | 16 | 0.47 | 0.52 | **0.28** | 0.39 | 0.33 |
| AU5HAS01 | 32 | **1.36** | 1.33 | 2.05 | 1.86 | 1.86 |
| four charts with JP44MONC | 120 | 1.34 | 1.31 | 1.46 | 1.49 | 1.44 |

The product is too shallow in channels (bias -2.24 m on AU5HIN01). Reading depths along the channel halves the error on AU5HIN01 and does harm on AU5HAS01. Suspected, not checked: it helps where
no isobath lies inside the channel, and harms where inner isobaths already say more. Worst predictions are too deep by 6.8 m (AU5HIN01) and 16.8 m (pooled): not usable unguarded.
Small samples, shapes tried on the same charts, detection made with the hidden sounding present: a direction, not evidence for a promotion.

## Way into the product (author: work is done only when it runs by default)

1. #255 reviewed, fixed, merged. 2. Line in `prepareTensionMesh`, spaced by width, joined at isobaths. 3. Depth along the channel as a soft target in the solve, guarded by charted levels.
4. #161 evidence on the hold-out charts, DECISIONS entry, on by default, no flag left.

## 2026-12-24 — v3: the line in all 27 charts

The line joined at charted isobaths through a vertex of the isobath. Over 27 charts: wall-to-wall edges 17321 -> 1, triangles with three corners on walls
37981 -> 18497; 13592 links, 291 left open at isobaths. The edge that stays is on RU5NTL01, cause unknown.

## 2026-12-24 — the bed in the product code (this branch, on by default here, not in master)

`geomorph/channel_bed` finds the line and its depths, `interpolate/channel_bed_mesh` puts them into the tension mesh. Depths are soft, never fixed.

What was tried, on hidden soundings:

- The line alone, without depths: no gain (six charts, mean error 0.96 m against 0.97 m).
- Soundings divided by the section 1 - u^2 and joined linearly: a sounding near a wall blows up (up to +16.8 m). Replaced by least squares with the
  smoothing chosen by leave-one-out: mean over charts 6.7 -> 5.6 m for the profile by itself.
- Depth next to an inner isobath capped at the local depth instead of left out: worse on AU5HAS01 (+3.7 m miss). Not used. Price: near the fork of the
  AU5HIN01 river a shoal of less than 1 m stays in the bed.
- Dense channels got worse (JP44MONC, GR5QQK08). Now each channel compares profile and chart triangles on its own left-out soundings; where the
  triangles win only the pieces of the line stay that cross an edge between charted lines.

Hidden soundings, every 8th in a channel, channels found again on the thinned chart (`tools/channel_bed_lab`, `scratch/run258.py`): see the table in the
last section. Not better on NO5D1311 (n 19) and 8T62B201 (+0.07 +- 0.03 m).

**Speed.** `rejectIfCrossesLocked` compared each constraint with all earlier ones; now it looks in the strip. Channel search on NO3B1208 352 -> 48 s, same
result. Memory of the `on` runs of the gate is 3 to 9 times that of `off` (AU439145: 5.4 GB against 0.6 GB). Open.

**Blind gate, first run: NOT MET** (`holdout_1`). Hidden rung of NO3B1208 1.138 times worse (allowed 1.05); depth guard on NO3B1208__NO5D1211 1.083 (allowed 1.02).
There 65 of 94 moved soundings got better, but three missed by up to 171 m to the deep side: a channel of 5.8 km had one sounding, 248 m, and the bed
carried it to the end. Fixed by a rule of #255: past the outermost soundings a depth holds for one width.
**The second run is no longer blind for this rule**: the gate showed the fault. The rule has no fitted number, but the evidence is weaker for it.

**Second and third run: NOT MET** (NO3B1208 1.068, then 1.065 after the next fix).

**A bed is a breakline, not an isobath** (`fc61548`): its edges stayed in the constraints after triangulation, and the solver and the confidence layer took them for
charted lines.

## 2026-12-25 — looking at the maps instead of the table

The table was green on 8T62B201 (+0.05 m) while the map was plainly wrong. All charts that the bed changes were then drawn, the places with the largest change first.
What the pictures showed and the table did not:

| Place | Fault | Cause | Now |
|---|---|---|---|
| 8T62B201, moat and ditch | 115 edges from shore to shore stay once the bed is laid piecewise | the line is made of midpoints of such edges, so it touches them; only proper crossings were counted | touching counts; 0 left |
| 8T62B201, fort | 2.6 m of water on land | a small island is left out of the ring at a coarse scale and the line ran over it | the line keeps to the water along its own banks |
| 8T62B201 | the same water taken for two channels | a 4 m pair spans several 0 m pairs and is nobody's inner pair | all channels are used, the deepest first; each edge is cut once |
| NO5D1211, narrows | 14.8 m between soundings of 5 and 6 m | soundings shallower than the walls were thrown away, though they say the channel is not there | they stop the bed |
| RU5NTL01, slip behind a quay | 8 m beside a sounding of 0.2 m | depth carried one width of the basin into a slip of a tenth of it | the smaller width counts |
| AU5HAS01, fork | a dam between the bed and the 5 m line | the vertex between them had no depth | not deeper than the inner line, but told |
| GR4APP12 | slivers along edges of 60 m | the line had only vertices needed for its shape | steps of a quarter of the width |
| test, inner channel at one wall | the outer line levels the slope between the wall and the inner line | that edge was counted as a dam | an edge between the two sides of the level is a slope |

A bed is now laid piece by piece, only across edges that dam the channel, and is never below the soundings on either side of it.

Hidden soundings (every 8th, 8 folds, `off -> on`, mean error in m): AU5HIN01 2.24 -> 0.89, AU5HAS01 1.25 -> 1.10, US5BALAD 0.48 -> 0.35, US5BALAE 0.84 -> 0.85, JP54MOND
0.75 -> 0.71, US5BALAF 0.36 -> 0.30, RU5NTL01 2.16 -> 2.11, NO5D1211 2.87 -> 2.87, NO5D1311 3.30 -> 3.00, 8T62B201 1.63 -> 1.61. Edges from wall to wall: 405, 240, 0, 0, 0,
110, 122, 228, 4, 226 before; 2 on US5BALAF, 2 on RU5NTL01 and none elsewhere after.

**What the shape axis of the gate does not see.** It measures from the rebuilt hidden isobath to the true one, never back. A surface that leaves a piece of the isobath out
is not charged for it. On NO3B1208 the way back improves (149 -> 144 m) while the axis gets worse (57.0 -> 59.4 m). The rule is frozen and was not changed; both are reported.

**The gate on `d8c2385`**: MET against the plain TIN (shape 0.922, upper end 0.992, no chart above +5 %, guard 1.012). Against the old product shape 1.0008, but one depth cell
was over the guard: NO3B1208__NO5D1311 1.022. Two soundings off the tip of a deep isobath had got shallower (110 m: 70 -> 51). An end of the line without depth reached out onto the
slope between the isobath and a sounding of 59 m and changed the triangles there. A bed is now kept off slopes that the chart has, unless it cuts an edge from wall to wall.
That cell: rmse 18.685 m, the old product 18.688 m.

**Bends.** Merwade & Maidment (2004, TWDB 2003483002) place the thalweg from the radius of curvature of the bank: t* = 0.087 ln r - 0.32 and -0.076 ln r + 1.21, r in metres, fitted to one reach of
the Brazos about 60 m wide. Not used: the numbers belong to that reach. Deutsch & Wang (1996, SPE 36514) also move the deepest point to the outer bank by curvature. Here an inner isobath, where
there is one, moves the bed.

**Memory.** The levels of the channel search ran side by side and each of them its island scales: up to 32 triangulations of the chart at once. Now 8 over the whole process: US3EC08M 3.4 -> 2.2 GB,
same pairs, about the same time. The rest is the indexes of the chart per level (about 0.6 GB live with one triangulation) and what the allocator keeps.

**The gate on `31f53ad`** (`holdout/`): MET against the plain TIN (shape 0.922, upper end 0.991, guard 1.002). Against the old product shape 1.0005 and no depth cell worse than 1.0000. Entry in `DECISIONS.md`.

## 2026-12-25 — cross-review by SWE 2.1

| Finding | Verdict |
|---|---|
| A free node on a charted line splits it, and the pieces were forgotten together with the bed edges | confirmed, fixed: an edge belongs to the chart if it runs along a charted constraint |
| A bed edge between two charted nodes was left out | confirmed, fixed |
| Support points of the frame were read as soundings | confirmed, fixed |
| On an edge of the mesh the answer depended on the last search | confirmed, fixed: all faces at the place count |
| A chart with depth areas and no isobaths gets no channels | true and kept: #255 does not read DEPARE by rule; such a chart keeps the surface it had |
| `maxFreeNodes` does not limit beds | true: it sets the density of the mesh; the description says so now |
| The target is lost where a bed vertex falls on a free node | confirmed, fixed |
| `delaunay` drops a thin quadrilateral | confirmed, older than this branch: #260 |

The numbers on the ten charts did not change by any of these fixes. Each has a test that fails without it.

**Second look (SWE 2.1, `31f53ad..cf88979`).** One defect left: a bed that runs exactly along a quay made the triangulation report that edge twice, and the copy without the
wall flag could win. Doubled edges are merged now and a wall stays a wall; the test fails without it. The rest was found sound.

**The gate on `311fe05`** (`holdout/`): same verdicts and same numbers to three places. The quay fix came after it; it leaves the output of AU5HIN01, AU5HAS01, US5BALAF, RU5NTL01,
8T62B201 and JP54MOND byte-identical, so the gate was not run again.
