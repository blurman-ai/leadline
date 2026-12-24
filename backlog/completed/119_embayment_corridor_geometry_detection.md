# 119 — Embayment/corridor geometry: detect the water compartments that can carry an expected channel axis

> **Closed 2026-12-25:** bays and corridors are detected from chart geometry (`src/geomorph/embayment.*`, `water_reach.*`; probe `embayment_probe`), reviewed twice by another model.
> State: library and probe. The product uses the water mesh of this work through #255 and #258; it does not write the bays themselves. Not in this ticket: the axis in a bay (#118), drawing (#253).

- Stage: 4 product surface (geomorph research)
- Module: GEOMORPH
- Complexity: hard (split below; geometry only, no depth assignment)
- Start date: 2026-12-23 (started by Devin SWE-2.1 Max, continued by Claude Opus 5.6)
- Depends on: none for the detector; #118 consumes its output
- Touches: `src/geomorph/embayment.*`, `coast_headlands.*`, `water_mesh.*`, `water_reach.*`, `water_junction.*`, `shore_turn.*`, `shore_crossings.*`, `ring_topology.*`, `tools/embayment_probe.cpp`, `tools/plot_embayment.py`, `tests/embayment_test.cpp`, `tests/water_reach_test.cpp`
- Relates: #238 (source-supported channel axes), #251 (bank/pit objects), #226/#234 (parked region-classifier research), `docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md` §B–C
- Supersedes: the original 2026-07 #119 “non-DRGARE navigation channel” scope. The DRGARE/FAIRWY retune was retracted in #233; this ticket is chart-geometry detection, not use of navigation object classes as truth.

## Question

Which parts of the chart are objectively an **embayment** or an **elongated water corridor** whose shape can carry an expected channel axis — especially a bay whose interior has no soundings and no directly entering isobath?

The author’s target case is not “an empty triangle”. It is a bounded water compartment with geometry: a coastline/land boundary, a mouth or outer closure, a bay-head direction, sometimes islands/holes and sometimes nested sub-bays. Without that object, a skeleton or centreline has no meaningful endpoints and no opposite banks.

## Why now

Author steer, 2026-12-23: expected thalwegs must be reconstructed **particularly where a bay is closed off from the isobath directly**. Current code cannot do this:

- `thalwegFromChart` / `contourSkeleton` work from contour-derived flat pockets; coastline walls do not act as contour vertices, so an evidence-empty bay bounded mainly by land/coastline is outside the method.
- #238 detects axes from depth evidence on an internal analysis grid; it cannot infer a geometric axis where depth evidence is absent.
- The old #119 corridor formulation was tied to non-DRGARE navigation channels. The needed object is broader and more basic: water-compartment/corridor geometry, regardless of whether it is a navigation channel.

## Evidence base

Read `docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md` §B–C before choosing a mechanism. Public precedents include coastline angularity/headland-edge extraction (Swirad & Rees 2015, exact supplementary code), epsilon-convex coastal-bend hierarchy (ICEDAP 2023), water-polygon boundary segmentation/base points (BPSplit 2020), and the older near-parallel-isobath corridor idea from the original #119. The ticket does **not** prescribe one method; the choice must be justified by fixtures.

## Scope

Produce a deterministic, chart-only, vector/TIN-native candidate representation along these lines (names may change during implementation):

```cpp
enum class WaterCompartmentKind { Embayment, OpenCorridor, FlatPocket, JunctionNetwork };

struct WaterCompartment {
  WaterCompartmentKind kind;
  // boundary provenance: coastline/land segments, DEPARE/contour boundary segments, wall segments
  // mouth/open closure and head/inflow/outflow/base points with provenance
  // holes/islands, width/area/elongation, parent/child scale relation if present
  double confidence;
};
```

The detector may use coastline/land geometry, DEPARE extent/brackets, contour topology and chart scale/spacing. It must not use DRGARE/FAIRWY as landform truth and must not rasterize real charts. It may use exact predicates and integer-grid topology. Any scale threshold must be derived from chart spacing or an explicit scale hierarchy, not tuned per chart.

## Work split

