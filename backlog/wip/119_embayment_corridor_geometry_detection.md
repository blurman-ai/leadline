# 119 — Embayment/corridor geometry: detect the water compartments that can carry an expected channel axis

- Stage: 4 product surface (geomorph research)
- Module: GEOMORPH
- Complexity: hard (split below; geometry only, no depth assignment)
- Start date: 2026-12-23 (started by Devin SWE-2.1 Max, continued by Claude Opus 5.6)
- Depends on: none for the detector; #118 consumes its output
- Touches: `src/geomorph/embayment.*`, `coast_headlands.*`, `water_mesh.*`, `water_reach.*`, `ring_topology.*`, `tools/embayment_probe.cpp`, `tools/plot_embayment.py`, `tests/embayment_test.cpp`, `tests/water_reach_test.cpp`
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
`coast_headlands.*`, `water_mesh.*`, `water_reach.*`, `ring_topology.*`; tools `embayment_probe`, `plot_embayment.py`;
[gate gallery](../../gates/119_embayment/GALLERY.md). It is not wired into the product. The ticket stays open for the
author's visual review.

**Length scale.** Everything is measured in *details*: 1/1000 of the charted extent (side of the square with the same
diagonal), about 1 mm on a sheet 1 m wide. Until the review of 90747b8 the unit was the median link, and the same bay
was found or lost depending on how densely it was digitized.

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
   - The banks may open by at most 90 degrees in total. An open end lies within 45 degrees of square to the channel.
   - Length counts only where both banks run along: at least 4 details and 1.2 widths; `Marked` from 2.5 widths.
   - Islands below 1, 2, 4... details are left out in turn, so a strait with an island and the passages beside it are
     both found. The island is a hole of the strait.
   - Most of a reach lies in depth areas, or both banks are charted coast. Only the extent of the areas is used.

**Gentle bends.** `shoreTurnDeg` tells how far the coast turns from one mouth end to the other: 0 for a straight coast,
180 for a semicircle. It is the larger of the arc through both mouth ends and the head (inscribed angle theorem) and of
the two side slopes. Below 90 degrees the two shores face the sea and not each other, and the bay is `Weak`. This is
the same 90 degrees that bounds the opening of a reach. Weak bays stay in the output; #118 can skip them.

A depth to width ratio cannot do this: a flat arc and a bay with steep sides can have the same ratio (test
`embayment_gentle_bend_is_weak_and_a_wide_bay_with_real_sides_is_not`). The semicircle test of UNCLOS Art. 10(2) would
make more than half of all bays weak, the author's target scene among them.

**Real charts** (Release probe, `before` = 90747b8; bays given as all / weak; reaches as all / marked / km marked):

| Chart | Bays before | Bays | Reaches | Corridors before | Corridors | Time before | Time |
|---|---:|---:|---:|---:|---:|---:|---:|
| AU5HIN01 | 66 | 127 / 45 | 10 / 6 / 4.4 | 0 | 0 | 0.06 s | 0.1 s |
| AU5HAS01 | 10 | 23 / 6 | 12 / 3 / 1.6 | 0 | 0 | 0.02 s | 0.1 s |
| GR4APP12 | 304 | 564 / 24 | 23 / 7 / 16.2 | 0 | 0 | 0.3 s | 1.2 s |
| NO5D1211 | 91 | 37 / 10 | 5 / 4 / 8.5 | 0 | 1 | 0.07 s | 0.1 s |
| US5BALAD | 0 | 2 / 1 | 1 / 0 / 0 | 2 | 2 | 0.03 s | 0.02 s |
| US3EC08M | 3372 | 3032 / 50 | 858 / 706 / 1895 | 0 | 0 | 12-15 s | 30-50 s |
| all 28 | 7134 | 8276 / 655 | 1687 / 1190 / 3158 | 52 | 57 | | |

Before, no chart had a reach. The AU5HIN01 river and the GR4APP12 strait (10.7 km) are both found.

- *Shallow bays.* AU5HIN01 has 40 bays with a depth below 0.15 of the width, 33 of them weak; all charts 563 and 423. The
  other 140 have steep sides or a jagged shore; samples of both classes were looked at, not all of them.