1. **Geometry object and invariants.** Build the compartment representation and deterministic debug export. First fixture: one concave bay with no soundings and no internal positive isobath; detect it once, with stable mouth endpoints and head direction.
2. **Candidate mechanisms.** Compare at least a coastline/boundary-shape detector and a corridor/flat-pocket detector on open fixtures. Keep mechanisms separable; do not bake an untested hybrid into production.
3. **Topology cases.** Forked inlet, island/hole, nested bay, and a corridor bounded by near-parallel isobaths. Record parent/child or branch structure where the geometry supports it.
4. **Negative controls.** Straight/open coastline, featureless flat shelf, closed pit/basin, wall-base pocket. These must not automatically become channel corridors merely because they contain flat water.
5. **Real-chart screen.** Run on at least two available real ENC fixtures/charts, export overlay gates, and record false positives/false negatives qualitatively without spending blind data.

## Definition of Done

- [x] A C++ detector or probe emits deterministic compartment candidates with boundary provenance, mouth/head/base points, holes and scale/shape measures.
- [x] Positive controls: evidence-empty bay, forked inlet, island/hole and near-parallel corridor are detected with correct topology.
- [x] Negative controls: open shelf/straight coast and closed depression do not yield spurious elongated channel compartments.
- [x] No candidate polyline or boundary crosses land, walls or holes under exact predicates; original chart vertices and depths are untouched.
- [x] A gate render shows polygon/boundary, mouth/head/base points and hierarchy on at least one synthetic bay and one real chart.
- [x] Chosen mechanism and rejected alternatives are recorded in this ticket with citations; any adopted terminology goes to `GLOSSARY.md`, any nontrivial public method to `DECISIONS.md` when implemented.
- [x] `ctest` green; `scripts/lint.sh` clean for touched files.

## State on 2026-12-23

The detector finds bays, isobath corridors and reaches between two shores. Code: `src/geomorph/embayment.*`,
`coast_headlands.*`, `shore_turn.*`, `water_mesh.*`, `water_reach.*`, `water_junction.*`, `shore_crossings.*`,
`ring_topology.*`; tools `embayment_probe`, `plot_embayment.py`;
[gate gallery](../../gates/119_embayment/GALLERY.md). It is not wired into the product. The ticket stays open for the
author's visual review.

**Length scale.** Everything is measured in *details*: 1/1000 of the charted extent (side of the square with the same
diagonal), about 1 mm on a sheet 1 m wide. Until the review of 90747b8 the unit was the median link, and the same bay
was found or lost depending on how densely it was digitized.

- *The detail limits the depth of a bay and the length of a reach, not the width of a mouth.* An inlet narrower than a
  detail but deeper than one is water that the chart shows, so it is kept, and marked, since its shores face each other. 1046
  of the 8261 bays are of this kind. A consumer that cannot use them compares `widthM` with `detailM` of the export.
- *Cropping or padding a chart moves the detail, and with it what is found.* This is accepted: the detail says what the
  sheet is drawn for, and the chart format carries no compilation scale to replace it. Whoever compares two cuts of one
  chart, or works on tiles, keeps the detail by scaling `detailsPerExtent` with the extent. Both rules are tests.

**Mechanisms, kept separate in the output.**

1. *Coast bend* (`CoastlineBend`). A headland is a seaward extremum of the turn of the coast over a window (Swirad & Rees
   2015), measured between points of the line and not between vertices. Windows double from half a detail to half the
   coast; each headland is followed down to the finest window (Witkin 1983) and put on the sharpest corner there. The
   closure must touch no wall or land. At least one detail and 0.08 of the mouth width deep. Overlaps: a marked bay goes
   before a weak one, then the larger one; nested bays need mouth widths 1.8 times apart.
2. *Isobath corridor* (`ContourCorridor`). Two consecutive open isobaths of one level, paired over their whole length.
   Depth areas vote by the length of bank they border, or else the soundings inside. Mostly shallower: refused as a
   ridge. A smaller shallow area: kept with interior `Mixed`. No depth evidence: kept only inside the charted extent.
3. *Opposite shores* (`OppositeShores`): rivers, straits, arms. A constrained Delaunay triangulation of the shore
   vertices alone; every free edge is a line of sight between two shores (Prasad 1997; Lewandowicz & Flisek 2020).
   - A side of a triangle leads on if the shore behind it is at least 3 times the chord: a pocket as deep as wide.
   - Where three sides lead on, the water branches. All reaches end there, unless the third side is narrower than half
     the second: that is a side mouth and the main reach passes it.
     A square island end or a regular bank puts four or more vertices on one circle, and then the triangulation may
     draw either diagonal. The rule therefore applies to the whole cell of triangles on that circle.
   - The banks may open by at most 90 degrees in total.
   - *Mouth.* An end that leads to no other reach is moved back until the chord is at most sqrt(2) times the shortest way
     across from either of its ends, that is within 45 degrees of square to both banks. The banks are looked at over one
     chord length back. Past the cape where one bank ends, chords from the cape swing down the other coast and fail this.
     The end then goes to the shortest chord from that cape. A funnel keeps all of its length: its chords stay square.
   - *Junction.* Triangles that branch, and pieces between them too short for a reach, form a junction when all their
     sides but one lead to reaches. A creek that ends at the side mouth of a river, and two ends that touch, are junctions
     without water of their own.
   - Length counts only where both banks run along: at least 4 details and 1.2 widths; `Marked` from 2.5 widths.
   - Islands below 1, 2, 4... details are left out in turn, so a strait with an island and the passages beside it are
     both found. The island is a hole of the strait. Of readings with the same islands the finest one stays.
   - Two shores that cross cannot be triangulated. The shorter one, or a line that crosses itself, is left out and listed
     in `rejectedShores` with the line it crosses. It is still a hard line, a hole or a barrier. No real chart has one.
   - Most of a reach lies in depth areas, or both banks are charted coast. Only the extent of the areas is used.

**Gentle bends.** `shoreTurnDeg` is how far the shore turns from its steepest way into the land to its steepest way out:
0 for a straight coast, 180 for a semicircle or two parallel sides, more for a bay that widens inside. The direction at a
place is that of the chord over a quarter of the mouth width along the shore. Coves narrower than that quarter are closed at
their mouths first, so that a step or an inlet in the back of a bend does not count as a side of the bend. Below 90 degrees
the two shores face the sea and not each other, and the bay is `Weak`. This is the same 90 degrees that bounds the opening
of a reach. Weak bays stay in the output; #118 can skip them.

The measure before took the larger of the inscribed angle at the head and the slopes at the head, the vertex farthest from
the mouth line. On a shallow bay with its head near one end this gave 119 degrees for a coast that turns by 45. The direction
exactly at the mouth ends is no better: it makes the author's target bay weak (82 degrees), because its capes are rounded. With
the window the target has 109 degrees and stays marked.

*Bays among bays.* `insideReach` is the smallest reach that contains the whole bay, `baysAround` counts the larger bays around
it, and `widthShare` is its mouth width over that of the narrowest of them. Nothing is dropped.

A depth to width ratio cannot do this: a flat arc and a bay with steep sides can have the same ratio (test
`embayment_gentle_bend_is_weak_and_a_wide_bay_with_real_sides_is_not`). The semicircle test of UNCLOS Art. 10(2) would
make more than half of all bays weak, the author's target scene among them.

**Real charts** (Release probe, `before` = 8006d13). Bays: all / marked. Marked bays now: inside a reach / not in a reach but
inside another bay / neither. Reaches: all / marked / km marked. Unlinked: ends that do lead to a junction, but to one that
was read at another island scale.