- *US3EC08M* stays at 3032 bays. Only 50 are weak: the number comes from the size of the chart and from nesting, not from
  gentle bends. A coarser detail is what reduces it (table below).
- *Digitizing density.* With every link of 15 charts split into three, 86 % of 3042 bays come back with the same mouth and
  their number changes by -2 %. With 90747b8 it was 51 % of 1880 bays, and 2.6 times as many bays. The rest differs
  because the split points are rounded to the grid and equal extrema resolve differently.
- *Independent check.* A script with Python integers compared 9963 bays and reaches of 27 charts with the raw charts: every
  ring edge is a chart edge or a reported closure, no closure crosses a shore, no hard line inside is unreported. The
  last part was skipped for 16 very large rings. Isobath corridors were not part of this run.

**Sensitivity** (27 charts without US3EC08M, the four bay columns also for US3EC08M where it was run):

| Setting | Bays | Weak | Reaches | Marked | km marked | US3EC08M bays / weak |
|---|---:|---:|---:|---:|---:|---:|
| **default** | 5244 | 605 | 829 | 484 | 1262 | 3032 / 50 |
| shore turn 60 | 5271 | 134 | | | | 3038 / 9 |
| shore turn 75 | 5266 | 341 | | | | |
| shore turn 105 | 5234 | 949 | | | | |
| shore turn 120 | 5225 | 1343 | | | | 3033 / 101 |
| shore turn 180 | 5201 | 2857 | | | | |
| extent / 250 | 1282 | 84 | 361 | 238 | 1010 | |
| extent / 500 | 2733 | 221 | 561 | 340 | 1146 | 1715 / 18 |
| extent / 2000 | 8812 | 1301 | 1180 | 678 | 1345 | 4634 / 149 |
| extent / 4000 | 12781 | 2582 | 1500 | 791 | 1369 | |
| bank flare 60 / 120 | | | 739 / 869 | 439 / 490 | 1121 / 1283 | |
| branch arc 2 / 5 | | | 972 / 707 | 501 / 442 | 1087 / 1330 | |
| fork width 0.3 / 0.7 | | | 808 / 851 | 479 / 501 | 1148 / 1549 | |
| elongation 1.0 / 2.0 | | | 897 / 598 | 484 / 486 | 1262 / 1269 | |

The number of weak bays grows steadily with the angle: there is no gap in the data, 90 is a geometric choice. The number
of bays follows the detail, so it is a resolution and not a property of the coast. The length of marked reaches is
stable, except for the fork width: above 0.5 reaches run on through real forks.

**What is still missed.**

- Water at a branch: the triangle where three reaches meet belongs to none of them.
- Pieces between two branches that are shorter than 1.2 widths or 4 details.
- A channel that changes its width more than threefold within one width is split there.
- 73 readings with an island across a side mouth, or with a vertex shared by both banks, are dropped (`unusableReachRings`,
  43 of them on US3EC08M). Often a finer island scale still has the reach; this was not counted.
- Channels with neither depth areas nor a coastline on both banks (`unchartedReaches`). Some of the 156 are notches in the
  chart limits and some may be real.
- Bays cut by the chart edge; bays shallower than one detail; coast without LNDARE and without soundings nearby.
- The basin between a pier and the coast is not a bay of its own: a pier is a barrier and not a coast.
- Isobath banks whose ends are far apart, or with open fragments of the same level between them.

**Known false or doubtful results.** The AU5HIN01 river does not stop at its mouth but runs on along the open coast to
(2000, 80), because the coasts open by less than 90 degrees. An isobath pair without depth evidence may bound a ridge
(interior `Unknown`). A bay that is also a channel is reported by both mechanisms.

**For #118.**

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

## Do NOT

No rasterized real charts. No depth interpolation and no surface modification in this ticket. No DRGARE/FAIRWY/depth-area membership as proof of a channel. No hidden per-chart constants. Do not turn a closed pit into a channel corridor merely because it is concave; pits/deeps are #251.