| Chart | Bays before | Bays | Marked: reach / nested / rest | Reaches before | Reaches | Junctions | Unlinked |
|---|---:|---:|---:|---:|---:|---:|---:|
| 8T62B201 | 57 / 38 | 57 / 24 | 15 / 6 / 3 | 25 / 19 / 35.0 | 24 / 19 / 34.3 | 16 | 0 |
| 8T62BD06 | 9 / 9 | 9 / 2 | 2 / 0 / 0 | 9 / 9 / 7.4 | 9 / 9 / 7.3 | 6 | 0 |
| AU439145 | 259 / 211 | 256 / 131 | 71 / 44 / 16 | 24 / 17 / 108.5 | 24 / 18 / 107.4 | 17 | 1 |
| AU5CPT01 | 3 / 2 | 3 / 2 | 0 / 1 / 1 | 3 / 2 / 0.0 | 2 / 2 / 0.0 | 0 | 0 |
| AU5HAS01 | 23 / 17 | 23 / 9 | 5 / 0 / 4 | 12 / 3 / 1.6 | 11 / 3 / 1.5 | 4 | 0 |
| AU5HIN01 | 127 / 82 | 128 / 44 | 24 / 17 / 3 | 10 / 6 / 4.4 | 9 / 6 / 4.2 | 3 | 0 |
| GR3CFQQK | 788 / 718 | 783 / 540 | 259 / 224 / 57 | 43 / 19 / 98.0 | 41 / 19 / 94.9 | 11 | 1 |
| GR4APP12 | 564 / 540 | 568 / 444 | 102 / 280 / 62 | 23 / 7 / 16.2 | 22 / 7 / 15.3 | 5 | 0 |
| GR5QQK01 | 150 / 92 | 150 / 55 | 16 / 26 / 13 | 6 / 3 / 2.3 | 6 / 2 / 2.1 | 2 | 0 |
| GR5QQK08 | 158 / 124 | 158 / 77 | 26 / 37 / 14 | 27 / 9 / 6.2 | 27 / 9 / 6.1 | 8 | 1 |
| GR5V6K02 | 61 / 47 | 61 / 35 | 1 / 32 / 2 | 4 / 0 / 0.0 | 4 / 0 / 0.0 | 3 | 0 |
| GR5V6K03 | 272 / 222 | 271 / 149 | 77 / 57 / 15 | 8 / 1 / 9.0 | 7 / 1 / 8.8 | 0 | 0 |
| JP34NC8G | 598 / 553 | 594 / 445 | 178 / 171 / 96 | 86 / 44 / 112.6 | 81 / 44 / 104.9 | 22 | 10 |
| JP44MONC | 47 / 43 | 47 / 25 | 4 / 11 / 10 | 25 / 13 / 12.6 | 24 / 13 / 11.8 | 7 | 0 |
| JP54MONC | 0 / 0 | 0 / 0 | 0 / 0 / 0 | 8 / 4 / 1.3 | 8 / 3 / 0.7 | 1 | 0 |
| JP54MOND | 0 / 0 | 0 / 0 | 0 / 0 / 0 | 0 / 0 / 0.0 | 0 / 0 / 0.0 | 0 | 0 |
| JP54NC8H | 219 / 182 | 220 / 113 | 42 / 44 / 27 | 22 / 5 / 6.6 | 19 / 5 / 6.1 | 7 | 0 |
| JP54NC8J | 88 / 67 | 88 / 37 | 3 / 16 / 18 | 18 / 9 / 3.8 | 17 / 8 / 3.5 | 9 | 0 |
| NO3B1208 | 1023 / 968 | 1019 / 819 | 424 / 231 / 164 | 307 / 215 / 778.6 | 297 / 209 / 732.4 | 134 | 28 |
| NO5D1211 | 37 / 27 | 37 / 17 | 15 / 2 / 0 | 5 / 4 / 8.5 | 5 / 4 / 8.0 | 1 | 0 |
| NO5D1311 | 35 / 24 | 33 / 18 | 12 / 4 / 2 | 13 / 8 / 6.3 | 13 / 7 / 4.8 | 5 | 0 |
| NO5E1209 | 423 / 408 | 424 / 342 | 191 / 78 / 73 | 91 / 47 / 6.9 | 87 / 45 / 6.5 | 43 | 5 |
| RU5NTL01 | 102 / 90 | 101 / 53 | 29 / 15 / 9 | 33 / 24 / 25.8 | 33 / 22 / 24.8 | 22 | 0 |
| US3EC08M | 3032 / 2982 | 3033 / 2823 | 750 / 1831 / 242 | 858 / 706 / 1895.4 | 835 / 690 / 1823.0 | 312 | 14 |
| US5BALAD | 2 / 1 | 2 / 1 | 1 / 0 / 0 | 1 / 0 / 0.0 | 1 / 1 / 0.2 | 0 | 0 |
| US5BALAE | 1 / 1 | 1 / 0 | 0 / 0 / 0 | 0 / 0 / 0.0 | 0 / 0 / 0.0 | 0 | 0 |
| US5BALAF | 198 / 173 | 195 / 104 | 53 / 39 / 12 | 26 / 16 / 10.4 | 26 / 16 / 10.4 | 8 | 1 |
| trench_80 | 0 / 0 | 0 / 0 | 0 / 0 / 0 | 0 / 0 / 0.0 | 0 / 0 / 0.0 | 0 | 0 |
| **all 28** | 8276 / 7621 | 8261 / 6309 | 2300 / 3166 / 843 | 1687 / 1190 / 3157.6 | 1632 / 1162 / 3019.1 | 646 | 61 |

- *AU5HIN01.* The main reach ends between the capes (1745, 1770) and (1575, 715); before it ran on to (2000, 80). Of the bays
  on the nearly straight north-east coast only a real notch 37 m wide and 38 m deep, with the cove around it, and one of
  61 m at the chart edge are marked. Three marked bays lie neither in a reach nor in a bay.
- *Reach length* falls by 4.4 %: mouths moved back from the open coast, and water at forks that now belongs to a junction.
- *US3EC08M* keeps 2823 of 2982 marked bays. The number comes from the size of the chart and from nesting: 242 are neither in
  a reach nor in another bay. It takes 14 s instead of 31 s. Each island scale needs a triangulation of its own; they
  now run on up to 8 threads. The processor time is the same as before.
- *Independent check of the junctions.* On all 28 charts every end of a junction is the closure of its reach, seen from the
  other side, no junction overlaps a reach that ends at it, and no shore inside is unreported.
- *Turned charts.* The scene `river_island_fork` gives the same lengths and widths in all eight orientations.
- *Checked at 90747b8 and 8006d13, not repeated:* with every link of 15 charts split into three, 86 % of 3042 bays come back
  with the same mouth; ring edges of 27 charts compared with the raw charts by a script with Python integers.

**Sensitivity** (27 charts without US3EC08M):

| Setting | Bays | Marked | Reaches | Marked | km marked | Junctions |
|---|---:|---:|---:|---:|---:|---:|
| **default** | 5228 | 3486 | 797 | 472 | 1196 | 334 |
| shore turn 60 / 75 | 5255 / 5234 | 4501 / 3993 | | | | |
| shore turn 105 / 120 | 5222 / 5212 | 3054 / 2624 | | | | |
| side window 1/8 / 1/2 | 5261 / 5214 | 4233 / 2238 | | | | |
| extent / 250 | 1279 | 1006 | 345 | 232 | 968 | 143 |
| extent / 500 | 2723 | 2008 | 544 | 332 | 1090 | 223 |
| extent / 2000 | 8780 | 5223 | 1118 | 654 | 1272 | 500 |
| extent / 4000 | 12788 | 6410 | 1422 | 773 | 1299 | 624 |
| bank flare 60 / 120 | | | 729 / 821 | 429 / 481 | 1078 / 1229 | 281 / 362 |
| branch arc 2 / 5 | | | 924 / 680 | 494 / 427 | 1051 / 1239 | 357 / 308 |
| fork width 0.3 / 0.7 | | | 778 / 833 | 470 / 498 | 1098 / 1467 | 274 / 478 |
| elongation 1.0 / 2.0 | | | 859 / 576 | 472 / 475 | 1193 / 1188 | 373 / 219 |

The number of weak bays grows steadily with the angle and with the side window: there is no gap in the data. 90 degrees is a
geometric choice. A quarter of the mouth width is a choice as well, and not a neutral one: half of it or twice as much moves
about a fifth and a third of the marked bays. The number
of bays follows the detail, so it is a resolution and not a property of the coast. The length of marked reaches is
stable, except for the fork width: above 0.5 reaches run on through real forks.

**What is still missed.**

- 61 reach ends that lead to a fork seen only at another island scale (`unlinkedReachEnds`), 28 of them on NO3B1208.
- Forks where two of the three sides lead to no reach: no junction is made, the reach there just ends.
- A river whose mouth has a rounded cape on one side only, and opens by less than 90 degrees, may still end some way outside.
- A channel that changes its width more than threefold within one width is split there.
- 91 readings with an island across a side mouth, or with a vertex shared by both banks, are dropped (`unusableReachRings`).
  Often a finer island scale still has the reach; this was not counted.
- Channels with neither depth areas nor a coastline on both banks (`unchartedReaches`). Some of the 165 are notches in the
  chart limits and some may be real.
- Bays cut by the chart edge; bays shallower than one detail; coast without LNDARE and without soundings nearby.
- The basin between a pier and the coast is not a bay of its own: a pier is a barrier and not a coast.
- Isobath banks whose ends are far apart, or with open fragments of the same level between them.

**Known false or doubtful results.** An isobath pair without depth evidence may bound a ridge
(interior `Unknown`). A bay that is also a channel is reported by both mechanisms.

**For #118.**

- *Forks.* `junctions` lists each place where reaches meet. `ends` gives, per end, the compartment, the index of its closure and
  the two points; the points are the same as those of the closure. `boundary` is the water between the ends, with `holes`
  and `barriers`; join the axes inside it. An empty `boundary` means that the ends coincide: join them on the shared line.
- An end with `through` belongs to a reach that does not stop there, such as the river around an island: its axis passes, and
  the others branch off. An end with `compartment` -1 is water without a reach: start or stop an axis there, do not join.
- *Closures.* `role` is `OpenEnd` (a mouth or the chart edge: the axis ends here), `Junction` (go on in `junctions[junction]`),
  `SideMouth` (a creek or gap in a bank: no axis end) or `Mouth` (bay). A side mouth that a creek joins names the junction too.
- An open end is square to the channel within 45 degrees, so the axis may leave through its middle. It does not say what lies
  outside: open sea, the chart edge, or a fork counted in `unlinkedReachEnds`.
- Skip marked bays with `insideReach` >= 0 or a small `widthShare` if only separate bays are wanted.
- `rejectedShores` not empty: the chart contradicts itself there, do not draw an axis across those lines.
- Boundary parts follow the counter-clockwise ring and point to chart objects. `banks` are index ranges of the ring. In
  `closures` the open ends come first, then the side mouths. Closure ends follow the ring, not the digitizing direction.
- `vertexIndex` is a vertex only on walls. For contours and land areas it is a segment that ends at the point.
- Skip weak bays. Do not skip a weak reach that joins marked ones: AU5HIN01 has one inside its river.
- `holes` with `attached` are land that touches the shore, `barriers` are piers and other loose hard lines. `divided`
  says that they cut the water, so an axis cannot simply run through. `areaM2` is without the holes.
- A head is the vertex farthest from the mouth line, not the farthest along the water. Corridors with two open ends have
  no head. Arms of a fork are `adjacent` siblings.
- `confidence` is an uncalibrated shape score. `JunctionNetwork` and DEPARE boundaries from the sketch are not produced.

**Review of 90747b8 (Savant).** M1, M2, L2, L3, L4, L5 fixed; L1 changed to a flag. The scenes `nested_n400` to `n500` of the
review give nothing because their coast runs back over itself: no ring there is simple.

**Second review, of 8006d13 (Savant).** Every finding was reproduced. Forks, mouths, false bays, default rules, frame margin,
crossing shores: fixed. Island passages of 77.3 and 70.0 m: fixed, but the cause was not the splitting of runs. Four shore
vertices on one circle let the triangulation choose the diagonal, and with it the passage that got the end triangle. Run time:
no rebuild was superfluous, since every scale has another shore; they run side by side now. Detail: decided and tested.

## Do NOT

No rasterized real charts. No depth interpolation and no surface modification in this ticket. No DRGARE/FAIRWY/depth-area membership as proof of a channel. No hidden per-chart constants. Do not turn a closed pit into a channel corridor merely because it is concave; pits/deeps are #251.
