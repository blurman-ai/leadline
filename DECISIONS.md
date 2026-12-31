# DECISIONS

Decision log. Each entry: date, decision, **public source**, reason. A method without a
public source is not accepted (clean-room, AGENTS.md §1) — a stop is placed instead of an entry.

## 2027-01-01 — The headland rule reads the bend over the width of the strip; hold-out of #314 (#316)

**Decision.** In the product by default. The headland rule P3 (`planCurvGain`, still -0.5) reads the turn of an isobath between the places one strip
width away along the line on either side, not between the two chart sides at the vertex (`line_bend.*`). The width is the median way from the
line to the next chart object, by length of line. No number is new. Charted points do not move. The mesh change of #314 stays.

**Why.** The turn at one vertex gets smaller the finer a line is digitised, and more so since the mesh puts vertices of its own on charted lines
(#301), where the turn is nothing. The same headland got a weaker rule on a better chart.

**Hold-out gate (#161).** 12 frozen pairs, 7 coarse charts, `backlog/claude/316/holdout/`. Mean distance of the rebuilt hidden isobath to the
true one, and back; below 1 is better. Depth is the RMSE at the soundings of the detailed charts, ten pairs.

| change | shape, 95 % interval | charts better / worse | worst chart | way back | depth, worst pair |
|---|---|---|---|---|---|
| #314, finer cells at tight gaps | 1.0009 (0.9963 to 1.0052) | 4 / 3 | 1.0087 | 1.0018 | 0.9983, 1.0084 |
| P3 read wide against P3 as it was | 0.9976 (0.9942 to 1.0002) | 5 / 2 | 1.0021 | 0.9962 | 0.9985, 1.0010 |
| no P3 against P3 as it was | 1.0012 (0.9984 to 1.0050) | 3 / 4 | 1.0112 | 1.0030 | 1.0012, 1.0059 |
| P3 read wide against no P3 | 0.9964 (0.9894 to 1.0016) | 5 / 2 | 1.0066 | 0.9932 | 0.9974, 1.0020 |

By the strict rule (upper end of the interval below 1) none is MET. P3 read wide misses it by 0.0002, with no chart worse by more than 0.7 % and
no depth cell over the tripwire. It is taken because it is not worse and gains on both ways and in depth; on the way back it beats no rule on all
7 charts. The gain is small, and two thirds of it is GR4APP12 (100.9 -> 99.8 m). One reading was tried, the one of the ticket; nothing was chosen by the gate.

**#314 is level.** Its worst way back, JP34NC8G (+1.8 %), is one place: the bed around (31700, 24100) is flat within a few centimetres of 20 m, the level of the
hidden isobath. The finer cells moved it by 3 cm (19.97 -> 20.00 m), so a rebuilt ring of 430 by 270 m is gone, and the true line beside it is now some
1000 m from the next rebuilt one. Four squares of 2 km hold 5.4 of the 6.5 m. A level through a flat bed, not a worse bed.
The turns of the rebuilt isobath fall on all 7 charts (1.7 % in the mean).

**Against the plain TIN** all variants are NOT MET, the state before #314 too (0.923, interval to 1.016, GR3CFQQK at +12 %); #280 had 0.918 and MET.
By rule J1 that is no bar, but the loss since #280 is real on GR3CFQQK (127.8 -> 146.8 m) and AU439145 (149.1 -> 159.8 m): #321.

**On the master of today** (with #317, which bends the faces and moves no vertex): GR4APP12 100.927 -> 99.787 m and back 110.699 -> 109.605 m, the same to the last digit as before it, depth RMSE 7.357 -> 7.287 m; JP34NC8G 357.320 -> 357.136 m.

**Go back if** a survey or a detailed chart shows that beds off headlands get worse with it.

**Public source.** The turn of a coast over a window along the line: Swirad & Rees (2015), as in #119. The rule itself is as in #159. The width of the strip as
the window is our own choice.

## 2026-12-31 — The bed bends at a charted isobath and does not break (#317)

**Decision.** In the product by default. (1) A vertex of a charted isobath with water on both sides has one slope across the line, not one for
each side: that of a monotone cubic through it, from the slopes and the lengths of both sides. (2) Where a charted line ends, its level
bounds the faces beside it too. The vertices and their depths are what they were. This replaces "one for each side of a charted line" of #288.

**Why.** The author saw the corner in a section of Lituya Bay. A charted line says how deep it is, and nothing about a break.

**Measured**, before -> after. Break: share of places on charted isobaths where the slopes 1 m to either side differ by more than half of the
larger one. Turns: 1 m isobaths down to 60 m, 10 m chords. Change: of the depth on a grid of 1500 cells; the median is 0 everywhere.

| chart | break | turns > 30 / 60 / 90 | change, 99 % / largest, m | pits | humps |
|---|---|---|---|---|---|
| US5AK1NB | 40 -> 18 % | 600/78/20 -> 623/71/19 | 0.26 / 3.46 | 1 -> 1 | 5 -> 5 |
| US5LMOEE | 74 -> 56 % | 133/21/11 -> 129/22/9 | 0.20 / 0.90 | 1 -> 1 | 0 -> 0 |
| US5SC1LO | 52 -> 27 % | 1555/321/110 -> 1568/319/108 | 0.16 / 0.76 | 7 -> 7 | 1 -> 1 |
| US4AK5IP | 54 -> 28 % | 3657/414/91 -> 4025/378/78 | 2.91 / 15.92 | 34 -> 34 | 33 -> 32 |
| US4AK5RJ | 55 -> 29 % | 5135/594/130 -> 5558/585/129 | 1.39 / 16.00 | 79 -> 79 | 99 -> 90 |

The largest changes lie on steep banks between two charted isobaths: a straight ramp is now an S between the same two levels.

**Hold-out (#161), two pairs of twelve.** GR4APP12 against 1794 soundings of GR5V6K03: RMSE 7.350 -> 7.357 m. JP44MONC, hidden 5 m isobath: the
same to the last digit. Processor time of an export: mean of two runs on a busy
machine: US5AK1NB 34.5 -> 37.7 s, US5LMOEE 27.4 -> 26.9 s, US5SC1LO 59.3 -> 60.0 s.

**The price.** Turns of 30 to 60 degrees grow by 12 % on US4AK5IP, most of them 10 to 40 m from charted lines, and by 10 % on US4AK5RJ;
those over 90 fall by 14 and 1 %.

**Tried and not taken.** No hinge at the charted lines in the solve (#195 asked the same): it brings half of the false trough behind the
shelf break back and moves half of all depths.

**Not done.** The other ten hold-out pairs.

**Go back if** a chart shows a pit, a hump or a depth past a charted level beside an isobath that it did not show before.

**Public source.** Fritsch & Butland (1984), *SIAM J. Sci. Stat. Comput.* 5(2):300-304: end slopes of a monotone cubic from uneven intervals.

## 2026-12-31 — A confidence number without classes for continuous maps (#315)

**Decision (author: no sharp border between the zones).** The export carries `_SUPPORT = exp(-(d / W)^2)` beside the classed number of #257: d the
distance to the nearest charted sounding or isobath of the same water, W the reference width of the chart. A continuous map is coloured by it.

**Reason.** The number of #257 has a third of the scale for each class and so jumps at every border; averaging the picture only hid that. The classes
stay: they say what a depth rests on, and no route or depth depends on the new number.

**Public source.** Amante & Eakins (2016): uncertainty of interpolated bathymetry grows with the distance to the nearest depth. The Gaussian is the one
already used for "how far the data hold" in #171.

**Between the vertices.** The scenes for the web client add midpoints of edges where the straight line between two vertices is off by more than 0.05. The longest
edge of a triangle is halved, which ends for any triangle: Rivara (1984), *Algorithms for refining triangular grids suitable for adaptive and multigrid techniques*,
Int. J. Numer. Methods Eng. 20, 745–756. Only the colour uses them; the surface and its depths stay as they are.

**Rollback condition.** If hidden soundings show no larger error at low support than at high support, call it distance and not confidence.

## 2026-12-30 — #264 closes; isobaths at real quays go to #311

**Decision (author).** #264 is closed with six of its seven acceptance boxes met and its work integrated into `master`.
The seventh, "no bundle and no zigzag of isobaths at RU5NTL01 and 8T62B201", is not met and becomes #311.

**Reason.** The vertical wall, the full depth beside it, the exports and the hold-out are done and are needed by the
film (#259, #310). The remaining defect is in how isobaths meet a wall and has its own cause to find.

**Evidence.** `reports/264_VERTICAL_QUAYS.md`: contours reach the quays; close parallel lines and hooks remain in the
RU5NTL01 port crop.

**Rollback condition.** None: this moves a criterion between tickets and changes no code.

## 2026-12-29 — Water level and tidal windows in the route appraisal (#309)

**Decision.**
1. Clearance = depth at chart datum + height of the water above chart datum − draught − margin, in all three modes. The
   level is 0 by default. Confidence does not depend on it.
2. A route exists at a level exactly when the route with the deepest shallowest face has clearance there. One search
   (maximum-capacity path) gives that face, and the windows are the times when the tide stands high enough.
3. The user names the sounding datum of the chart. A curve above another datum is refused, not converted: charts of this
   project carry no datum.
4. Between samples the height is read on the chord, and samples more than an hour apart are refused. For a semidiurnal
   tide of 5 m range the chord is at most 0.08 m off at one hour and 0.001 m at six minutes.
5. Route controls stand outside `groups` in `leadline params --json`, because the web client sends every group back as
   parameters of the surface.

**Sources.** Admiralty, [Understanding ECDIS: beyond the default 30 m safety contour](https://www.admiralty.co.uk/understanding-ecdis-beyond-default-30m-safety-contour):
"Safety depth = (draught + UKC + dynamic factors*) - height of tide". Margin: PIANC Report 121 (2014), as before.
MLLW: "Nautical Chart Datum for all U.S. coastal waters",
[NOAA CO-OPS API](https://api.tidesandcurrents.noaa.gov/api/prod/). Search: Pollack, M. (1960), "The Maximum Capacity
Through a Network", *Operations Research* 8(5):733-736. The use over TIN faces is ours.

**Evidence.** On US5KTNHD level 0 gives the face files and the summary of the previous version byte for byte, apart from
the new `water_level_m` field. Windows on the Cooper River: `backlog/completed/309_tide_window_appraisal.md`.

**Rollback condition.** Drop the hour limit if a better rule between high and low waters is adopted.

## 2026-12-29 — Lab-only code leaves the product library (#306)

**Decision (author).** `leadline_lab` now owns `embayment`, `coast_headlands`, `shore_turn`, `strip_bench`,
`upscale_audit`, `geometry_snapshot` and `faces_csv`. Tests and labs still build and run them.

The product used three small functions from these files. They moved unchanged:
- `holdOutLevel` to `validate/holdout`, and the line deviation measure to `validate/line_deviation`. The compute
  service reports hold-out numbers with them.
- `upscaleRefineParams` to `interpolate/refine`, for the viewer export.

`export/tension_recompute` stays in the product. The compute service runs on it. The list in #305 named it as unused
because that measurement left the service worker out.

**Evidence.** All tests pass and all labs link. `densify` output on two chart fixtures is byte-identical apart from
the version in the header. The product library shrinks from 2127 to 1913 KB of code, and every object file in it is
linked into at least one product binary.

**Rollback condition.** Move a module back when product code needs it.

## 2026-12-29 — The push gate builds with -O1 and runs the cases in parallel (#305)

**Problem.** The gate built `Debug` (`-O0 -g`) and ran 1009 cases in one process: 180 to 480 s of tests on the
20-thread box, over 30 minutes on a two-core one. A gate that slow invites `--no-verify` (see 2026-06-23).

**Decision (author asked for build plus tests within five minutes).**
- `pre-push` builds in `build/check` with `-O1`. `NDEBUG` is not set, so asserts still run.
- `ctest` runs `leadline_tests --jobs 0`: one process per hardware thread, each with a private working and
  scratch directory. It fails if a case fails, a worker dies or any registered case did not finish.
- `LEADLINE_PCH` (off by default) precompiles standard headers for the edit loop. Gates and CI build without it.

**Evidence.** On the 20-thread box a cold build takes 28 s and all cases 15 s. Serial and parallel runs report the
same result for all 1009 cases. The precompiled header cuts a cold build from 46 to 33 s.

**What is lost.** The push gate no longer runs `-O0` code. The CI `Debug` lane still does, on manual dispatch.

**Rollback condition.** Return `pre-push` to `Debug` if a defect reaches `master` that `-O0` catches and `-O1` does not,
or if a case passes in parallel and fails serially.

## 2026-12-28 — The floor of a dredged lane does not reach past the charted lines; the bed is no crease (#303)

**Decision.** Three changes in the default `tension` surface; no parameter and no new constant.
1. The floor of an area dredged to one depth holds a computed vertex only within the bracket of the charted lines and soundings
   around it. This takes back `1873449b` (#259, 2026-12-27), which let it pass the bracket.
2. A channel bed reads the soundings of the pairs in which its channel goes on, and its line is led through the wedge between two
   pairs, if the wedge is no longer than the channel is wide.
3. The surface runs round over a bed. The crease of #258 on the bed is gone.

**Why.** On US5LMOEE the dredged lanes (5.8 to 6.1 m) are narrower than the mesh is wide, and the soundings between them say 5.0 to
5.2 m. The bed went by the soundings and single vertices next to it by the lanes: a ridge with teeth, up to 0.90 m. Rule D4 says that
DRGARE is no evidence of a depth. Without the floor a false shelf of 3.60 m showed for 1.8 km, which the floor had covered: that is
change 2. A crease on a computed line, with vertices at uneven distances beside it, is a row of teeth: change 3.

**Measured.** US5LMOEE, 0.6 / 9: vertices beside the target bed more than 0.2 m deeper than it 12 -> 0; corners of computed isobaths
without a charted cause over 30 / 45 / 60 / 90 degrees 296/207/159/109 -> 173/123/89/50. Other charts and the hold-out:
`backlog/completed/303_*`.

**Between soundings the bed is a little shallower.** On a synthetic curved channel with 6.0 m soundings every 400 m its mean is 5.61 m
(before 5.87); on US5LMOEE the mean bed is 0.04 m shallower. The author, 2026-12-28: this is right. The bottom there is not known, and
an error to the shallow side is better than one to the deep side.

**Tried and not taken.** No floor of dredged areas at all: the berth at a quay comes out at 5.3 to 7.7 m where it is dredged to 10 m
(`tension_surface_p4_harbour_quay_wall_berth`). A bound on the vertices beside the bed by the bed: 14 -> 12 bad vertices only.

**At a quay the dredged depth counts.** The author, 2026-12-28: a quay is a vertical wall and has laws of its own; the bottom beside it is
deepened. So D4 does not take the floor of a dredged area away there.

**Public source.** IHO S-57 Object Catalogue (DRGARE, DRVAL1: the least depth in the area). M. F. Hutchinson (1989), *J. Hydrology*
106:211-232 has the crease on stream lines; it is what is taken back. No new method.

**Rollback condition.** A bed that sags below what the soundings beside it allow, or a berth that comes out shallower than before.

## 2026-12-27 — A long side of an isobath gets vertices beside fine cells (#301)

**Decision.** The mesh may put a vertex in the middle of a side of a charted isobath, if the side is longer than two of the cells that
grow from the thin triangle beside it. The vertex has the depth of the line and is held with it; the line stays where it is, to one step
of the integer grid. It is not counted as a point of the chart.

**Source.** J. Ruppert (1995), *J. Algorithms* 18(3):548-585; J. R. Shewchuk (2002), *Computational Geometry* 22(1-3):21-74: a segment
that keeps a circumcentre away is split in its middle.

**Why.** Long thin triangles on such sides gave rows of teeth in computed isobaths. Numbers and cost: `backlog/completed/301_*`.

## 2026-12-27 — The slope at an isobath fades across the strip beside it (#298)

**Decision.** The spring between a charted isobath and a mesh vertex beside it aims at the cubic of Fritsch and Carlson: it leaves
the line with the slope the line has, and goes over into the slope of the chart as `(1 - d/w)^2`, where `w` is the way along the
mesh from the line over the vertex to the next chart object. Before, the slope at the line was carried straight along the whole
mesh edge. Weight (`fcNormalWeight` 4) and the harmonic mean are as they were; no new constant.

**Why.** Half of the springs on US5AK1NB reach over 44 % of their strip or more. Where a steep strip meets a plain the slope at the
line is almost flat, so a vertex 27 m off beside an islet was asked for nearly the depth of the isobath. It lay at 2.79 m, now at
2.26 m, and at 2.24 m without springs. Vertices that stand more than 0.5 m out of their free neighbours, and turns of 1 m isobaths
over 30 / 60 / 90 degrees (10 m chords), before -> after:

| chart | stand out | turns > 30 | > 60 | > 90 | slope break at charted lines (share) | build, s |
|---|---|---|---|---|---|---|
| US5AK1NB | 399 -> 327 | 691 -> 666 | 76 -> 75 | 14 -> 18 | 0.294 -> 0.344 | 5.2 -> 5.4 |
| US5VDZGF | 2372 -> 1660 | 1662 -> 1654 | 74 -> 79 | 11 -> 14 | 0.192 -> 0.220 | 9.1 -> 9.7 |
| NO5D1211 | 927 -> 618 | 1248 -> 1198 | 141 -> 129 | 26 -> 22 | 0.332 -> 0.372 | 7.4 -> 7.4 |
| AU5HIN01 | 49 -> 38 | 873 -> 875 | 186 -> 176 | 40 -> 45 | 0.503 -> 0.569 | 6.6 -> 6.6 |
| JP44MONC | 165 -> 145 | 1955 -> 1927 | 405 -> 399 | 130 -> 131 | 0.492 -> 0.562 | 19.7 -> 19.7 |

Counts of turns move by up to 6 when only the order of rounding changes. Hollows over 0.1 m: none new (JP44MONC 4 -> 2). Mean depth
of channel-bed vertices: AU5HIN01 3.755 -> 3.755 m, JP44MONC 11.857 -> 11.864 m.

**The price.** The surface breaks more at the charted lines, by 12 to 17 % of the share above. Part of the old smoothness was the
fault itself: a strip pressed flat has no break at its foot.

**Tried and not taken.** No springs: fewest vertices stand out (289, 1266, 572, 38, 125), but the share of the break at the lines grows
by 17 to 28 %. The slope of a side fitted over its edges in place of the largest edge slope: no change. A mesh twice as fine moves the
answer by 0.164 m on average with the old springs and by 0.158 m without, so the size of the cells is not the cause.

**Not done.** The blind hold-out of #161 was not run; no parameter default changed.

**Go back if** a chart shows a new kink in synthetic isobaths along charted lines that the old springs did not have.

**Public source.** Fritsch & Carlson (1980), SIAM J. Numer. Anal. 17(2):238-246: cubic Hermite basis and monotone end slopes.

---

## 2026-12-27 — The bend is measured with weights that keep a plane (#230)

**Decision.** The smoothing term of the tension solve took a sloping plane for a bend in two ways: negative cotangent weights
were replaced by `1e-5`, and the along-isobath boost (P8, `anisoGain`) changed the weights of a star without keeping its first
moment. Now the cotangent weights keep their sign, and every boosted star is tilted (`keepPlanes`) until it feels a plane as the
plain weights do; a star that cannot be tilted without turning a weight over uses the plain weights. `anisoGain` stays 1.0. Springs, the warm start, the orientation field and the limiter still use positive
weights. The bounded solve is scaled by the true diagonal of the operator.

**Why.** A computed vertex on US5AK1NB stood 0.5 m below the plane through its neighbours while the solver saw no bend there.
A plane of 10 % came out up to 0.70 m off, now 0.01 m. Free vertices that stand more than 0.5 m out of their free neighbours,
before -> after: US5AK1NB 687 -> 399, US5VDZGF 5967 -> 2373, NO5D1211 1433 -> 927, AU5HIN01 56 -> 49, JP44MONC 208 -> 163.
Turns of 1 m isobaths over 30 degrees (10 m chords): 685 -> 694, 1806 -> 1662, 1291 -> 1250, 876 -> 880, 1979 -> 1952. No hollow
deeper than 0.1 m near a shore on any of the five, before or after.

**Tried and not taken.** Boost switched off: the two channel tests fail (depth along the axis is lost) and turns grow by 3 to 6 %
on four charts.

**Known.** The bounded solve takes fewer steps on four charts and more on US5VDZGF (3190 -> 7818 products). Depth along the channel
axes moves by -0.09 to +0.01 m on average (review, first version of the tilt); the worst single place is 2.4 m shallower in 155 m.

**Not done.** The blind hold-out of #161 was not run; no default changed.

**Go back if** a chart shows new hollows at the shore, or the bounded solve runs out of `boundedProducts`.

**Public source.** Pinkall & Polthier (1993), cotangent weights; linear precision of discrete Laplacians: Wardetzky et al. (2007),
"Discrete Laplace operators: no free lunch". Boost: Merwade et al. (2006), as before.

---

## 2026-12-26 — Experimental placement laws 1–13 removed (#290)

**Decision.** Removed `placementLaw` modes 1–13 together with `placementAngleDeg`, `placementAspect`,
`placementGrade`, their branches and helpers in `src/interpolate/insert_scheduler.{h,cpp}` and
`src/interpolate/insert_generators.cpp`, their tests in `tests/insert_scheduler_test.cpp`, their rows
in `docs/PARAM_FLAG_AUDIT.md`, and the `interpolate/insert_generators` exception for `contourSkeleton`
in `scripts/stage_check.sh`. Mode 0 stays and is no longer a mode. The other #228/#232 lab controls
(`postLoopHeightSolve`, `slopeWeight`, `slopeTargetMode`, `postLoopOdtIters`, correction loops) and
`EvidenceSource::poll` / `InsertCandidate::forced` stay.

**Where the results live.** All #228/#232 reports and ledgers stay in `backlog/glm/228/`
(`BLIND_HOLDOUT_MODE12.md`, `FORCED_232_ITER.md`, `LEDGER.md`, etc.). The last commit on `master`
that still has the placement-law code is `b693bd0c`.

**Idea to remember for #288.** In `backlog/glm/228/FORCED_232_ITER.md`, mode 12 (one forced vertex on
the angle bisector of the above-side plateau face at chart scale `h_base`) lowered an exact-level
corner from ~75° to 47.73° (and W9 from 80.43° to 39.78°). Although mode 12 was a null result on the
aggregate blind hold-out (paired shape geomean `1.0002`, CI `[1.0000, 1.0005]`), that plateau-side
bisector placement idea is worth revisiting in #288.

**Public source.** No new method; removal of unpromoted experiments.

---

## 2026-12-14 — Bracket-deviation clamp for tension free nodes is opt-in (#212)

**Decision.**
1. **New opt-in boolean `--tension-bracket-deviation` (default off).** After the tension solve, every free
   node whose original-chart TIN P1 height lies inside the chart's contour ladder is clamped to
   `zP1 - 0.5 * (l2 - l1) <= z <= zP1 + 0.5 * (l2 - l1)`, where `l1, l2` are the two charted rung levels
   bracketing that P1 height. The bound intersects the existing strip bracket and DEPARE clamp so a node
   outside either is cut to the tightest valid interval; nodes outside the ladder keep the existing clamp.
   The half-interval is derived per node from the chart's own ladder, not a tuned constant.
2. **Why it is not promoted.** The ticket premise says `trench_80` has 1 m charted contours; the actual
   committed chart `data/enc/crossband/trench_80.chart` has rungs 160, 180, ..., 280 (20 m step), so the
   half-interval bound is +/-10 m. The solved surface's departure from P1 on that scene has max 7.19 m
   (1520 free nodes), so the bound clamps 0 nodes and all #212 headline numbers stay at the baseline:
   depth RMSE 1.294 m (naive 0.973), >2 m cells 10.3 % (naive 5.4). On GR3CFQQK/GR4APP12 it clamps the few nodes
   outside half-interval and moves RMSE 5.7267 -> 5.7358 m (target <= 5.73) and 3.0223 -> 3.0223 m.
   The #167 hold-out gate still returns `rule=MET` vs naive (shape geomean 0.9208, CI [0.8349,0.9867],
   guard worst 1.0022) but the #161 headline DoD is unmet and the per-chart changes are mixed (JP34 +0.74 %,
   US3E -0.61 %). The flag stays opt-in; the product default is unchanged.
3. **No fraction rescues it.** A diagnostic sweep of tolerance `f * (l2 - l1)/2` shows the trade-off:
   `f = 0.05` (+/-0.5 m on trench's 20 m rungs) gives trench 1.006 m but GR3 6.507 / GR4 3.667 m;
   `f = 0.025` gives trench 0.968 m but GR3 6.688 / GR4 3.912 m. Tightening enough to fix trench destroys
   the real-chart gains; the ticket premise of a 1 m chart ladder is what made the expected bound 20x tighter on this scene.
4. **Parameter hash changes with the declared schema row only:** canonical `00e86fc49583a135` ->
   `742a86aca9477703`, tension `fb2022a1aa1bab09` -> `1fefe6b1655f6ecf`. With the flag off the clamped
   surface is byte-identical to the previous default.

**Public source.** Fritsch & Carlson (1980), *SIAM J. Numer. Anal.* 17(2):238-246 — monotone/shape-preserving
piecewise cubic interpolation; a shape-preserving interpolant between two bracketing data values stays
inside their bracket, and the deviation budget is the bracket half-width. The bracket itself is the chart's
charted rung pair (IHO S-57 DEPCNT ladder), no external constant.

**Rollback condition.** None needed while off by default; if the flag is not promoted, remove the row and
the clamp together. The product surface remains the #161 frozen `tension` default.

---

## 2026-12-14 — Dead tension knobs: AMLE runs after the solve, profile-warp weight row removed (#210)

**Decision.**
1. **`--tension-amle` is wired live after the tension solve.** `solveAmle` used to run before the PCG
   solve, whose convergence returns the same tensioned-spline solution regardless of the initial guess,
   so the flag was byte-inert at the default `--tension-pcg 250`. It now runs after `solveWithTensionField`
   and before the bracket/DEPARE clamp. At `--tension-pcg 0` the order of operations is unchanged
   (harmonic warm start, then AMLE), preserving the historical standalone-AMLE diagnostic. Verified by
   `tension_surface_amle_iters_changes_solution_on_fixture` (free depths differ, originals exact).
2. **`--tension-profile-warp-weight` row and its soft-target code are removed.** The plain tension surface
   never produces `kProfileWarpedStrip` evidence, so the knob could not act on `--surface tension`; the
   #195 negative-result diagnostic is closed. `--sched-profile-warp` stays live in the scheduler and keeps
   its `kProfileWarpedStrip` audit bit. `GeomorphCtx::sourceHeightEvidence`,
   `TensionOdtCache::heightEvidence`, `addProfileWarpGuidance` and `TensionSurfaceParams::profileWarpWeight`
   are deleted.
3. **Parameter hash changes with the removed schema row only:** canonical `f5d8710b138ede08` ->
   `330c5aec8e25ff1b`, tension `542872ad4a03e044` -> `8b6200bb337bbfd7`. No stored hash elsewhere depends
   on them and the product default is unchanged (#161).

**Public source.** Oberman (2005), *SIAM J. Numer. Anal.* 42(5) and Almansa et al. (2002), *IEEE TGRS*
40(2) — AMLE / infinity-Laplacian relaxation, already cited in `docs/GEOMORPH_PRINCIPLES.md` P12.

## 2026-12-14 — Physical-design debt is zero, and the archcheck gate reads the report, not the exit code (#206)

**Renumbered from #203.** Master claimed #203 for the local-relaxation follow-up of #201 while this branch was
open; this ticket keeps its content under #206.

**Decision.**
1. The ten physical-design findings frozen in `ci/archcheck-baseline.txt` by #202 were **removed by
   refactoring** (header splits, unused include edges), not by suppressing them; the baseline is now an
   empty violations array. A finding left behind would have to be listed with its reason here — none is.
2. `scripts/archcheck_gate.sh` is **the** interpretation of archcheck for this project: it fails on any
   `SF.*`, `Lakos.*` or `CASE_MISMATCH_INCLUDE` line in the report, not on the process exit code.
   `scripts/hooks/pre-commit` (`--staged`), `scripts/check.sh` (working tree) and the CI `Archcheck` job
   all call it, so one reading of one report decides everywhere.
3. The scan population is the authored tree as archcheck classifies it — `src/`, `tools/`,
   `backlog/glm/`; unit tests are excluded by the tool itself, and the scan is **not** narrowed to `src/`.
4. CI pins archcheck **v0.1.8**, the same release as the local cpparch checkout: thresholds and report
   wording must agree or the same tree gets two verdicts.

**Why the exit code is not the gate.** archcheck is advisory-first by design: god-header, chain-length
and SF.7/8 are printed but exit 0 (`docs/ci_usage.md` "Contract: exit codes"). So the #202
`archcheck --baseline` step exited 0 on any new or grown god-header, and the `--diff` step that was
supposed to catch those was **dead**: it was conditioned on `github.event.before`, which only a `push`
event carries, while the workflow runs on `workflow_dispatch` alone (`github.event.before` is null).
Both steps are replaced by the one script; the empty baseline means the whole-tree scan already sees
everything a diff gate would report on this repo.

**Why the hook scans the whole tree while the linters scan staged files.** Fan-in counts *every*
includer and an include chain is a path through the whole graph, so a staged-file scan cannot compute
either number. The full scan of the current tree measured **0.09 s** (cpparch 0.1.8, 15 advisory
cognitive-complexity lines, no physical findings); `--staged` mode adds `git write-tree` + `git archive`
and measured **0.45 s**, still far below the lint step. It scans the git index as a tree — the commit's
content, not the working tree.

**Control case.** Raw `archcheck --baseline ci/archcheck-baseline.txt .` on a tree with one header
included by 55 files prints `[Lakos.GodHeader] fan-in 55 exceeds threshold 50` and exits **0**;
`scripts/archcheck_gate.sh` on the same tree exits **1** in both worktree and `--staged` mode. That is
the pass/fail pair the gate is accepted on.

**Public source.** No new method; repository tooling only.

---

## 2026-12-14 — Scheduler need weighting, flat-sounding tension guard, PCG residual guard (#204)

**Decision.**
1. **Scheduler need term (`--sched-need-gain`, default 0 = the frozen #161 order).** The queue ranks a
   candidate by `max(benefitM, needGain x max(0, meanEdgeM - targetM))`: the measured isobath defect and the
   isobath length the face cannot resolve (`unresolvedIsobathM`, metres) share one scale, so a face whose
   height evidence is neutral (a sounded plateau where the strip profile collapses onto P1) is ordered by its
   own oversize instead of ranking behind every positive-benefit candidate on the chart. `needGain = 0`
   returns exactly `benefitM` and is byte-identical to the default. Measured: JP44MONC site insertions
   `0 -> 5` at 4096 and `0 -> 8` at 16384 (`needGain = 10`), GR4APP12 bend crop `ref->rec` max
   `964.9 -> 526.5 m` at 4096.
2. **Flat-sounding tension guard (`--tension-flat-sounding-tension`, default 0 = off).** Near a charted
   sounding whose base-TIN patch is flat — every neighbour departs from its depth by less than the chart's
   own strip slope `gap x d / width` predicts — the harmonic term's edge weights are boosted by
   `1 + G exp(-(d/R)^2)` for `d < R`, `R` = the sounding's distance to its nearest base-TIN neighbour (the
   chart's own sounding spacing there). The boost sits on the symmetric harmonic Laplacian's edges, so the
   operator stays SPD and the bending term and PCG are unchanged. Gate and radius are read off the chart, not
   chosen. Measured on JP44MONC `tension ms=100 ts=10 p=1.5 pcg=5000`: `G = 100` removes both closed fake
   10 m rings around `(10095, 12286)` and `(9820, 14060)`, `unexc50 1 (57.5 deg) -> 0` (`maxTurn10 32.2 deg`),
   local `ref->rec` max `879 -> 624 m`; its cost is `wiggleRatio 1.46 -> 2.06` (fails the #198 gate on wiggle
   alone), so it stays opt-in and is not promotion evidence. Two other guards were tested and rejected
   (hard local-bounds clamp: 18 spikes, rings stayed; one-ring no-new-extrema projection: rings stayed because
   the region is a ridge, not an extremum); neither is in the tree.
3. **`pcgRelativeResidual(rN, ||b||)`**: the `DIAG pcg` ratio returns `nullopt` for a degenerate
   right-hand side, printed as `rN/b=n/a (no rhs)` instead of dividing by a clamped `1e-300` (printed
   `1e+290` for a converged `rN = 3.9e-9` when `fcNormalWeight = 0`).
4. **Instrument:** `closedLoops()` in `src/validate/iso_quality.*` and `iso_quality --loops` report the
   stitched closed components of a measured isobath (centroid, perimeter, area, bbox) — the #204 promер for
   "0 fake islands".

**Public source.** Smith & Wessel (1990), Geophysics 55(3):293-305 — tensioned continuous-curvature spline,
tension length `Lt`; taken as a spatial field here (harmonic term weight). Ciarlet & Raviart (1973), Comput.
Methods Appl. Mech. Eng. 2:17-31 — discrete maximum principle of the finite-element interpolation, the
direction `Lt -> 0` (harmonic) obeys and the biharmonic term does not. The scheduler need term is a project
metric decision (same currency as `isobathDefectM2`, DECISIONS 2026-12-03), no external method claimed.

**Rollback condition.** None: both mechanisms are off by default; with the flags off, the scheduler order and
the tension solve are byte-identical to the previous defaults. The flat-sounding guard stays opt-in until a
gain/field that removes the rings without raising `wiggleRatio` over the #198 gate is measured.

---

## 2026-12-14 — Inverse reachability on two frozen sites (#201, "with answer")

**Decision.**
1. **No product default changes (#161):** all findings in `#201` are labelled *"with answer"* (hidden charted isobath visible while scoring) and are not promotion evidence.
2. **Plot-mode `#199` wiring:** `tools/iso_quality.cpp` accepts `--chart <cell> --holdout <L>` alongside `.plot` files to supply `IsoBreakField` / `IsoStrip` to `analyzeIsoQuality`, so candidate plots are gated on unexcused breaks rather than raw spikes.
3. **Direction of follow-up work (filed as `#203`, `#204`, `#205`):**
   - `#200`'s `1/d` harmonic `LocalRelaxer` cannot reach either frozen site and regresses below `naive` on GR4APP12 (`refMax 1021–1025 m`, `unexc50 = 12–18`, 15–41 m shallow shift on the identical mesh where global tension reaches `401 m`); replacing `1/d` with linear-precision / tensioned local relaxation is the prerequisite for BRIEF §1.1 parity (`#203`).
   - Scheduler budget starvation under `--sched-profile` (0 insertions in JP44MONC's site at `budget=32768`) and biharmonic fake islands around isolated pinned `z ≈ L` soundings on wide shelves (`JP44MONC` at `ts >= 10`) are filed as `#204`.
   - Because GR4APP12 requires `tensionScale ≈ 2.5` (fails at `5–10`) while JP44MONC requires `tensionScale ≈ 10` (fails at `2.5`), a single global dimensionless `tensionScale` does not transfer across strip widths; corpus sensitivity and blind spatial-scale selection are filed as `#205`.

**Evidence (with answer, blind critic pass: `narrowed`, `backlog/glm/201/LEDGER.md`, `gates/201/`).**
- **Site 2 — GR4APP12 hidden 100 m (REACHED):** converged `tension` (`--tension-pcg 5000`, `rN/b = 7.4e-12`) passes `#198+#199` at default settings (`unexc50=0, maxTurn10=48.32°, PASS`, crop `ref→rec` mean/p95/max `118.3 / 329.8 / 513.9 m` vs naive `164.9 / 519.4 / 965.0 m`); adding `--tension-contour-kink-hinges --tension-aniso 3.0` reaches `unexc50=0, 43.23°, PASS, refMax=355.7 m, recMax=324.5 m`.
- **Site 1 — JP44MONC hidden 10 m (PARTIALLY REACHED):** `tension` at `maxSpacingM=100 m, tensionScale=10, depthPower=1.5` removes the `(11136, 11839)` spike (`<40°`) and passes the scalar gate (`unexc50=1, 57.52°`), but visual inspection reveals two biharmonic fake islands around neighbouring pinned `z=10.00 m` soundings and a structurally unreachable `~600 m` floor on the 15 km contourless shelf.

**Public source.** No new geometric method is introduced; all controls are existing cited methods (`Smith & Wessel 1990`, `Fritsch & Carlson 1980`, `Merwade et al. 2006`, `Dean 1991`, `Platt 1964` strong inference).

**Rollback condition.** None: no product surface or default changed.

---

## 2026-12-14 — "near a source-isobath break" is the local strip width through the source break (#199)

**Decision.**
1. A **break** is a direction change above **50 deg** on a stitched chart polyline resampled at **10 m** —
   the turn population #198's gate already counts (`spikes50`, `maxTurn10`). The same definition applies to
   a source isobath and to a measured line.
2. A source break's **near** is its *reach into the strip that holds the measured line*: the distance from
   the break to the other charted rung of that strip. It is read off the chart per break, not chosen. A rung
   with no neighbour (single-rung chart) falls back to that rung's own median link.
3. The **excuse field** of a measured line at level `L` is the two charted rungs bracketing `L`; only those
   are interpolated across the strip `L` inhabits. A source turn on any other rung is not evidence for it.
4. `phi_allow` uses the same per-vertex reach (`KinkAuditParams::allowR` is now an explicit override only;
   0 means derived) and sums only the turns of the two rungs bracketing the edge's mid-depth.
5. The #198 measurer gates on **unexcused** breaks when a source-break field is supplied: excused spikes stop
   counting, and the raw `spikes50` / `maxTurn10` stay on record. Without a field the measurer is unchanged.
6. `iso_quality --chart <cell> [--holdout L | --all-rungs]` prints the per-rung excused/unexcused census and
   the worst cases; `tools/plot_break_gallery.py` renders them.

**Source.** The mechanism is the strip interpolation the project already builds on: a corner of a level set is
a feature of the surface between two rungs, so a corner of a bracketing isobath can place the intermediate
corner anywhere inside the strip it spans (Dyn, Levin & Rippa 1990; Hormann & Floater 2006 — the same public
family `kink_audit` cites). Measuring the reach *across the strip* is the project's own derivation; there is
no published threshold to cite and none is invented — the radius is chart data.

**Evidence (own, measured in this ticket).** Every interior rung of four crossband cells, reference = the held
out charted rung, breaks at 50 deg / 10 m resample: excused share **GR4APP12 27 % (30/109)**, **JP44MONC 8 %
(1/12)**, **NO5D1211 74 % (52/70)**, **AU439145 81 % (231/284 — held back, not used while deriving)**. Derived
reach per chart: p50 39–783 m, p90 2.0–3.3 km. Промер: `backlog/glm/199/LEDGER.md`,
`iso_quality --chart <cell> --all-rungs`, gallery `gates/199/gallery`.

**What this does not decide.**
- Not that the rule is sufficient: a large share of *charted* intermediate breaks are near no break of either
  bracketing rung — they are features drawn from soundings (5 m shoal ring at (14125, 4106) on GR4APP12,
  6.4 km from any 2/10 m break). Excusing those needs another input (soundings / DEPARE inside the strip);
  that is a new ticket, not a wider radius.
- The reach is a cross-strip quantity, so in a wide strip it is generous along the line: the worst excused case
  in the gallery is a 5 m foldback 782 m from a 10 m corner inside a 1665 m strip. Whether a strip-topology
  criterion (same pocket between the rungs) should tighten it is open.
- No product default changes (#161): no surface setting is touched and `phi_allow` stays off by default
  (`allowA = 0`).

**Rollback condition.** If a bench shows this field excusing a product kink at a place where the local strip is
narrower than the kink's distance to any source break — the reach right, the field wrong — drop the field from
the gate and fix the field before re-enabling it.

---

## 2026-12-14 — CI scope: manual-only runs with a gating archcheck; PRs and markdown run nothing (author)

**Decision (author).**
1. *Markdown-only changes run no checks anywhere.*
2. *Pull requests run no CI.* The gate is the local `scripts/check.sh` with the git hooks; CI is not
   the review surface and not what the author trusts.
3. *The set runs only on manual `workflow_dispatch`* and it **includes archcheck**, which must
   actually gate. Nothing runs on a push either: the author does not want minutes burned per commit.
4. *No scheduled or nightly runs.*
5. *Second revision, same day:* agents **push to `master` directly** instead of opening PRs — the author
   does not want to be the merge queue, and parallel workers resolve their own rebase conflicts. `--force`
   stays forbidden, and the shared append-only files (`DECISIONS.md`, `CMakeLists.txt`,
   `gates/MANIFEST.md`) are rebased by keeping both sides. This replaces the PR-as-workflow convention
   stated two paragraphs below; PRs now happen only when the author asks for one.

**Why.** A full run is 8 jobs and 13–14 minutes, of which static analysis is 13; the cost does not
depend on the size of the change — PR #12 (three markdown files) paid the whole matrix, and merging
PRs back to back starts one master run per merge while `cancel-in-progress` kills the previous one.

**Archcheck, as found (2026-12-14).** The `Archcheck` job skipped `archcheck .` for pull requests
(`if: github.event_name != pull_request`); on a PR it only ran `archcheck --diff origin/master..HEAD`,
which printed nothing, sat on `continue-on-error: true`, so `Fail if archcheck found a PR regression`
never fired. On push the scan did run and reported **10 violations (Lakos.ChainLength 2,
Lakos.GodHeader 8)** and exited 0, because the default gate is SF.9 cycles only.

**Archcheck, now.** Two hard commands inside the manual run: the full scan against a committed
`ci/archcheck-baseline.txt` (the ten findings above, by name; a new cycle fails the run) and
`archcheck --diff <pre-image>..<sha>`, which gates new and grown cycles and new god-headers — the
baseline cannot see those, because a fresh violation of an advisory rule is still advisory to a plain
scan. Both outputs go into the run summary, so the baseline never hides debt. **(Superseded same day by
#206: the findings were refactored away, the baseline is empty, and the report is read by
`scripts/archcheck_gate.sh` because the exit code never gated advisory rules.)**

**Consequence for `master`.** With no workflow on a push or a pull request, the four required status
checks (clang-format-18, Build & test (gcc-13), Build & test (clang-18), Release build & test) are
removed from branch protection: they could never report, and no PR could merge. `enforce_admins`, the
ban on force-pushes and the ban on branch deletion stay. Nothing on GitHub stops a direct push now, so
the PR rule and the green local check are conventions the agent keeps — written down here so a later
reader does not mistake the empty check list for an oversight. Nothing about this weakens a gate for a
particular change: the policy is the change.

**Public source.** No new method; CI configuration only.

---

## 2026-12-14 — End goal, fixed surface model, and the greedy-relaxation verdict reopened (author)

**Decision (author).**
1. *End goal:* a working product that builds correct and beautiful isobaths on a real chart (BRIEF §0.1).
   Instruments — probes, measurers, benches, inverse experiments — are a side goal the agent builds and
   sharpens itself; they count only through what they teach about the product surface.
2. *Surface model (BRIEF §1.1):* insert one point → local constrained-Delaunay repair → local relaxation of
   free heights on the elastic → choose the next point on the relaxed surface; repeat greedily. Relaxation is
   mandatory; no height is assigned by bypassing it. The controls are insertion placement/density, slope
   targets at original contour vertices, and relaxation parameters. Geomorphology acts through them.
3. *Smoothness:* a synthetic isobath is smooth everywhere except near a break of a source isobath. *Near*
   depends on the chart density and must be derived; the `phi_allow` radius `R ~ 2 x median contour link`
   is a placeholder until then.
4. *Inverse experiments* may see the hidden isobath while scoring or optimising, to learn what the model can
   reach. They are labelled "with answer" and are never promotion evidence; #161 and the #167 hold-out split
   still bind every default change.

**What this supersedes.**
- *2026-12-03, greedy edge-split rejected:* the verdict rested only on Band-5 SOUNDG depth RMSE (geomean
  1.0010), which 2026-12-04 made a guard, not the objective. It stands as "no depth-RMSE gain"; it is **void
  as a shape verdict**, and its *Consequence* ("elastic smoothing alone is closed … heights must come from
  chart morphology or another depth prior") is withdrawn. The scaffold is recoverable from `c562fbb`.
- *2026-12-08, architectural drift:* "shape-bearing insertion heights must carry explicit evidence" is
  reread under the model: evidence enters through the controls (slope targets, placement, relaxation
  parameters), not as heights written past the relaxation. Recording per-node evidence class stays.
- *#195 B1 "height-source modulation, not a solve penalty":* conflicts with the model. #195 is closed and
  split into #198 (measurers), #199 (derive *near*), #200 (local relaxation in the loop) and #201 (inverse
  reachability on frozen sites).

**Known gap (implemented behind a flag 2026-12-14, #200; the default still runs the global solve).**
`InsertScheduler` inserts greedily with local Lawson repair, but each node keeps its proposal height until
one global solve after the whole budget (`buildCanonicalEntry` → `solveTensionSurface`). The next candidate
is therefore chosen on an unrelaxed surface, one extra node can flip a whole-chart solve (JP44MONC 10 m:
4093 → 4094 insertions, 1181 → 143 m at one control point), and the tension length scales with the
chart-wide median edge. `--sched-local-relax` now relaxes the touched neighbourhood after each insertion
(inverse-distance Laplacian on the barrier-guarded 1-ring, synchronous sweeps, bracket clamp, originals
pinned, relaxation length in metres) and skips the global solve. It is a control to be judged by #201;
the frozen product default is unchanged until #161's two-artifact rule is met.

**Public sources.** Local Delaunay repair by flips — Lawson (1977), as cited 2026-12-03. Relaxation of a
minimum-curvature / tensioned surface by local iterative updates — Briggs, I. C. (1974), *Machine contouring
using minimum curvature*, Geophysics 39(1):39–48; Smith & Wessel (1990), as cited 2026-12-06. No new method
beyond these.

---

## 2026-12-09 — CATSLC 4 linear piers are not hard wall constraints (#194)

**Decision (author).** A zero-width `SLCONS` LineString/MultiLineString with CATSLC 4 (`pier (jetty)`)
is treated as a pile-supported/open structure for typed ENC ingest and is **not emitted as a hard `WALL`
constraint**. This is an ingest classification only: CATSLC 5/6 behavior is unchanged; CATSLC 4 polygon/area
geometry is outside the decision scope and keeps prior typed-wall behavior; no arrangement support,
intersection insertion, clipping, snapping, or CDT semantics are introduced. Ingest diagnostics count the
excluded evidence explicitly as `ignored_open_pier(rows=... lines=...)`.

**Reason.** AU439145 showed all 27 blocking proper crossings on zero-width CATSLC 4 pier lines. Public S-57
defines CATSLC 4 as a long, narrow structure extending into the water but does not establish that every such
zero-width line is a solid vertical face obstructing depth contours; the catalogue separately carries
solid-face/open-face wharf usage values. Treating only the zero-width CATSLC 4 linear features as open/pile
structures avoids inventing a vertical seabed obstruction where the chart carries no width or footprint.

**Public sources.** IHO S-57 Appendix A, chapter 2, attribute CATSLC (`31ApAch2.pdf`, clause 2.84); IHO S-57
Appendix B.1 Annex A (UOC 4.3.0), clauses 4.5 and 4.5.2 for `SLCONS` shoreline-construction semantics. No new
geometric method.

---

## 2026-12-09 — #163 compile-time target settled at 1.50× (agent engineering decision)

**Decision.** The original ≥3× build-speed target for #163 is retired as infeasible for the requested
lab-removal mechanism. The measured 70.72 s → 47.00 s (**1.50×**) at `-j4` is accepted as the terminal result
of that ticket. Further compile-time reduction is separate work on the test binary/header weight, not missing
#163 scope.

**Reason.** After lab removal the remaining Ninja edge time is 184.1 s, a 46.0 s theoretical minimum on four
fully occupied jobs; the observed 47.0 s is already CPU-saturated. The 3× target (≤23.6 s) therefore cannot be
reached by removing lab targets alone while the default build also compiles the 87-file test binary.

**Public source.** None needed — engineering resource arithmetic and build-scope decision.

---

## 2026-12-09 — v2-relax is not an operative pipeline license while BRIEF is unchanged

**Decision/status correction.** The 2026-06-22 v2-relax entry did lift the v1 immutability constraint in
DECISIONS, but that relaxation was never carried into `BRIEF.md`; BRIEF §1 and §7 still require immutable
originals/zero deviation, and BRIEF §8.1–8.2 still defers snap-rounding to future arrangement/overlay work.
Because AGENTS.md makes BRIEF authoritative, v2-relax is **not** a current general license to move original
chart vertices or edges in the pipeline. It remains the historical record of a possible bounded relaxation and
may become operative only through an explicit BRIEF amendment. Constructed points may still be snapped only
where BRIEF itself licenses them (synthetic chart fabrication, or the future deferred arrangement design).
Exact integer predicates are unaffected.

**Reason.** Keeping the unamended DECISIONS entry operative would create two contradictory constitutions.
Historical tickets that cite v2-relax remain evidence of what was believed then; they do not override BRIEF now.

**Public source.** Hobby 1999 and Halperin & Packer 2002 remain the public sources for snap-rounding as a
method; this entry is a scope/status correction, not a new method.

---

## 2026-12-09 — Product/lab library boundary (#192 item 2)

**Decision.** `leadline_product` owns the current product symbol closure of the `leadline` CLI and the
production `leadline_service_worker`. `leadline_lab` owns the 28 core compilation units outside that closure
and depends one-way on `leadline_product`; tests and lab executables may link the lab library. No module was
deleted: closed-negative comparators that still have gates/tests remain lab evidence rather than disappearing
into history. This is build ownership only and does not reopen or settle the separate #163 compile-time target.

**Reason.** The single `leadline_core` archive made every research/diagnostic module a product build dependency
by ownership even when no product binary could reach it. The split makes the dependency direction explicit while
preserving live diagnostics for ongoing estimator and geometry work.

**Public sources.** None needed — build/library ownership only; no geometric method or third-party algorithm.

---

## 2026-12-09 — Author decisions after the architecture audit (#192)

**Decisions (author, questionnaire 2026-12-09).**
- **Web product frozen until Stage 5.** The 2026-12-08 launch plan made the web product "for external users"
  without a DECISIONS entry while Stage 4 was open and Stage 5 not started. Tickets #176, #178–#187 move to
  `backlog/future/`; merged gateway/client code stays. Order of work: #191 → #170/#172 → #173 (Stage 5).
- **Product default stays `canonical` until #191/#170 decide.** It was promoted on a noise-level corpus
  difference and adds no measured shape benefit over geometry-only insertion (`coarseonly`); STATUS must say it
  is mesh-resolution scaffolding, not geomorphology. No default flip twice.
- **Backlog hygiene and revised engineering targets are agent decisions.** The #168 WIP moves (wip/ holds 13
  tickets against the ≤3 limit) and accepting/finishing the unmet targets of #163 (1.50× vs 3× build speed-up)
  and #176 (scene size) are reversible, data-settled engineering calls: the agent decides, applies, and records
  the verdict — no author approval needed (see AGENTS.md "What to ask the author").
- **One rule file for every agent.** `AGENTS.md` is the canon; `CLAUDE.md` only imports it; the standing
  lessons from Claude's private memory now live in `AGENTS.md`.

**Public source.** None needed — process and scope decisions.

---

## 2026-12-09 — Wall types: coastline at 0 m, quay top from its source height (#107 step 2)

**Decision (author).** `WALL` currently conflates two different chart features: coastline (`COALNE`, written
by `tools/enc_to_chart.py`; on the real ENC corpus nearly all walls are this) and quays (`SLCONS`, only in
`tools/ingest_s57.py`). They are settled by the domain, not by an options menu:
- coastline → the dry side is the land boundary at the 0 m datum;
- quay → the dry side is the quay top at its height from S-57 (`HEIGHT`/`VERLEN`); a default (3 m) only
  when the source has none;
- which one a wall is comes from the source feature: the ingester writes the wall type into the chart
  format, geometry never guesses it;
- the dry side is the land side; for a pier in water the ingester marks it from the LNDARE/SLCONS geometry.

**Consequence.** No surface path may copy a neighbour's depth into coastline nodes (`resolveWallNodeDepth`
does exactly that today in `densify` and, since #191 `0545216`, in `tension`, while only `wall_zdouble`
puts the coastline at 0). Wall nodes leave `cdtInputFromChart` with a stub depth 0 that every caller must
resolve — the typed wall should replace that stub. Tension evidence from #158–#170 was measured with
unresolved wall stubs and must not be compared to post-fix numbers directly. #107 step 2 is implementation
work, not an open question (see AGENTS.md "What to ask the author").

**Public source.** IHO S-57 object catalogue (COALNE, SLCONS, LNDARE; attributes HEIGHT, VERLEN); no new method.

---

## 2026-12-09 — #191 frozen crossband corpus: mixed-positive, not a promotion case

**Status.** The controlled corpus required by the #191 DoD ran completely on the frozen #170/#167 split
(5 tune + 12 holdout pairs x 6 variants, 102/102 cells, 0 failures; harness `corpus_191_controls.sh`,
artifacts `backlog/glm/derivative_height_contract/corpus191_controls/`). GR3CFQQK is labelled a
development/tuning chart, not independent proof.

**Measured.** Final canonical is the only variant passing the frozen shape-first verdict rule on the holdout
file: shape geomean 0.9594, ci95 [0.9217,0.9927], no chart worse than +5%, guard worst 1.0002. Controls:
resolution-only topology with tension heights 0.9602 (ci upper 1.0008 — rule not met); raw strip-profile
topology heights without the tension solve 0.9902 and guard-hostile (worst +10.4% on US3EC08M__US5BALAE);
resolution-only raw topology 0.9827 (guard worst +5.5%); dense tension 0.9405 but rule NOT MET (shape +6.2%
on AU439145; +14.6% guard regression on tune US3EC08M__US5BALAD). The tension height solve is the dominant
shape term and the guard repair; strip-profile allocation adds robustness (tighter interval, bracket clamps
2218 vs 7729 resolution-only, no NO3B1208 guard regression) rather than mean score.

**Independence caveat.** The frozen split reuses the same coarse charts in tune and holdout with different
truth cells. Only NO3B1208 and JP44MONC are region-separated; canonical is better than naive on both
(0.9776 / 0.9325) with clean guard (JP44MONC guard unmeasured — empty overlap). The holdout-file MET verdict
is therefore necessary-but-not-independent evidence. Mean shape gain over naive is ~4%; two
tuned-region-overlap charts regress slightly (GR3CFQQK +1.4%, AU439145 +1.1%).

**Decision boundary.** No default flip, no #170/#161 promotion decision, no #172 closure. Whether the
region-overlap caveat requires a stricter region-separated split before promotion is even posed is an author
question, recorded in the #191 report.

---

## 2026-12-09 — #191 evidence-bearing strip profiles join canonical insertion topology

**Decision/status.** Canonical insertion topology now uses the existing sounding-calibrated Dean strip-profile
mechanism (`profileSpanning`) as a product evidence source, and the scheduler default budget is 4096 vertices.
This is not a surface-registry default flip: the product remains `canonical`, and `tension` remains an
experimental surface. The registry is unchanged. `canonicaltopo` exists only as a measurement-tool topology
control outside the registry; it is not a product method.

**Evidence.** The exact GR3CFQQK causal controls are archived in
`backlog/glm/derivative_height_contract/gr3_headline/budget_ablation/`. Resolution-only canonical improves
from 1.8% to 20.7% deep-window deficit recovery when budget grows 1024→4096, then plateaus through 16384.
The same topology without shape-bearing heights recovers ~0%. Raw scheduler topology with strip-profile
heights recovers 33.4%; adding the derivative-aware tension solve on the same topology recovers 48.0%.
At budget 1024 strip-profile allocation places zero insertions in the source-visible depression capsule;
4096 is the smallest tested budget that reaches it. Larger budgets do not improve the exact profile.

**Meaning.** The missing piece was not a new truth-fitted depression filler. It was product wiring of existing
source evidence: adjacent charted contour rungs, strip width, cartographic soundings, and a Dean power-law
strip profile calibrated locally by Shepard IDW. These heights/benefits guide topology; final canonical heights
remain the derivative-aware tension spline solve on the scheduler mesh.

**Limits.** One exact chart/profile is causal evidence, not corpus promotion evidence. The controlled corpus
comparison was run later the same day — see the corpus entry above. #170 and #172 remain external decisions. The blind-pocket bootstrap remains required and separately keeps
the synthetic blind-pit gate green.

**Public sources.** Dean (1991), *Journal of Coastal Research* 7(1):53–84, equilibrium/profile form; Shepard
(1968), “A two-dimensional interpolation function for irregularly-spaced data”, for IDW calibration. No new
uncited geometry or terrain method is introduced.

---

## 2026-12-09 — #191 closed-blind-pocket topology bootstrap; GR3 artifact remains open

**Supersession note.** The causal-separation entry above supersedes the “what remains” part of this entry: the broad GR3 depression is now substantially shaped on the exact profile by wiring strip-profile evidence plus a 4096 topology budget. This entry remains the record of the blind-pocket bootstrap and the pre-separation negative state.

**Decision/status.** The zero-candidate diagnosis in #191 is accepted as measured fact: inside the controlled
blind closed ring every interior face is flat, coarse insertion stops at `flat_face`, ear insertion stops at
`no_polarity`, and the scheduler generates zero interior candidates. The corrective mechanism is therefore a
topology bootstrap in the insertion scheduler, not another height patch. For an evidence-free closed contour ring
with consistent exterior slope and no initial interior free vertex, `ChartEvidence` supplies deterministic initial
mesh-face centroid seeds with ring-width spacing. Initial seed heights use the same public continuation formula as
closed-contour height evidence; final product heights remain the responsibility of the derivative-aware tension
solve on the scheduler topology. The chart contour ring stays a fixed constraint and originals remain immutable.

**Accepted controlled evidence.** The registered canonical surface now has seven interior free/guided vertices in
the synthetic blind pit and leaves the artificial shelf: `shelf=0/31`, maximum reconstructed depth 10.7924 m
versus hidden centre truth 12.1631 m, recovery 36.6%. This closes the specific no-interior-degree-of-freedom
blocker for blind single-rung closed pockets. It is controlled fixture evidence, not corpus or promotion evidence.

**Not accepted as GR3 closure.** Exact GR3CFQQK headline/profile evidence after #193 shows that the motivating
broad depression is still essentially unshaped in canonical: only 1.8% of the mean naive depth deficit in the
3.9–4.45 km profile window is recovered, versus 40.0% for dense tension on the same single profile. This agrees
with the exact ring diagnostic: the hidden reference is broad and evidence-bearing, while the bootstrap applies
only to evidence-free closed rings. The next architecture question is the evidence-bearing depression class,
including whether canonical's fixed insertion budget/topology starvation prevents the already-wired spline from
using available interior evidence. No broad corpus, default flip, #170 decision, or #172 closure follows from
this result.

**Rejected alternatives.** Fixture coordinates, hidden truth, raster depth grids, hard-coded pocket centres,
floating-point geometric predicates, mutation of original contour vertices, and a second divergent closed-ring
classifier are rejected. Geometry-only/raw scheduler surfaces remain validation controls rather than the product
height architecture.

**Public source.** No new interpolation or geometry method beyond the cited tensioned continuous-curvature spline
and existing exact-predicate/TIN machinery. The bootstrap is an architecture decision using the already cited
closed-contour continuation evidence; no uncited terrain method is introduced.

---

## 2026-12-09 — #191 status correction: partial canonical height wiring, insertion-topology blocker

**Supersession note.** The insertion-topology blocker described below was subsequently repaired for evidence-free blind closed pockets by the bootstrap entry above. This entry remains the record of the earlier blocked state.

**Status correction.** #191 is not closed. The earlier move to `backlog/completed/` was premature because it
mistook a positive controlled tension fixture for a rebuilt product surface. The ticket is back in
`backlog/new/`; `backlog/glm/derivative_height_contract/REPORT.md` is the current evidence scope statement.

**What is accepted.** The blind-pit fixture is valid controlled evidence: dense tension has seven qualifying
free nodes inside the closed 10 m ring, accepts derivative continuation, removes the artificial interior shelf,
and reaches 31.2% of the hidden centre depression without truth leakage. The registered `canonical` selection
now uses the scheduler only as insertion topology and solves inserted heights with the tension spline on that
mesh (`nonP1 999/1024` in the blind fixture), while the registry/default selection is unchanged.

**Precise blocker.** Canonical still has zero free vertices inside the same blind ring
(`reject=no_free_nodes_inside`) and remains at 0% recovery there. The height solve is therefore wired, but the
insertion-topology contract does not yet provide degrees of freedom in derivative-relevant blind pockets.
That is the open #191 architecture problem; it must be solved generically before any product-surface closure
claim. Raw scheduler variants remain validation controls, not the product height architecture.

**GR3 diagnosis.** The exact holdout diagnostic shows the hidden 10 m GR3 reference is a broad chart-spanning
feature (284 lines, 13 315 vertices), not one blind single-rung pocket. Eight closed detector rings intersect
hidden-reference vertices and all are rejected because chart evidence exists inside them; several do contain
free nodes. The only accepted ring is unrelated to the hidden reference. Therefore the archived `closedct 1/1`
and the 0.0004 tension-over-tensiongeom difference are not evidence of closed-contour value on the actual GR3
depression.

**Wall rule alignment.** The two-sided-copy heuristic added during #191 is rejected under the wall-type
decision above. Until #192 types walls, untyped ENC/COALNE wall nodes in surface paths remain at coastline
datum 0. The stub-depth/every-caller-must-resolve protocol is still a known leak owned by #192 item 1.

**Next evidence constraint.** Do not rerun broad corpora. Exact headline/profile evidence is rerun only after
the central confidence/SegmentIndex performance defect is controlled (#193). #170 and #172 remain external decisions.

**Public source.** No new method; architecture/status consequence of the author decision and the cited spline
sources already recorded below.

---

## 2026-12-08 — #191 product-height architecture: derivative-guided tension variant, no default flip

**Status note (2026-12-09).** Parts of this entry described the then-current branch as if the product
architecture were already rebuilt and used a two-sided wall-copy heuristic. Those parts are superseded by the
2026-12-09 status correction above; the entry is retained as the record of the original intended direction.

**Decision.** The corrected Stage-4 architecture is the existing dense-TIN tensioned continuous-curvature spline
used as the shape-bearing height solve, with the insertion scheduler treated only as mesh topology/scaffolding.
Closed single-rung contour pockets with no interior chart evidence now contribute soft derivative-continuation
targets (`--tension-closed-contour`, default weight 4.0) inside that same solve; they are not a new surface method.
Every inserted/free vertex carries auditable height evidence in `src/interpolate/height_evidence.h`, and tension
reports non-P1/coplanar counts, closed-contour guidance counts, bracket/DEPARE clamp counts, and wall-depth
resolution counts. Wall input depths follow the #107 default: only wall nodes with non-wall chart evidence on both
geometric sides copy the nearest such depth; a wall with an empty dry side intentionally remains at coastline datum 0
because current ENC-derived WALL polylines are predominantly COALNE. Explicit coastline/quay typing remains the open
#107 step-2/format problem and is not solved here.

**Rejected alternatives.** The canonical coplanar-P1 scheduler is not accepted as geomorphological shape evidence.
Stacking Clough–Tocher, Nielson, Hörmann, and tension as parallel product methods is rejected as another method zoo;
those remain validation/display or strip-profile machinery unless a later ticket wires one coherent path. Flipping the
product default is rejected on the current evidence: the blind-pit contract passes, and after the coastline correction
focused GR3CFQQK evidence is positive but narrow — shape ratio 0.9871 to naive, versus 0.9875 for the identical
geometry-only tension control — with only `closedct 1/1`. The controlled mechanism is real, but the incremental
closed-contour contribution on GR3 is still too thinly exercised for promotion.

**Next reruns.** #172 remains open for the author gate on the new machinery. #170 remains undecided. Before either
promotion decision, investigate why focused GR3CFQQK guides only one free node (too few inserted nodes, an overly
conservative ring detector, or a ring that is not truly blind), then rerun the focused GR3 evidence and only afterwards
the broader hold-out corpus. Treat pre-#191 tension numbers from #158–#170 as non-comparable: they were measured while
wall nodes carried the input placeholder zero, whereas #191 now applies an explicit coastline/two-sided-wall input
contract. A wall-type format/ingest decision is still required before real SLCONS/quay walls can be represented
distinctly from COALNE.

**Evidence.** `backlog/glm/derivative_height_contract/REPORT.md`; blind-pit control reaches 31.2% of the hidden
depression with zero residual shelf samples versus 0% for naive/canonical/strip. GR3 figures are archived in the same
directory. This is not a default-change artifact pair under #161.

**Public source.** No new method beyond the architecture decision. The underlying tensioned spline, cotangent mesh
Laplacian, and ODT mesh machinery remain cited in the 2026-12-06 entry: Smith & Wessel (1990), Bobenko & Springborn
(2007), and Chen & Xu (2004).

---

## 2026-12-08 — Author pivot: rebuild Stage 4 around derivative-aware spline heights (#191)

**Decision.** Stop the #190 forensic investigation before completion. The exact local trigger of the GR3CFQQK
missed depression is no longer the limiting knowledge: the architectural defect is already established — the
canonical insertion path can increase mesh resolution while assigning coplanar P1 heights, so derivative-aware
surface work does not necessarily participate in the product shape. The corrective line is not more archaeology;
it is to rebuild the Stage-4 product surface around explicit derivative-aware spline/slope height evidence and
then redo the affected Stage-4 evidence one ticket at a time.

**Invariant restated.** Coplanar P1 insertion is only mesh-resolution scaffolding. Shape-bearing inserted/free
vertices must receive heights from explicit geomorphological evidence — slope direction, normals/gradients,
tangents/curvature, or a cited public spline/profile mechanism built from those quantities — and the evidence
class must be auditable per vertex. Existing machinery (Hörmann profiles, edge-Hermite/Nielson, Clough–Tocher,
tensioned continuous-curvature spline, slope/census/anisotropy fields) must either become part of that product
height architecture or remain clearly labelled non-product validation/display machinery.

**Consequence.** #190 is superseded and parked in `future/`. #191 is the next active Stage-4 corrective ticket.
#172 remains open and its current headline figure is not accepted as Stage-4 closure; the gate must be re-run
after the corrected surface exists. The #170 tension decision is also deferred because the input-height contract
and product architecture are being corrected first.

**Public source.** No new method; author architecture decision. Method citations remain in the original entries.

---

## 2026-12-08 — Architectural drift: coplanar insertion is not geomorphology (#190/#191)

> **Reread 2026-12-14:** height evidence enters through the controls of BRIEF §1.1, not as heights written past the relaxation. See the 2026-12-14 entry.

**Finding.** The project did build derivative-aware surface machinery — least-squares vertex gradients,
edge-Hermite/Nielson, Clough–Tocher C1, and anti-ringing gradient tension on 2026-06-21 (`13ca5d2`,
`d8140a6`, `cb33b06`, `79df7b8`, `e1f0139`). It then drifted out of the product insertion path. On
2026-12-03 the insertion-zoo cleanup (`a0cf37c`) explicitly kept Coons and Clough–Tocher quarantined as
surface/validation machinery, not insertion operators. The canonical scheduler (`54249e4`, #153) shipped
`CoarseFace` with barycentric P1 height — surface-preserving resolution scaffolding with zero shape benefit —
plus only `FlatEar` as a non-P1 strip-profile source. That scheduler became the default (`b2f1d95`) after a
tiny/noise-level corpus win even though the geometry-only `coarseonly` control explained much of it.
`profileSpanning` (`4fa6281`) later added a non-P1 height source, but only under narrow strip/sounding/face
conditions. Display/export paths sometimes used Clough–Tocher while production contour slicing read the TIN
directly, so derivative-aware display machinery could be mistaken for derivative-aware product insertion.

**Decision / invariant.** A coplanar P1 insertion is mesh-resolution scaffolding, never a geomorphology
mechanism. Shape-bearing insertion heights must carry explicit derivative-aware or geomorphological evidence —
slope, normal, gradient, tangent, curvature, or a cited public spline/profile built from those quantities. The
exact method may change, but the height-evidence class must be recorded per inserted point and auditable. A run
whose inserted heights are all or nearly all coplanar must be reported as resolution-only, not as a successful
shape reconstruction. Promotion evidence must include the geometry-only insertion control (`coarseonly`) and
show benefit beyond it; “not worse than naive” is not evidence that a height mechanism earned its keep.

**Consequence.** Stage 4 remains unclosed while #190 investigates the GR3CFQQK shelf/pit artifact. #191 is the
corrective architecture ticket: make height evidence explicit, measure how much insertion is only coplanar
resolution, and wire derivative-aware heights back into the canonical product path or record a precise blocker.

**Public source.** No new method; this is an architecture/process correction. The underlying methods remain
cited in their original entries.

---

## 2026-12-08 — tune/hold-out corpus split and bootstrap promotion intervals (#167)

**Decision.** Knob tuning and promotion are different measurements. `corpus/tune.txt` freezes the five
Band 3/4 → Band 5 pairs used while designing the `#159` tension defaults; `corpus/holdout.txt` freezes
twelve promotion pairs. The shape statistic is the geomean of per-chart hidden-isobath ratios over the
**unique coarse charts** (pairs sharing a coarse chart are not independent shape cells). Every promotion
report prints that geomean with a deterministic 95% bootstrap interval and the per-chart
better/worse/unchanged sign count. The promotion gate is the upper end of the shape interval below 1.0
on the hold-out, with no chart worse than +5%. Guard geomeans also carry an interval; because several
Band-5 truth cells share one coarse surface, the guard bootstrap resamples whole coarse-chart clusters.
A pair with zero overlapping truth soundings is `unmeasured` on the guard axis, not a zero-error success.

**Public source.** Efron & Tibshirani (1993), *An Introduction to the Bootstrap*, Chapter 13 — the
percentile bootstrap confidence interval. The implementation in
`backlog/glm/shape_gate/summarize_corpus_154.py` uses 10 000 resamples, a fixed seed, and a small explicit
xorshift64 generator so intervals are byte-reproducible.

**Reason.** `#154` already showed that sub-percent RMSE promotions were noise, and `#159` was promoted on
the same charts that shaped its knobs. A point geomean on six or seven charts cannot distinguish a real
default-level improvement from a lucky weighting of cells; the small-corpus interval must be shown rather
than rounded away.

**Measurement.** The `#159` promoted tension defaults were re-scored on the frozen hold-out with their
exact flags (`backlog/glm/shape_gate/corpus167_holdout/summary.md`, 24/24 cells, 0 failed):
`shape_geomean=0.9403`, `shape_ci95=[0.8380,1.0259]`, signs 4 better / 3 worse / 0 unchanged,
one chart worse than +5% (`JP44MONC` ratio 1.0939); `guard_geomean=0.9702`, worst measured pair 0.9987,
2 guard-unmeasured pairs. Therefore the promoted defaults **do not survive the hold-out** under this rule.
This is a measurement for the `#170` default decision, not proof that the mechanism is uniformly harmful:
`GR4APP12` improves by 30.5%, while `JP44MONC` worsens by 9.4%.

**Caveats recorded with the decision.** `JP44MONC` does not overlap `JP54MONC/JP54MOND` in the converted
public data (`snd n=0`), so those rows contribute only the coarse-chart shape axis. Also, tension shape
numbers are stable when one command is repeated but not bitwise identical across duplicate fine-cell
invocations sharing the same coarse chart (ratio spread up to 0.0084); taking the worst duplicate leaves
the verdict unchanged. That repeatability defect is outside `#167` and needs separate investigation.

## 2026-12-04 — `leadline densify` builds the canonical surface by default (#153 promoted)

**Decision.** The default of `leadline densify` is the **canonical surface**: the Stage-3 mesh with
the #153 insertion scheduler's points on it (`densifyChartCanonical` / `buildCanonicalSurface`,
`src/densify.{h,cpp}`; both evidence sources, budget 1024, ear guard 0.25, link factor 1.0). `--naive`
keeps the raw Stage-3 P1 mesh without an inserted point; `--strip` (#146 + #147) stays opt-in. The three
modes share one slicing tail (`sliceChartSurface`). "Canonical" is the project's word for the
scheduler's single loop, not a claim about depth truth.

**Public source.** The scheduler's own — unchanged from the 2026-12-03 entry below; the promotion
rests on a measurement, not on a new method.

**Reason.** The 15-pair Band 3/4 → Band 5 corpus of the #152 rule, 135 cells, 0 failed
(`backlog/glm/insert_scheduler/REPORT.md`; `naive` equals the #152 baseline on all 15 pairs):

| variant (budget 1024) | geomean vs naive | worst cell | cells > +2% | rule |
|---|---|---|---|---|
| `sched` — the scheduler | **0.9945** | 1.0060 `AU439145__AU5HIN01` | 0 | MET |
| `coarseonly` — P1 points only, the Lawson-flip control | 0.9976 | 1.0053 | 0 | MET |
| `earsonly` | 0.9959 | 1.0000 | 0 | MET |
| `guardoff` | 0.9910 | 1.0009 | 0 | MET |
| `sched4096` | 0.9955 | 1.0097 | 0 | MET |
| `strip` — ears in census order, same budget | 1.0038 | 1.0807 `NO3B1208__NO5D1211` | 2 | NOT MET |

The promotion rule (geomean < 1.0, no cell above +2%) is met. Honest size: about 0.24% of the 0.55%
comes from inserting any 1024 points (`coarseonly`), so the scheduler's own share is ≈ 0.3%, and it is
uneven — `GR3CFQQK→GR5QQK08` −5.2%, the three NO pairs unchanged (253–431 truth soundings on 178k
nodes). What the scheduler clearly buys is safety at equal budget: census-order strip is worse than
doing nothing on two charts, and ranked live selection beats it on 10 of 15 pairs (`guardoff / strip`
geomean 0.9872). A default that inserted no point was the "triangulate-and-slice" the BRIEF argues
against (BRIEF §0–1). The author ordered the promotion on 2026-12-04 after reviewing the numbers.

**Cost and a fix that came with it.** On `JP34NC8G` (48k nodes) `densify` now takes 11.5 s against 3.2 s
for `--naive`: scheduler 4.9 s, slicing 2.7 s, the invariants line 3.7 s. The first build of this default
took 33 s because `checkIsobathInvariants` ray-cast every charted land area for each of 400k segment
ends (24 s). `LandQuery` (`src/land_mask.h`) now keeps a bounding box per area and reuses the slicing's
land mask: same answers, 4 s. The ray-cast itself is still O(boundary) per query — an index by
y-interval is the known next step, not done here.

**Verified.** The CLI default prints the insertions the corpus measured (`GR4APP12` 900 coarse + 124
ears, `JP34NC8G` 799 + 225); `--naive` and `--strip` `.iso` and stdout byte-identical to the previous
binary; #151 isobath invariants 0/0 on both charts; full Release build clean, `leadline_tests`
414/414 (new: `densify_canonical_is_the_chart_plus_insertions`), scoped `lint.sh` green,
`archcheck --duplication` 63 pairs (baseline 64). Not re-measured after the wiring: the corpus itself —
the default runs the same scheduler with the same parameters as its `sched` variant.

## 2026-12-03 — canonical adaptive insertion scheduler: living candidates on the current TIN (#153)

**Decision.** Insertion candidates are no longer a batch census accepted into the input before a
rebuild. `InsertScheduler` (`src/interpolate/insert_scheduler.{h,cpp}`) keeps living candidates on
`LiveCdt` (`src/cdt.{h,cpp}`): each step pops the best candidate by one metric, revalidates it against
the exact current topology (owner face slot and version, point strictly inside, identity, land, spacing,
height bracket), inserts that one point with a local split plus Lawson legalization, invalidates every
candidate whose owner slot was rewritten, and regenerates only on the newborn and touched faces. No
rebuild after an insertion. Evidence sources are candidate producers, not separate algorithms: the two
ported ones are `CoarseFace` (barycentric P1 height, a resolution need) and `FlatEar` (strip-profile
height at a flat contour bend). The scheduler is **infrastructure and stays out of the production
default**; `leadline densify` remains naive P1 and no depth-quality claim is made — a later corpus
measurement decides any height model built on it.

**Metric.** Candidates are ordered by the chart-visible defect one insertion removes, measured on the
live owner face at proposal time: `benefit = |z − z_P1(p)| × (W / G) × meanEdge`, the isobath-error
area in m² (depth error over the strip's mean slope `G / W`, times the face extent). Ties go to the
oversize ratio `meanEdge / max(1.0 × median contour link, 0.10 × W)`, then to the older serial. A P1
coarse-face candidate carries no height evidence (its z is read off the surface it sits on), so its
benefit is 0 and it ranks behind every ear. That is a statement about evidence, not about change: the
split itself is coplanar, but each insertion restores the Delaunay property with flips that
re-triangulate its ring — on `JP34NC8G→JP54NC8H` 1024 coarse-only points change the sampled depth at
937 of 3862 Band-5 soundings (up to 17.5 m; RMSE 8.508 → 8.464). The corpus therefore carries a
coarse-only control.
The rules and the measurements that forced them are in
`backlog/wip/153_canonical_adaptive_insertion_scheduler.md`; in short: a coarse face needs a charted
rung pair and a measurable width at its centroid (the first version sent the whole budget into a basin
deeper than the last contour); ears need no size gate (the strip path never applied one and #150
measured ears at 5/6 Band-5 wins) and the #150 sounding guard is live for them (it was inert in
`strip_refine` because an ear carried width 0); the link factor is 1.0 (never target finer than the
chart samples; `strip_refine` keeps 0.25 for itself); water validity is LNDARE only — a DEPARE-coverage
rule refused exactly the same 4 387 proposals as LNDARE on GR4APP12 and, vacuously true on `curvy`
(no cartographic soundings there), all 16 candidates that scene has. Groups are
non-atomic: only `point` is inserted, the rest is journalled `GroupDropped` and must be re-proposed.

**Measurement (2026-12-03).** GR4APP12 (92 890 faces, 46 470 nodes), budget 1000: 876 coarse + 124
ears, run 0.75 s, build 2.5 s, peak RSS 94 MB; journal 45 896 generated, 11 071 invalidated (17 ears),
4 815 regenerated; originals moved 0, inverted 0, non-Delaunay 0, missing constraints 0; #151 isobath
invariants 0/0. The same run with the ear guard switched off spends the whole budget on ears (1000
ears, 0 coarse): a live ear always outranks a P1 face, so on this chart the guard is what keeps coarse
resolution in the budget. AU439145 (559 123 faces): build 49.5 s, run 5.5 s, peak RSS 422 MB,
invariants 0/0.
Falsification tests (`tests/insert_scheduler_test.cpp`): ear collapse under an independent coarse
insertion, stale owner never fires, regeneration is a fresh candidate, determinism, invariants on the
real fixture, group semantics, `LiveCdt` legality under random insertions and interior identity against
a rebuild. The initial census is O(faces) once and is dominated by rung nearest-point queries (≈130 µs
per face on AU439145), the cost of one `strip_refine` pass.

**Also fixed here.** `resolveWallNodeDepth` was O(wall nodes × half-edges): `oneRingNearestNonWall`
rescanned the whole DCEL for every wall node. It now builds a vertex → outgoing half-edge index once;
same visiting order, bit-identical depths (13 796 wall nodes on GR4APP12, 0 differences), 1.46 s →
0.002 s there; end to end the scheduler build on AU439145 went 103.9 s → 49.5 s (`LiveCdt`
construction alone had measured 65.9 s there, against 3.3 s for the CDT itself).

**Public source.** Restoring a Delaunay triangulation after a point insertion by flipping edges —
**Lawson, C. L. (1977), *Software for C¹ surface interpolation*, in J. R. Rice (ed.), Mathematical
Software III, Academic Press, pp. 161–194, DOI 10.1016/B978-0-12-587260-7.50011-X**; incremental Delaunay
insertion itself — **Bowyer (1981), *The Computer Journal* 24(2):162–166, DOI 10.1093/comjnl/24.2.162**
and **Watson (1981), *The Computer Journal* 24(2):167–172, DOI 10.1093/comjnl/24.2.167**. Applying the
same flips while never flipping a constrained edge is the Sloan variant the 2026-06-20 entry calls
"equivalent in result" — **Sloan, S. W. (1993), *Computers & Structures* 47(3):441–450, DOI
10.1016/0045-7949(93)90239-A**; why that is enough — a triangulation is a constrained Delaunay
triangulation iff every non-constrained edge is locally Delaunay — **Lee, D.-T. & Lin, A.-K. (1986),
*Discrete & Computational Geometry* 1(3):201–217, DOI 10.1007/BF02187695** (the build phase itself
stays Anglada 1997, DOI 10.1016/S0097-8493(96)00085-4). The flip test — only when the opposite apex is
strictly inside the circumcircle and both new faces are strictly CCW — follows **de Berg, Cheong, van
Kreveld & Overmars (2008), *Computational Geometry: Algorithms and Applications*, 3rd ed., Springer,
ch. 9, DOI 10.1007/978-3-540-77974-2**. The queue is a binary max-heap with lazy deletion — **Cormen,
Leiserson, Rivest & Stein (2009), *Introduction to Algorithms*, 3rd ed., MIT Press, ch. 6, ISBN
978-0-262-03384-8**. Strip heights: Hormann et al., as cited for the strip prior. **The metric is not a
literature method**: it is a project definition (isobath-error area) with a worked example and the
falsification tests above. All DOIs checked against Crossref on 2026-12-03.

---

## 2026-12-03 — greedy edge-split rejected as production insertion after the 15-pair corpus

> **Reopened 2026-12-14:** void as a shape verdict; the *Consequence* below is withdrawn. See the 2026-12-14 entry.

**Decision.** Greedy edge-split + immediate local relaxation is not promoted and `leadline densify`
remains naive Stage-3 P1 by default. Because the corpus verdict is negative, the extracted live
implementation is removed again rather than kept as another experimental insertion path; it remains
recoverable from commit `c562fbb` if a future height-source experiment needs the incremental-topology
scaffold. The measurement logs and corpus runner stay in `backlog/glm/greedy_edge_split/`.

**Measurement.** The binding corpus runner is `backlog/glm/greedy_edge_split/corpus_152.sh`; logs and
summary live in `backlog/glm/greedy_edge_split/corpus152/`. Over all 15 Band 3/4 → Band 5 pairs at
budget 1024, Band-5 SOUNDG RMSE geomean ratio greedy/naive is **1.0010**; worst cell is
`AU439145→AU5HAS01` **1.0096** (`1.457 → 1.471 m`). Every cell satisfies the no-regression clause
(< +2%), but the promotion clause requires geomean < 1.0 and fails. Invariants are clean everywhere
(`bracket_viol=0`, `orig_moved=0`, `inverted=0`, `topo_viol=0`). Over-depth p95/max are essentially
unchanged; absent-isobath deviation is unchanged to slightly worse where present. A budget-4096 probe
on `GR4APP12→GR5V6K02` leaves RMSE at `4.355 m`, so the neutral result is not explained by insertion
density. Edge-kink energy does fall (for example `212811 → 164326` on GR4APP12), confirming that the
mechanism smooths the TIN without supplying a better depth estimator at Band-5 soundings.

**Consequence.** Edge-kink energy is a mesh/smoothness objective, not a fidelity objective. The next
insertion mechanism must choose inserted heights from chart morphology or another independently
validated depth prior; elastic smoothing alone is closed as a production candidate. Stage-5 navigation
work remains deferred until the insertion core has a measured positive mechanism.

**Public source.** No new method; product decision on the project corpus measurement.

---

## 2026-12-03 — insertion zoo cleanup: measured dead ends leave the codebase

**Decision.** Production insertion flags may parameterize insertion cost, budget, spacing, prior
strength, and safety clamps, but must not select mutually contradictory insertion mechanisms. The
production default remains naive Stage-3 P1 because the corpus promotion rule above is still unmet;
strip densification stays experimental opt-in. Greedy edge-split is the next candidate, but it is
lab-only until it is a reusable `src/` module and passes the 15-pair Band-5 scorecard.
When a user explicitly opts into `--strip`, production now uses the best measured strip
configuration (shallow-polarity ears + DEPARE clamp) rather than the corpus-worse ears-only baseline.

**Removed now.** Powell-Sabin is deleted from the build: it had no production caller and its measured
C1 crease was worse than naive P1 (7.4° vs 0.6° in the recorded real-seabed comparison). The orphaned
strip `residualPrior` / `--strip-residual` path is deleted because the Wendland residual field that
superseded it was itself measured corpus-unsafe and removed on 2026-12-02.

**Kept, but quarantined.** Coons and Clough-Tocher remain surface/validation machinery, not insertion
operators. HSS/Hormann remains the strip prior and contour-profile baseline. Skeleton/thalweg/carve
remain geomorphology experiments until their measured insertion closure exists. `tools/patch_lab.cpp`
keeps only the selected greedy mechanism plus numeric parameters; failed ablations live in
`backlog/glm/greedy_edge_split/LAB_LOG.md`, not in permanent flags.

**Public source.** No new method; product decision. Existing methods remain cited in their original
entries and in `docs/ALGO_WIKI.md`.

---

## 2026-12-02 — `leadline densify` defaults back to naive P1; strip path is opt-in (`--strip`)

**Decision.** `densify` runs the raw Stage-3 P1 path by default; the #146–#148 strip path
(flat-ear refinement + elastic relax) is selected with `--strip` (`--naive` is still accepted).
The Wendland sounding-residual field (`sounding_field.{h,cpp}`, `--strip-field`) is removed.
Other strip regimes stay as documented opt-in knobs.

**Reason.** The #148 switch to the strip default (2026-12-01) was never recorded here, and the
15-pair Band 3/4 → Band 5 study on the same day (`backlog/glm/enc_breakthrough/REPORT.md`, `ef783dc`)
measured the ears-only default **corpus-worse than naive**: geomean Band-5 SOUNDG RMSE ratio 1.050,
US5BALAF +77%, US5BALAE +13.3%, US5BALAD +6.3%, NO5D1211 +8.4%. The best measured opt-in combination
(`--strip-ears-shallow --depare-clamp`) is corpus-neutral (1.003), not a win. A default that does worse
than doing nothing contradicts the v1 canon (chart-preserving advisory reconstruction). The Wendland
field was killed in the same study (US5BALAF +27.7%; extrema-anticorrelated residuals defeat any
positive kernel) and had no remaining caller outside the lab flags.

**Promotion rule.** The strip path may become the default again only with a corpus-wide geomean below
1.0 on the Band-5 scorecard, no single cell worse than +2%, and a gate image in `gates/`.

**Public source.** No new method; product decision. Methods kept are cited in GLOSSARY (Morton
order, STR R-tree, added today) and earlier in this log (Hormann et al. strip profile).

---

## 2026-07-18 — 133: real-ENC ingest is one-to-one (native S-57 integers + exact integer rescale)

**Decision.** `tools/enc_to_chart.py` carries the source's own S-57 coordinates — `round(lon*1e7)`,
`round(lat*1e7)` (COMF = 1e-7°) — shifted to zero and scaled per axis by **integers** `rx/ry ≈ cos(lat0)`.
No re-projection of the geometry, no re-rounding. The chart format carries per-axis `scaleX scaleY`
(`SparseChart`, `META`, `Quantizer`), `readChart` stays backward-compatible with the legacy single-scale
form. The ingest reports `collapsed = distinct-source − distinct-grid` and **exits non-zero on collapsed>0**.

**Source.** IHO S-57 ed.3.1 (coordinates already quantized via COMF/SOMF — verified COMF=1e7 exact on this
corpus). Anisotropy handling is elementary: `orient2d` sign is invariant under positive diagonal scaling
(topology exact regardless), and a continued-fraction integer ratio `rx/ry ≈ cos(lat0)` makes the grid
near-isotropic for `inCircle`/Delaunay while staying exact — no cited algorithm, only integer arithmetic.

**Reason.** Integer subtract + integer multiply is injective and order-preserving, so the transfer is
one-to-one: distinct charted vertices stay distinct, every orientation is the source's own. Measured on all
602 cells: **collapsed=0** (the cm stopgap of #129 still merged 31), crossings 0/602, US409860 builds with
`origBad=0`. Bound: `rx*span_x, ry*span_y ≤ kGridMax` (grid.h) keeps `inCircle` exact in `__int128`; the
widest cell fits with the integer-ratio search never exceeding it (worst residual anisotropy 5.07%). The
equirectangular *metric* (metres per grid unit) is unchanged and still ~0.65% wrong — that is task **#134**,
cleanly separable now that geometry is exact integers and metres are a read-only conversion.

---

## 2026-07-18 — 135: Quantizer carries a per-axis scale (scaleX, scaleY); scale() removed

**Decision.** `Quantizer` exposes `scaleX()`/`scaleY()` (no single `scale()`); every metre↔grid conversion
declares which axis it means. A single-scale (isotropic) convenience constructor stays for synthetic
charts. Not a cited method — an internal refactor forced by #133's anisotropic grid; clean-room N/A.

**Reason.** With one scale an axis confusion is untestable (swap is a no-op when scaleX==scaleY). Gated by
an anisotropic fixture proven to fail on a deliberate axis swap; completeness of the conversion proven by
deleting `scale()` and letting the compiler enumerate stragglers. Behaviour byte-identical on today's
isotropic charts. Diagnostics that convert lengths/areas use scaleX as a representative pending the
rigorous per-axis version (**#137**).

---

## 2026-07-17 — 129: real-ENC ingest grid = centimetre (SUPERSEDED 2026-07-18 by 133 — read the amendment)

> **SUPERSEDED — 133 LANDED 2026-07-18.** `enc_to_chart.py` now carries the S-57's own lon/lat integers
> (COMF=1e-7 deg), shifted to zero and exact-integer rescaled to near-isotropy — an injective, one-to-one
> transfer. Measured on all 602 cells: **collapsed=0 everywhere** (was 31 at cm), crossings 0/602, US409860
> builds with origBad=0. The chart format (`META`) now carries per-axis `scaleX scaleY`; readChart stays
> backward-compatible with the legacy 3-token cm charts. Commits 9b548b9 / 4a97600. The cm grid below is
> history.
>
> **AMENDMENT (2026-07-17, author steer "один в один надо переносить").** This decision is a stopgap, not
> the answer, and the reasoning below contains the flaw that gives it away: it argues from *margin*
> ("perturbation ≤0.5 cm") where the invariant needed is *injectivity*. Measured after the fact: the cm
> grid still welds **31 distinct source vertices** together across 18 of 602 cells (dm welded 472 in
> US409860 alone). A transfer that merges charted vertices is a simplification of the source, which the
> project forbids. Superseded by **task 133**: read the S-57's own integer coordinates one-to-one.

**Decision.** `tools/enc_to_chart.py` projects lon/lat onto a **centimetre** grid (`SCALE = 100`), not
the decimetre grid used until now. The CDT's crossing-constraints guard and its test stay exactly as
they are.

**Reason.** The ingest grid is not a display preference — it decides whether the source's topology
survives. Rounding to decimetres moved chart vertices by up to 5 cm and flipped them across features they
only *touch* in the ENC, manufacturing crossing constraints the chart does not contain: 5 of 577 cells
died in `delaunayConstrained` and were silently dropped from every mesh-based промер. Proven against the
raw S-57 in exact rational arithmetic — e.g. in US409860 the 0 m DEPCNT and the COALNE coastline share
their terminal vertex *exactly*, and only our `round()` made them cross. Our grid was **coarser than the
source's own quantum** (S-57 COMF ≈ 1e-7° ≈ 1.1 cm), so we re-quantized on top of an already-quantized
chart and destroyed a guarantee the source had paid for.

**Why cm and not finer.** Ceiling, not tuning: coordinates must stay within `kGridMax` (`grid.h`) so
`inCircle` is exact in `__int128`. The widest cell in the corpus (US3HA04M, ~655 km) reaches 6.5e7 at cm
(margin ×8.2) and would overflow at mm. So cm is the finest *uniform* grid that keeps predicates exact.

**Verification.** `tools/crossing_audit --brief data/enc/*.chart` → **0 crossings / 602 cells** (was 5/577
at dm). US409860 builds a mesh, `case1_cv` runs on it, `chart_audit` reports `origBad=0`. The guard still
fires on genuinely crossing synthetic input (`cdt_test.cpp::constrained_rejects_crossing_constraints`).

**Honest limit — and the reason this is superseded.** cm buys margin (perturbation ≤0.5 cm), it does not
prove safety: a cell with sub-cm clearance could still flip, and 31 source vertices still merge. That
sentence was written as a caveat and should have been read as a refutation: margin is not an invariant.
`crossing_audit` stays as the permanent instrument over the corpus, and the guard stays up. Discriminator
if it ever fires again: *a genuine crossing survives grid refinement, a quantization artifact dies.*

**Not a v2-relax.** No snap-rounding, no epsilon, no moved originals in the pipeline: this changes only
how the ENC is read into a chart. Downstream, chart vertices remain immutable and predicates exact.

---

## 2026-06-27 — 086: corner-smooth the SYNTHETIC test chart (pointwise Chaikin), not the pipeline

**Decision.** When synthesizing the synthetic test chart from the analytic DEM, after Douglas-Peucker
thinning, **round contour corners sharper than 120° (deflection > 60°) by pointwise Chaikin
corner-cutting** — replace only the sharp vertex with two cut points at ¼ toward each neighbour,
snapped to the integer grid. Points are added ONLY at sharp corners (measured +2/+3/+2 verts per level,
not the ×8 of global Chaikin). This makes the *test chart* resemble a real chart's smooth, generalized
isobaths so the upscale-vs-DEM comparison is honest. The synthetic smoothed contour is the immutable
SOURCE the pipeline reproduces; the held-out DEM remains ground truth. Endpoints and break-line
(wall) vertices are never rounded. **Applies to the synthetic fixture only — never to real ENC
contours** (already cartographer-generalized).

**Source.** Chaikin 1974 (*Computer Graphics and Image Processing* 3(4):346-349; limit = uniform
quadratic B-spline, Riesenfeld 1975); IHO S-4 / Skopeliti, Tsoulos & Pe'eri 2021 (isobath
generalization is smoothed, not just simplified). (Public.)

**Reason.** The marching-squares contours of the analytic DEM carry sharp spikes/acute corners
(measured deflection up to 115°) where a level grazes a feature — these do not occur on real charts,
so an un-smoothed fixture is a dishonest stand-in. Tried first and REJECTED: dropping sharp vertices by
angle threshold (pure subset) — it cascades and destroys genuinely curved contours (level-20 collapsed
31→1 segment), because deflection cannot tell a spike from a coarsely-sampled tight curve. Chaikin
rounds both without deleting curves.

**Scope/caveat.** Cut points are CONSTRUCTED (not on the original polyline) — this goes beyond v2-relax's
≤1-cell bound, hence its scope is *chart synthesis*, not pipeline densification (v1 §3 "new points only
inside faces / on constrained edges" still governs the pipeline). Snap-to-grid keeps predicates exact.
Bracket verified on real data: smoothed vertices stay ≤18 mm off their true isobath (levels 5 m apart →
no crossing); all 230 tests green. Diagnostics kept in `tools/contour_density` (`reportAngles`,
`reportLevelFit`, `reportJunctions`).

---

## 2026-06-22 — Off-center / size-bounded sliver insertion instead of circumcenter (anti-cascade)

**Decision.** The Steiner point of a thin sliver is placed NOT at the circumcenter (on a dense
chart it flies far relative to local scale → creates short edges → new slivers → runaway cascade),
but **off-center**: on the bisector of the SHORTEST edge, closer to it, with distance BOUNDED by
local scale — so no edge shorter than the local step is created and there is no cascade.

**Source.** Üngör 2009 *Off-centers: a new type of Steiner points for computing size-optimal
quality-guaranteed Delaunay triangulations* (Comp. Geom. 42(2):109–118, DOI
10.1016/j.comgeo.2008.06.002; conf. LATIN 2004, LNCS 2976). Sizing/grading and Local Feature
Size basis: Ruppert 1995 (J. Algorithms 18(3):548–585, DOI 10.1006/jagm.1995.1021); Shewchuk 2002
*Delaunay refinement algorithms...* (Comp. Geom. 22(1–3):21–74, DOI 10.1016/S0925-7721(01)00047-5).
Over-refinement cascade warning on dense input: Tournois et al. 2009 *Interleaving
Delaunay Refinement and Optimization* (ACM TOG 28(3), SIGGRAPH); Chew 1993; Miller–Pav–Walkington
2003 *When and Why Ruppert's Algorithm Works*. (All public.)

**Reason.** Circumcenter insertion measurably produced +39400 points (mesh ×2.6) on US5NY1CM without
converging — classic over-refinement / sizing violation. Off-center structurally does not create
a short edge → breaks fan self-reproduction (JOURNEY §45–46).

**Our specialization (mini know-how, NOT from literature).** Local scale taken as **median edge
length of the BOUNDING fan contour × k** (k≈1.5–2), not LFS / radius-edge β. The principle
(bounding insertion by local scale) is public; the proxy "contour median × k" and constant are ours.
Plus: targeting ONLY depth-spanning slivers (flat=invalid-flat skipped), fan-cluster 1..N, snapping
off-center point to integer grid (≤1, v2-relax), exact integer predicates. Acceptance — real chart
(angles + node count), in progress (branch task/077b-offcenter).

---

## 2026-06-22 — CDT performance: walk-based point location instead of O(n²) scan

**Decision.** `cdt::delaunay` (Bowyer–Watson) no longer searches for "bad" triangles by linear scan
over the ENTIRE mesh for each inserted point. Now during incremental insertion **triangle adjacency**
is maintained (internal `nbr_` — neighbor through each edge), and the point is located by
**walk**: jump-and-walk seeding (deterministically, without RNG — fixed step over ~n^(1/3) vertices)
→ Lawson-walk through neighbors across the edge the point crossed (exact `orient2d`); the
Bowyer–Watson cavity grows by **BFS over neighbors** (`inCircle` only at the cavity boundary, not
over all faces). The public `Triangulation` (vertices+triangles) is unchanged. In the constraint
insertion phase the same shift: `EdgeMap` became `unordered_map` and is maintained **lazily**
(rebuilt only after a real cavity reconstruction), and checking "is the constraint already an edge?"
is O(1) by map instead of O(triangles).

**Source.** Mücke, Saias, Zhu 1999 *Fast randomized point location without preprocessing*
(jump-and-walk; here — deterministic sampling instead of random); Lawson 1977 (straight-walk);
Bowyer 1981 / Watson 1981 (incremental Delaunay insertion); Shewchuk *Triangle* (adjacency support
as walk structure). (Public.)

**Reason.** On a real chart (24k–57k nodes) assembly dropped from tens of seconds to ~1–3 s
(US5NY1CM: ~16.5 s → ~1.3 s; US5CA13M: ~92 s → ~3.3 s). ONLY which faces are tested changes
(locally, not globally) — NOT how the sign is computed: predicates remain exact integers (CLAUDE.md §3).
Delaunay is unique → the output is **set-identical** to the previous one (vertices bit-for-bit,
triangle set matches; only triangle order differs — semantically insignificant). Verified by diff
against the previous implementation on two real charts and a fixture; determinism — byte-for-byte.

---

## 2026-06-22 — v2-relax: data may move within ≤1 cell (snap-rounding allowed)

**Decision.** The v1 constraint "originals immutable / zero deviation" and §3 clause "no
snap-rounding" are lifted. New points may be rounded to the integer grid; original constrained
vertices/edges may shift — but ANY shift is bounded by **≤1 quantization unit** (one cell,
≈ fractions of mm on real S-57). Predicates remain EXACT integers (snapped point is integer →
robustness preserved). The bracket invariant is untouched. Consistency is reformulated:
originals reproduced to within ≤1 cell, not bit-for-bit.

**Source.** Hobby 1999 *Practical Segment Intersection with Finite Precision Output*;
Halperin & Packer 2002 *Iterated Snap Rounding* (bounded displacement + absence of
topological discontinuities). (Public.)

**Reason.** Zero-deviation was a self-imposed rule; the product is advisory and for human visual
perception, where a one-cell shift is imperceptible. Unlocks circumcenter/segment-split sliver
refinement, PRESERVING the integer grid and exact predicates (unlike doubles+Shewchuk-kernel 073,
which loses integer coordinates). Measured: spike 074 (snap — 0 inversions, 2% collisions),
spike 073 (doubles — min-angle 0.012°→6.9°).

**Scope/caveat.** The headline claim "every original reproduced exactly" is softened to "±1 cell"
— a deliberate change to the article narrative. The relaxation is NOT required for the defold-by-Z
path (it does not touch the constitution); apply only if defold-by-Z proves insufficient — see 072.

**2026-12-09 reconciliation.** This entry did record a DECISIONS-level relaxation, but it never amended
`BRIEF.md`; BRIEF §1/§7/§8.1–8.2 therefore still govern the pipeline. Until the author explicitly amends
BRIEF, this entry is historical design evidence, not operative permission to move original chart vertices or
edges. See the 2026-12-09 v2-relax status correction at the top of this file.

---

## 2026-06-19 — Exact integer predicates instead of double

**Decision.** Geometric predicates (orient2d, incircle) are computed exactly in integer
arithmetic (`__int128`), not in `double`/`long double` with epsilons.

**Source.** Shewchuk 1997 *Adaptive Precision Floating-Point Arithmetic and Fast Robust
Geometric Predicates*; Kettner et al. *Classroom Examples of Robustness Problems in Geometric
Computations*. (Public.)

**Reason.** In `double` the sign of the determinant on long near-collinear edges is effectively
random (rounding error exceeds the true value). Increasing double precision only shifts the
threshold. The integer sign is always mathematically exact. This is both legally clean (public/standard)
and technically cleaner than the naive double approach (BRIEF §2).

---

## 2026-06-19 — Coordinates on an integer grid with range constraint

**Decision.** Coordinates are stored as `std::int64_t` on a fixed grid; the working range is
bounded by `|x|,|y| ≤ 2^30` (see `kGridMax`). orient2d is exact in `__int128` for the full range;
incircle (determinant of 4th degree in coordinates) is exact in `__int128` at this bound —
~48·R⁴ < 2^126 for R ≤ 2^30.

**Source.** IHO S-57 ed.3.1 (coordinates are already quantized via COMF/SOMF).

**Reason.** Grid ≤ 2^30 (~1.07e9) comfortably covers a sub-meter-resolution chart at ~1000 km
scales and keeps incircle within `__int128` without big-int. If real data requires a larger range —
big-int fallback (boost::multiprecision) as future work, with an entry in THIRD_PARTY.md at that time.

---

## 2026-06-19 — Own minimal test harness instead of Catch2 (at start)

**Decision.** For unit tests of the foundation we use a custom header-only harness
(`tests/test_harness.h`: `CHECK`/`REQUIRE` macros, test registry, `main`). No external
dependency. (Task 002 assumed Catch2 — this is a deliberate deviation.)

**Source.** — (infrastructure; no domain source required).

**Reason.** Toolchain — AstraLinux g++ 8.3 / clang 11 (partial C++20, `-std=c++2a`). Own
harness: offline, deterministic, zero dependency (CLAUDE.md "dependencies minimum"), no risk
of Catch2 v3 incompatibility with gcc 8.3. Can switch to Catch2 later if its features are
needed — the decision is revisable.

---

## 2026-06-19 — Real raster ingest via rasterio at the Python boundary

**Decision.** Reading a real DTM (GeoTIFF/NetCDF) is handled by a thin Python converter
(`tools/ingest_dtm.py`) using `rasterio` (ships GDAL as a wheel): elevation → positive depth,
lon/lat → local metric frame, writing our text `truth.grid`. All geometry remains in C++
(`TruthField::readText` → the same pipeline as for synthetic data).

**Source.** GDAL / rasterio — public, permissive (MIT/X11 style).

**Reason.** System GDAL is not installed (no sudo); `rasterio` wheel provides GDAL without a
system install. The converter is **I/O only at the ingest boundary, not geometry** (CLAUDE.md §4);
the geometric core never sees GDAL. The alternative (C++ GDAL API) is heavier to build/link —
revisable if ingest needs more.

---

## 2026-06-19 — Coarse isobaths via marching squares

**Decision.** Extraction of coarse contours from the dense truth (`contour_extract`) uses the
marching squares algorithm (walking truth grid cells, linear interpolation of level crossings
across cell edges). Contours are built at the ingest boundary; their vertices then land on the
integer grid as immutable nodes (geometry in C++).

**Source.** Lorensen & Cline 1987 *Marching Cubes* (SIGGRAPH); marching squares — standard
2D analogue, widely published. (Public.)

**Reason.** Standard, simple and deterministic way to extract isolines from a regular truth field.
Used only to build the *input* (coarse chart) — not for final surface contouring (that will use
TIN face-marching at Stage 3). The regular grid here is the truth/held-out field, not the primary
pipeline structure (TIN-only not violated, CLAUDE.md §2).

---

## 2026-06-19 — Delaunay triangulation: own Bowyer–Watson implementation (Stage 2 start)

**Decision.** The base (initially unconstrained) Delaunay triangulation (`cdt::delaunay`) is an
own implementation of the incremental **Bowyer–Watson** algorithm using exact predicates (`orient2d`/
`inCircle`). Super-triangle is added and removed; the result contains only the input vertices.
External `Triangle` (Shewchuk) **not used** — own CDT was chosen (THIRD_PARTY "planned").

**Source.** Bowyer 1981 *Computing Dirichlet tessellations*; Watson 1981 *Computing the
n-dimensional Delaunay tessellation*. (Public.)

**Reason.** Own implementation keeps dependencies minimal and permissive (CLAUDE.md §4), and
we must own the DCEL/topology anyway. Bowyer–Watson is simple and fits the ready exact predicates.
**This is only the Stage 2 start** — constrained edges (contours/coastlines), break-edges with
walls, and DCEL are next; the Stage 2 gate (raw TIN with walls, "nothing flows") is not yet built.

---

## 2026-06-20 — Constrained Delaunay: edge insertion via Anglada (pseudopolygon), not Sloan-flip

**Decision.** Constraints (contour/coastline/wall edges) are inserted into the complete Delaunay
thus: for a segment `(vi, vj)` not yet an edge — find the triangles it crosses by adjacency walk,
delete them, and **re-triangulate the two pseudopolygonal cavities** on both sides of the segment
using Anglada's recursive procedure (at each step take the vertex that yields the Delaunay triangle —
no other cavity vertex strictly inside its circumcircle; `inCircle`). Then the edge is marked
constrained. Restoring Delaunay by a separate Lawson pass is **not needed**: the pseudopolygonal
triangulation is already locally Delaunay inside the cavity, and the constrained edge is inviolable.
Constraint endpoints are existing vertices; no new points are introduced.
**Crossing constraints** (which would require a constructed point) are detected and explicitly
reported, not snapped (v1 — one chart, no edge–edge; CLAUDE.md §3, BRIEF §8).

**Source.** Anglada 1997 *An improved incremental algorithm for constructing restricted
Delaunay triangulations* (Computers & Graphics 21(2)); Sloan 1993 *A fast algorithm for
generating constrained Delaunay triangulations* (Computers & Structures 47(3)). (Public.)

**Reason.** Anglada's pseudopolygonal path gives a correct CDT without a global flip cycle and
naturally uses our exact `orient2d`/`inCircle`. The Sloan variant (insertion + Lawson-flips)
is equivalent in result but requires careful protection of constrained edges from flipping at
each flip — an extra source of errors. The choice is revisable if profiling shows a bottleneck.

---

## 2026-06-20 — Stage 3: P1 interpolation + TIN contouring (naive baseline)

**Decision.** Stage 3 builds a **deliberately naive** surface over the CDT and cuts dense isobaths:
- **Interpolation** — P1 (linear, barycentric) per face: the unique affine plane through three vertex
  depths. Coons and refinement vertex insertion are **deferred** (smoothing would hide the terraces
  the gate must show, and would anticipate Stage 4). No vertices are **added** to the TIN —
  the face cross-section is computed directly from three corner depths (originals-exact trivially
  holds; "no constructed TIN points → no snap", CLAUDE.md §3).
- **Contouring** — **face-marching over triangles** (TIN analogue of marching squares): on a face
  level `L` crosses exactly two straddling edges → one segment; point `p=P+t·(Q−P)`,
  `t=(L−zP)/(zQ−zP)` in `double`. Tie rule `z≥L = "above"` (consistent-corner, no T-junctions);
  `t` computed only on strictly opposite-sign edges → no division by zero. Edge direction is
  canonicalized by ascending vertex index (byte-identical shared intersections, determinism).
  Segments are **unstitched** (contract same as `contour_extract`; polygonization is future work, BRIEF §8).
- **Isobath points — output geometry in `double`**, NOT TIN vertices and NOT placed on the integer
  grid (type `Segment` intentionally NOT reused — it would quantize the intersection fraction;
  we introduce `IsoSeg{double …}`). Exact predicates remain for TIN geometry.
- **Wall node depth** — placeholder 0.0 is replaced BEFORE interpolation (otherwise a spurious
  shallow "spike" in deep water): each wall node gets the depth of the **single nearest non-wall
  neighbor** from the one-ring DCEL (edge length squared; ties → smaller index). Deterministic,
  from the chart (not from truth). **Honest:** a single z value does NOT convey the bilateral
  discontinuity (analytic: wallStep≈7 m) — true bilateral walls = z-duplicate coincident vertices —
  **deferred to Stage 4** (BRIEF §8).
- **The "zero-plan-area wall face" branch** (§6) is **not needed** in the v1 mesh: a wall is a
  break-EDGE between faces with positive area; CDT never produces a degenerate face (`makeCcw`).
  Instead of dead code — a designed-in trip-wire: `assert orient2d(face)≠0`. Walls are barriers
  **by construction**: cross-section is per-face and never crosses `neighborFace` (past the wall = −1),
  the isobath terminates at the wall edge and does not "leak".

**Source.** de Berg, van Kreveld, Overmars, Schwarzkopf *Computational Geometry* 3rd ed.,
§9 (TIN, piecewise-linear height field, triangular mesh contouring); Peucker, Fowler, Little, Mark
1978 *The Triangulated Irregular Network*; Lorensen & Cline 1987 (tie convention for 2-simplex);
Shepard 1968 *A two-dimensional interpolation function…* (k=1 nearest-neighbour gap-fill for
wall node depth). All public.

**Bracket invariant — honest scope.** BRIEF §7 "12 does not leave 10–15" in the full
*geographic* sense (isobath point L inside the strip between source contours Slo/Shi) requires
strip polygonization — not available (deferred). What we verify now: **cross-section consistency** —
each `IsoSeg` at level L lies on a face whose corner-depth range contains L, and `t∈[0,1]`
(plus specific manual/boundary cases and determinism). This is a by-construction guarantee + regression
guard, NOT a deep geographic property — labeled as such. Guards against depth-0 spike live in
`wall_depth_test` (wall node ≠ 0 and equals real neighbor). Full geographic bracket —
when polygonization appears (Stage 4+/validation). *Skeptic conclusion, important:* depth-0 spike is
a fidelity defect (fake "bull's eye" near a wall, visible in the gate and in Stage 6 RMSE-vs-truth),
NOT a structural bracket violation; hence its test is separate, in `wall_depth_test`.

**Reason.** Naive P1 + face-marching — standard, simple, deterministic baseline;
terraces/breaks are visible in the gate and motivate Stage 4 geomorphology. Everything on existing
predicates and DCEL, no new heavy dependencies.

---

## 2026-06-20 — Stage 4: geomorphology scope (aniso-evaluator beats naive; heavy deferred)

**Decision.** The headline stage is reduced to the minimum set that **measurably** beats naive on
held-out truth (§7), while preserving Consistency and Bracket by construction. In v1 scope:
- **Surface sampler** (`interpolate/sample`): point-location by DCEL walk using exact `orient2d` signs
  + barycentric P1 `z` (λᵢ = orient2d(sub-tri)/orient2d(face), numerators in `__int128`, one
  double division). Walls/hull — barriers (neighborFace=−1); query outside hull / in wall shadow →
  `optional` empty. **This was the missing foundation** — §7 requires a surface sampleable at any
  (x,y); without it the headline number cannot be computed.
- **Per-face gradient/slope/aspect** (`geomorph/slope`, task 024): grad z = Σ zₖ·grad Nₖ, 2A from
  exact orient2d (sign exact, division only in double domain). nz≠0 guaranteed by orient2d≠0 — **no
  protective epsilon** (banned by constitution).
- **Plan curvature kc** (subset 025): sign distinguishes channel (kc<0) from bank (kc>0); LSQ quadric
  over 1-ring; when slope<eps, kc is not emitted (confidence~0). Other curvatures — deferred.
- **Estimator seam** (NVI base, NOT `IEstimator`) + `linear` + `aniso` — the only justified
  abstraction (two real cases exist now).
- **Anisotropic (steered) interpolation** (030 a+c) — **the headline operator**: structure tensor
  S(v)=Σ A_f g_f g_fᵀ / Σ A_f over 1-ring → closed 2×2 eigensolve → θ, coherence c=(λ₁−λ₂)/(λ₁+λ₂);
  metric M=Rᵀ diag(1,1/a²) R, a(c)=1+(a_max−1)·c; Gaussian steering weight over k-ring (support
  terminates at walls). Convex weights over ORIGINAL nodes + **hard clamping to [min,max] of containing
  face corners** ⇒ bracket preserved by construction; c→0 ⇒ isotropic == naive on flat/saddle.
  This is a **per-face evaluator**, NOT vertex insertion: the surface stays P1-on-mesh, face-marching
  and the Stage 3 bracket proof are untouched; for the gate, the evaluator is applied at existing
  TIN vertices → second TinField → same `contourLevels`.
- **Confidence field** (031): C(v)=exp(−(α·(d/d_ref)²+β·κ/κ_ref))/(1+γ/ρ) ∈ (0,1], C=1 at constraints.
  Anti-decorative: binning C against held-out |error|, asserting monotonicity (test with teeth on
  shuffled C). §0.5: uncertainty is **shown** (alpha/hatching), not signed off.
- **DEPARE real-vs-coded discriminator** (032) — **transparent FLAGGED frontier**: {Wall,
  InterpolatedSlope, Ambiguous}; Ambiguous is mandatory and non-degenerate; effect on surface —
  only "keep wall as barrier vs let coded seam interpolate". **The discriminator itself has no
  verified public source → needs-citation stop-flag** in header/here/article
  (S-57 DRVAL1/2, SLCONS, COALNE, SOUNDG semantics — cited). Not claiming this is solved.
- **Validation** (`validate/`, 038/033): sample BOTH surfaces at truth nodes → RMSE/meanAbs/maxAbs
  overall and **by region** (channel/bank/slope/flat) → reductionPct. Region mask is computed from
  SeabedParams **only on the validation side** (truth-side), unreachable from geomorph/ or interpolate/
  (truth does not become input, BRIEF §1/§4).

**Source.** Methods and DOIs — in `docs/GEOMORPHOLOGY_METHODS.md` (dossier). Key: Nentchev PhD TU Wien
§4.1.3 (per-face P1 gradient); Peckham 2011, Krcho 1991 / Mitasova-Hofierka 1993 (plan curvature;
Zevenbergen-Thorne 1987 — only cross-check in test, raster stencil in pipeline banned);
Takeda-Farsiu-Milanfar 2007 IEEE TIP (structure tensor + steering kernel); Farin (barycentric),
Shewchuk 1997 (exact predicates); Amante-Eakins 2016, Heuvelink-Pebesma 2002 (confidence);
IHO S-57 Ed.3.1 (DEPARE semantics). All public/verified in dossier.

**Calibrated compositions (stop-flags, NOT published algorithms, NOT "as in the old system").**
The a(c) transition, confidence functional form, and DEPARE thresholds — deliberate engineering
compositions of the project, tunable ONLY to reduce per-region RMSE, never "to match the old
pipeline". If such steering is attempted — STOP and re-derive from a cited method.

**Deferred (designed, not built — recorded in dossier so the article says "designed-deferred",
not "unknown").** Refinement vertex insertion (040 — evaluator beats naive without remeshing); flow
accumulation (026/027); thalwegs/channel network (028); ANUDEM carving (029 — on smooth analytic
seafloor there are no spurious pits, carving would be an invisible no-op, "not visible — not done");
Clough-Tocher C1 (breaks the guarantee "level crosses exactly 2 straddling edges" and bracket);
profile/tangential/principal curvatures; LVA kriging; DEPARE as active surface editor and
multi-chart (BRIEF §8).

**Reason.** The aniso-evaluator is a directed (not merely smoothing) way to improve the surface
between sparse constraints, measurably reducing RMSE in channel/slope, while being cheap, deterministic,
and preserving Stages 2–3 invariants without changes to the geometric core (Open/Closed: operators
are new files). Honest: on smooth analytic data the gain concentrates in channel/slope, ~neutral
on flat — reported by region, not fitting a global number; the real test is rough real data.

---

## 2026-06-20 — Stage 4: CORRECTION — geomorph does NOT beat naive (honest negative result)

**Decision.** The 2026-06-20 entry (Stage 4 scope) expected that the anisotropic estimator would
measurably reduce RMSE versus naive (§7 headline). **Measurement disproved this.** The implemented
operators (steered weighted mean; then anisotropic quadratic MLS — Lancaster-Salkauskas 1981 /
Levin 1998) are **consistently WORSE than naive** on both fixtures: analytic channel −38…−47%, real
EMODnet trough overall −23…−32% (iso- and anisotropic). Therefore: (1) we do NOT present the gate
"geomorph beats naive"; (2) the validator test asserts correctness of the measurement and determinism,
NOT a false gain; (3) parameters are NOT tuned for the number (stop-flag 030 observed — "tune only
to reduce RMSE, never for the picture"; there is no reduction here, and this is reported honestly).

**Source.** — (negative result of own measurement against held-out truth, §7).

**Reason.** P1 interpolation on Delaunay-TIN is interpolating (passes exactly through all nodes),
exact on linear data, never undershoots; on a sufficiently dense, well-placed mesh it is hard to
beat with approximating methods (kernel-mean, MLS) that overestimate curvature from sparse data and
blur. This is exactly the "human-years frontier" from BRIEF §6/§8 — not claiming it is solved. The
value of the geomorphology layer is redefined: DESCRIPTION of morphology (slope/aspect/structure/
coherence) + confidence FIELD (§0.5), not accuracy improvement on these smooth fixtures.
Actually beating P1 (Clough-Tocher C1 / natural-neighbour / regularized spline) — a separate
frontier task, deferred. **Geomorphometry and sampler/validator remain — they are correct and
under tests; it was the validator that surfaced this result (skeptic discipline worked).**

---

## 2026-06-20 — 054: wall = vertical fault (z-duplicate), side from data

**Decision.** A wall/quay (constrained edge with `wall` flag) holds the design depth right up to the
edge and breaks it ACROSS → this is a **vertical fault**: C0 HEIGHT jump, two z values at the same
(x,y) — water side deep, landward side shallow. NOT a "hard breakline" (that breaks only slope, C1,
remaining positionally continuous — that is about channel axes / ridges, task 055). A wall node has
two z values on opposite sides; the vertical = the wall itself. "Which side is water" is taken FROM
DATA: the deeper incident face = water (consistent surface orientation — wall normal points to water),
not a heuristic-by-eye. No side data → fall back to current single-z (= naive). Implementation —
branch in the stage4-evaluator (Open/Closed: new file + 1 registration point); geometric core and
TIN nodes are not touched (originals-exact, wall remains a DCEL adjacency barrier).

**Source.** Esri ArcGIS 3D Analyst, "Breaklines in surface modeling"
(desktop.arcgis.com/en/arcmap/latest/extensions/3d-analyst/breaklines-in-surface-modeling.htm —
verified, fetched HTTP 200): vertical fault — "more than one z-value for a given x,y location; an
elevation exists at the same x,y location at both the top and bottom of the fault"; functional
surface stores one z per (x,y) → represented as two parallel breakline sides (top-z /
bottom-z). Textual backup: Maune, D.F. & Nayegandhi, A. (eds.), *Digital Elevation Model Technologies
and Applications: The DEM Users Manual*, 3rd ed., ASPRS 2019, ISBN 978-1570831027 (bibliography
verified; exact page citation NOT checked — unverified). Search/verification: deep-research 2026-06-20.

**Reason.** Closes the z-duplicate explicitly deferred in 020 ("single z does NOT convey the bilateral
wall discontinuity"). Naive smears the bottom as a gentle ramp to the quay — physically impossible
(vessels moor there, bottom dredged to navigational depth). Vertical fault — public, patent-clean
technique; Esri terminology distinguishes it from hard breakline, removing the clean-room risk of
"reconstruction from memory". Side from geometry/depths (not by eye) keeps stop-flag 054 closed.

---

## 2026-06-21 — 055: crease edges by dihedral angle (method public, threshold — own calibrated)

**Decision.** A TIN edge is marked as crease (continuity barrier — ridge/channel/brow, hard
breakline) if the angle between the normals of two adjacent faces (dihedral) exceeds a threshold.
**Method** is taken from public sources; **the specific threshold is our own calibrated choice**
(no principled recommended value exists in the literature — see below), tuned against gate images,
NOT for the number (stop-flag 030). This closes clean-room stop-flag 055: technique cited, threshold
honestly labeled as ours.

**Source (crease-by-dihedral method — verified, deep-research 2026-06-21):**
- **X3D / ISO-IEC 19775-1**, field `creaseAngle` (normative standard): "*if the angle between the
  geometric normals of two adjacent faces is less than the crease angle, normals shall be calculated so
  that the faces are shaded smoothly across the edge; otherwise … a lighting discontinuity*". Exactly
  the rule "< threshold → smooth, ≥ → break". (web3d.org, ISO-IEC19775-1.)
- **CGAL** `detect_sharp_edges()/sharp_edges_segmentation()`: "*if the angle between the two normal
  vectors of its incident facets is bigger than the given bound, then the edge is marked as a feature
  edge*". Cited as **method/convention, NOT as a dependency** (CGAL — GPL, constitution §4).
- Textbook: **Botsch, Kobbelt, Pauly, Alliez, Lévy, *Polygon Mesh Processing*, CRC Press 2010,
  ISBN 9781568814261** (standard feature-preserving reference; specific chapters not verified).

**Threshold — NOT from the source.** The only verified numbers are illustrative, not recommendations:
X3D example 0.5 rad (~28.6°), CGAL example 90°; typical in the literature ~30–60°. **Cannot cite as
recommended** — leadline chooses its own threshold and justifies it from the gate.

**G1 stitching of adjacent patches (for §14.3/043, verified):** DeRose, T. (1990), "Necessary and
sufficient conditions for tangent plane continuity of Bézier surfaces", *CAGD* 7(1–4):165–179,
DOI 10.1016/0167-8396(90)90028-P. Tangent-plane = G1 — condition that removes the visible seam
between patches.

**Bibliographic landmine (recorded to avoid stepping in it):** DOI 10.1145/355993.355997 is **NOT**
Clough–Tocher (resolves to Ahrens & Dieter 1982) — do not use. Exact citations for Sibson 1981 and
Clough–Tocher 1965 (pre-DOI conference) — separate verification before entry (genuine, but not
checked here).

**Reason.** 055 distinguishes spurious breaks (per-face noise on smooth seafloor — remove) from real
ones (wall/brow — preserve). Detector of real ones = crease by dihedral angle. Method is public and
normative; no proprietary "sharp slope from memory" introduced. Threshold is ours, under test and gate.

**Complementary methods against ARTIFICIAL breaks in the base surface (sources, verified
2026-06-21).** The author's idea (flip the diagonal so the angle between adjacent triangles is
smaller) is a published technique, not from memory of a previous project:
- **Data-dependent triangulation:** Dyn, N., Levin, D. & Rippa, S. (1990), "Data Dependent
  Triangulations for Piecewise Linear Interpolation", *IMA Journal of Numerical Analysis* 10(1):137–154,
  DOI 10.1093/imanum/10.1.137 (verified — Oxford Academic + TAU). Diagonal chosen by z values
  (ABN criterion — minimum angle between adjacent face normals), not just planar Delaunay;
  "long thin triangles are sometimes useful". Stays piecewise-linear → bracket and the guarantee
  "level crosses 2 edges" NOT broken. Flip ONLY free edges (contours/coastline/wall — constrained,
  inviolable); flip validity — by exact orient2d; flip order fixed (determinism); brake on slivers
  (thin triangle degrades slope/curvature).
- **Steiner points** (vertex insertion for mesh quality / Delaunay refinement): Handbook of Discrete
  and Computational Geometry, ch. 29 "Triangulations and Mesh Generation" (verified); Wikipedia
  "Steiner point (computational geometry)". Delaunay-refinement canon (Ruppert 1995 / Shewchuk) —
  verify exact citations before coding. Apply as fallback where flip does not help (heavier, and the
  location/depth of the new point is a separate question; new vertices only per BRIEF rules: inside
  a face / on a constrained edge, on the integer grid).

---

## C1 surface upscale — method survey and choice (verified 2026-06-21)

**Problem (leadline finding).** The geomorph surface `geomorphDepthAt` was computed **per-face** →
it broke at the original free edges (height step up to 2.93 m; self-test 057 — 929 "wrinkles").
This is a fundamental defect: the upscale and isobaths are built on top of a discontinuous function.

**Step 1 (done, in tree, not committed separately — hypothesis B from 055).** Per-vertex MLS
correction, blended barycentrically (own cloud from ONE vertex + steer from `af.dirs[v]`, blend by q).
Gave **C0**: wrinkles 929 → 8, worst 2.93 → 1.90 m; "legitimate" 520 → 53 ≈ walls only (contours
became smooth — correct). BUT this is C0, **not C1**: slope at the edge still jumps → free edges
remain VISIBLE as faceted breaks. Gap closed, facetedness not.

**Survey of true smoothness methods (C1/G1) — what fits a heightfield:**
- **PN triangles** (Vlachos et al. 2001) and **Phong tessellation** (Boubekeur & Alexa 2008) —
  normal-based tessellation; **both only C0 across edges** (citations verified from PDF: PN — "not
  necessarily everywhere tangent continuous", normal-continuity "restricted to the shared vertices";
  Phong — "forms a C0 continuous surface … Across edges … tangents are not continuous"). Moreover
  both **move xy** (parametric 3D patches for silhouettes) → against fixed grid and constrained edge
  inviolability. **REJECTED** for the pipeline; retained for the article as an examined counterexample.
- **Clough-Tocher (reduced HCT)** — true C1 over z=f(x,y), originals exact, already in dossier §9.4.
  **CHOSEN as C1 experiment candidate.** Breakline preservation = do NOT stitch cross-boundary
  derivatives across crease edges (wall/dihedral, mechanism 055). Overshoot risk (C1 cubic outside
  [min,max] near walls) → bracket clamp + violation counter mandatory (§9.4/9.7). The PN paper
  itself warns: "smooth interpolating schemes often generate extraneous creases" — measure with
  self-test, not by eye.

**Sources:** §9.8 of dossier (Vlachos 2001 DOI:10.1145/364338.364387 — verified; Boubekeur & Alexa
2008 ACM TOG 27(5) — verified from PDF, DOI to verify; Chiyokura–Kimura 1983 — uncertain).
Clean-room: formulas from papers/textbooks, not from others' code.

---

## How to measure surface smoothness and kink (canon, verified 2026-06-21)

Established after a mistake: the metric "dihedral angle by finite difference at 25%-into-face"
(self-test 057) gave the WRONG conclusion "naive P1 smoother than any upscale". Cause: for a curved
C1 patch this probe captures curvature (the smoothing itself) and records it as "kink" → penalizing C1
for its benefit. Verified on a minimal example (`tools/ct_square_demo`: 10 m square, diagonal A-C=5 m,
B-D=7 m, vertical normals); full analysis in GEOMORPHOLOGY_METHODS.md §9.9.

**Decision — two criteria, each for its own question:**
- **KINK at edge** → dihedral angle between two face normals `∠(n(f1),n(f2))`; C1 ⟺ 0. For a
  curved surface, take the normal via **analytic gradient** (`cloughTocherGradAt`), NOT finite
  difference. Example: P1 = 31.6°, CT = 0.0°. (Grinspun "Discrete Shells" 2003; X3D `creaseAngle`.)
- **GLOBAL smoothness** → thin-plate bending energy `∫(z_xx²+2z_xy²+z_yy²)`. Example: P1 = 37.9,
  CT = 8.8; for P1 all on edges = Σ θ_e²·||e|| and diverges ∝1/h (C0), for C1 converges.
  (Kobbelt 2000; Grinspun 2003; Wardetzky 2007; thin-plate Duchon 1977.)

**Rejected:** Dirichlet `∫|∇z|²` (measures stretch, does not distinguish: P1 7.70 ≈ CT 9.82,
even higher for CT); finite difference at fixed offset (biased in favor of flat P1). Replace metric
057 with the canon above.

---

## Additional TIN-heightfield smoothing methods — survey (background search, verified 2026-06-21)

Comparison on square (diagonal-crease, dihedral angle of normals): **P1 31.6° | Phong 31.6° (does
not smooth — with vertical normals no normal tilt) | Coons-bilinear 0° | Clough-Tocher 0°**
(`tools/ct_square_demo`). Conclusion: normal-blend is powerless without normal tilt; C1 macro-elements
and quad patches do smooth. A parallel agent found a ranked list of additional public methods
(citations verified by agent; primary texts not read by me — mark as uncertain when adding to GLOSSARY):

**Tier 1 (fits our constraints — fixed xy, immutable vertices, breakline):**
- **Powell–Sabin 6-split** — C1 QUADRATIC macro-element (lower degree than HCT). Powell & Sabin (1977),
  *ACM TOMS* 3(4):316–325, DOI 10.1145/355759.355761. Vertex gradients needed; breakline — via one-sided
  gradients. **Strongest new addition, sibling of our CT.**
- **Nielson side-vertex** — C1, cubic Hermite along edges + barycentric blend. Nielson
  (1979), *J. Approx. Theory* 25(4):318–336, DOI 10.1016/0021-9045(79)90020-0. **= author's idea
  "method 2" (spline on edge from normals).** Good crease story (boundary data explicit).
- Sibson-C1/Farin NN (Farin 1990, CAGD 7, DOI 10.1016/0167-8396(90)90036-Q) — **down-rank**: NN
  support leaks through constrained edges.

**Tier 2:** Akima (1978 TOMS 4(2), DOI 10.1145/355780.355786; 1984 triangle-based) — valuable as
**recipe for local gradient estimation** for Tier-1; own C1 patch, but crease-unaware.
Gregory/Chiyokura–Kimura G1 (1983) — down-rank (parametric, redundant, duplicates PN).

**Tier 3 / out:** Modified Butterfly (Zorin 1996, DOI 10.1145/237170.237254) — the only one WITHOUT
gradients, but moves xy (z-only frozen variant not analyzed in literature → our risk).
Loop/Catmull-Clark semi-sharp (DeRose 1998) — **approximating**, does not pass through originals →
NOT suitable. Shepard/RBF-TPS/min-norm — global, no native-crease; keep TPS as validation-truth.

**Choice for leadline:** have 2–3 C1 candidates (CT already exists; add Powell–Sabin and/or Nielson
side-vertex = "method 2") and Coons-quad (method 3, where quad is convex and not sharp); reject
normal-blend (Phong/PN, method 1) — without normal tilt does not smooth. Compare by dihedral angle
(canon §9.9).

---

## Powell-Sabin C1 — attempt, status WIP (2026-06-21)

Module `interpolate/powell_sabin` implemented (6-split, centroid + edge midpoints — joint
configuration type-1). **Gates:** linear precision 8.6e-12 ✓, vertex interpolation 0.0 ✓ — boundary
(vertex tangent planes + M_ij=(p_ij+p_ji)/2) is correct. **BUT C1 NOT achieved:** edge kink 8.9°
(worse than naive 0.6°). Cause: the simplified inner ordinate recipe (`q_ij=(M_ij+Z)/2`, `Z=avg s_i`)
pulls the centroid Z (third vertex) into the cross-boundary derivative → the derivative on adjacent
faces diverges between vertices, C1 breaks. In reduced-PS this derivative must be **edge-local and
linear** (only the two edge endpoints). This is the exact subtlety of 6-split that makes it harder
than CT.

**Decision:** compute inner ordinates (Z, q_ij, spokes) from the EXACT C1 conditions of reduced-PS,
not by averaging. Need an exact public recipe (Powell-Sabin 1977; Lai & Schumaker "Spline Functions on
Triangulations", ch. on PS macro-elements; Speleers — normalized basis). Until then PS NOT to be used
as method (CT already gives C1/0°; PS only needed for smaller overshoot).

---

## Comparison of all smoothing methods on REAL seafloor (verified 2026-06-21, LSQ gradients)

Test `surface_methods_full_comparison`. Kink — on FREE edges (constrained/wall NOT measured);
overshoot — per-face outside [min,max] of corners. Gradients — LSQ over 1-ring.

| method | kink° | overshoot worst,m | ringing %faces | continuity |
|---|---|---|---|---|
| P1 naive | 0.615 | 0.000 | 0.0 | C0 (facets) |
| **Clough-Tocher** | **0.302** | 0.748 | 15.2 | **C1** |
| Powell-Sabin | 7.39 | 0.679 | 15.2 | C1-WIP (broken, 058) |
| **Coons (quad)** | 0.000 | 0.000 | 0.0 | C1 (only on a good quad) |
| MlsC0 | C0 | 1.370 | 14.7 | C0 |
| TangentBlend | C0 | 1.293 | 19.3 | C0 |

**Conclusions:**
- **CT — best general smoother:** kink 0.615→0.302 (2× smoother than naive), true C1. Residual
  0.302° (not 0) — artifact of integer edge midpoint; on clean geometry CT gives 0. BUT rings
  0.75 m (15% faces) → bracket-clamp for overshoot needed.
- **Coons — ideal where there is a good convex quad** (0/0 by construction). Safe choice on quads.
- **MlsC0 / TangentBlend — REJECTED:** only C0 AND ring MORE than CT (1.3–1.4 m). Dead end.
- **PS — broken** (kink 7.4°, C1 not achieved) → task 058.

**Product choice:** CT as primary (C1) + overshoot handling (clamp to [min,max] / k-ring, or PS
after 058, or Coons on good quads). Normal-blend (Phong) and MlsC0/TangentBlend not to be used.

---

## Product surface choice: CT + bracket-clamp (2026-06-21)

After full method enumeration (CT/Coons work; PS/Nielson — C1 didn't come together at a guess, need
exact recipe; MlsC0/TangentBlend/Phong rejected) the product choice:

**Primary — Clough-Tocher + bracket-clamp** (in `anisoEstimateAt`, branch CloughTocher): the C1 cubic
is clamped to [min,max] of the face corner depths. Measurement on seafloor (test
`surface_methods_full_comparison`):
- pure CT: kink 0.302°, **overshoot 0.75 m / 15% faces**;
- **CT+clamp: overshoot 0.000 / 0%**, C1 preserved everywhere EXCEPT ringing faces (clamp there
  gives a local C0 cap — acceptable cost for bracket).

**Complementary — Coons on good convex quad** (0 ringing, 0 kink by construction) — where a triangle
pair forms a convex quad, Coons can be used instead of CT, avoiding even the local clamp.
This is the next optimization (matching + per-face method choice), not a blocker.

Ringing partially removed by LSQ gradients (2.0→0.75 m), clamp eliminates the remainder to 0.

---

## CORRECTION: against CT ringing — gradient tension, NOT clamp (2026-06-21)

Author: "clamp doesn't fit here" — correct. Clamp constrains the OUTPUT → returns C0 kink and draws
spurious flat shelves. Replaced by principled **shape-preserving gradient tension** (Fritsch-Carlson
style): cubic ringing comes from steep vertex gradients → we constrain the GRADIENTS themselves,
not the output.

Mechanism (`tensionGradients` in buildAnisoField): while there are ringing faces — their VERTICES get
`g *= 0.5`. Ringing detector — exact, via **Bézier convex hull** (`cloughTocherControlSpan`): if all
CT BB control points are in [min,max] of corner depths → surface is guaranteed within it. Reducing a
gradient does NOT increase ringing anywhere → monotonically converges (no backtrack needed; worst
case — linear). Scaled PER-VERTEX (common factor) → **C1 preserved, no shelves**.

Measurement on seafloor: overshoot 0.75→**0.077 m**, ringing 15%→**0.4%** (remainder — on slivers
where CT is numerically unstable, separate issue 041/057); crease 0.302→**0.111°** (tension also
removed part of the waviness). Clamp rolled back.

---

## Tension refinement: do NOT suppress flat faces (author, 2026-06-21)

Author: (1) over-tighten gradients → old faceted edges return; (2) ringing on flat/near-flat faces
is normal. Both true: no isobath passes through a flat face (corner range small, corners don't cross
the contour level) → its ringing doesn't harm the bracket, and tension there = losing smoothness and
returning facets. Fix: `faceRings` does NOT apply tension to a face with corner range < kFlatRange (0.5 m).

Measurement on seafloor: overshoot of NON-flat faces (where isobath passes, bracket matters) =
**0.011 m** (holds); worst 0.377 m — flat faces only (normal); crease **0.168°** (naive 0.615° —
facets did NOT return). Guard against over-tensioning — crease metric (must remain << naive).
kFlatRange — tuned to the contour interval.

---

## Banks/pits — survey of public detection and reconstruction methods (verified search 2026-06-21)

Research for 042/041 (detection + raising/depressing). Sources (bibliography from search; primary
texts not read — mark uncertain when adding to GLOSSARY).

**Detection (local extremum):**
- **Wood, J. (1996)** — morphometric features (peak/pit/pass/ridge/channel/planar) by signs of slope
  and curvature on a quadric. Implemented in LandSerf and SAGA (`ta_morphometry`). (verified; already in 042)
- **TPI — Topographic Position Index** (Weiss, A.D. 2001, ESRI UC poster; Guisan, Weiss & Weiss 1999,
  *Plant Ecology* 143:107–122, DOI:10.1023/A:1009841519580): `elevation − mean(neighborhood)`; **+TPI =
  local shoal/bank, −TPI = pit**. Our classification (neighbor apex vs level) is TPI.
- **Closed contour rule + depression hachures** — inner loop is shallower (for a depression — hachures
  downward) (USGS; Wood). (verified; already in 042)
- **Marine context:** Lecours, Dolan, Micallef & Lucieer (2016), "A review of marine geomorphometry",
  *HESS* 20:3207–3244, DOI:10.5194/hess-20-3207-2016 (TPI/LTP for geoform segmentation). (verified)

**Reconstruction/amplitude — HYDROGRAPHIC PRINCIPLE (important, changes approach):**
- **Shoal-bias / least-depth:** in hydrography shallow (shoal) soundings ARE PRESERVED for safety —
  a bank CANNOT be averaged, we keep the SHALLOWEST depth inside. Source: Calder, B.R. & Mayer, L.A.
  (2003) "Automatic processing of high-rate, high-density MBES data", *G3* 4(6):1048,
  DOI:10.1029/2002GC000486 (CUBE; shoal-biased surface); IHO S-44 (sounding standard, safety).
  → **042 C/D:** raise bank to the SHALLOWEST sounding inside the loop, NOT to the mean;
  pit — to the deepest. No sounding inside — do not invent (naive / low confidence).
- **C1 seafloor reconstruction from sparse contours:** Hormann et al., "C1-continuous Terrain
  Reconstruction from Sparse Contours" (multires.caltech). (reference)

**Refinement of our detection (bank_pit.cpp):** current classification by MEAN neighbor depth is the
TPI sign, suitable for "bank/pit". But AMPLITUDE for raising should come from shoal-bias (shallowest
sounding inside), not from the mean — otherwise we cut off a safe shoal. Record in 042 before step C/D.


---

## 2026-06-23 — Stop criterion for residual slivers (077/080)

**Decision.** Residual spanning slivers after apex-refinement (077) are an acceptable stopping point;
the goal "spanning→0" (step 4 in 077) is CANCELLED. Measurement: `tools/sliver_harm.cpp` (running
synthetic isobaths `contourLevels` on the final mesh, 4 charts) + manual analysis of `--dump` on
US3AK1BA (JOURNEY §48–49).

- **Residual composition:** PINNED (apex on contour, 2/3–4/5) + FREE-steep (>5 m depth range = real
  slope) + FREE-gentle (<2 m, weak artifact). No single bug class.
- **PINNED benign on steep charts** (verified by hand): thin triangles between ADJACENT contour levels
  (vertex depths e.g. `[18.2,18.2,54.8]`), no intermediate level inside → synthetic isobath strictly
  does not bisect (US3AK1BA/US3CA14M: 0 strictly-bisecting out of thousands). In harbors 1–4% isobaths
  strictly bisect through a sounding/Steiner with intermediate depth — bracket holds, visual harm (kink)
  NOT proven → open sub-question, not a blocker.
- **PINNED not touched** (insertion on contour → bloat-cascade, §45); FREE-steep — accept + confidence.

**Source.** Bracket invariant (synthetic isobath between source contours) — CLAUDE.md §"What verified
means"; shoal-safety not violated (residual at contours, not at soundings). Measurement method —
own diagnostic run of the existing isobath generator, not an external source.

---

## 2026-06-23 — Ridge/thalweg lines: prominence proxy instead of unimplemented 025 (028)

**Decision.** In the absence of drainage-accumulation (025), ridge/channel lines are pruned by a
DOUBLE type-gate: local transverse convexity (fraction of 1-ring neighbors lower — ridge is local
maximum across, channel is minimum) AS PROXY for dispersal/drainage-area, paired with plan curvature
sign (κc<0 channel / κc>0 ridge). `traceNetworkPruned` trims line ends to the segment passing both
gates; this removes spurious ascending separatrices of channel saddles (climbing channel walls —
their start vertices are local minima). Verified on analytic data: ridges came out of the channel
(JOURNEY §50), 139/139 tests.

**Sources (verified, dossier 028).** Peucker & Douglas (1975), Detection of surface-specific points,
*CG&IP* 4(4):375–387, DOI:10.1016/0146-664X(75)90005-2 — local max/min across as ridge/channel
signature. Hooshyar et al. (2016), *WRR* 52(10):8081–8102, DOI:10.1002/2015WR018479 — curvature
criterion. **Our proxy, not from textbook:** "fraction of neighbors below" as a drainage-area
substitute — engineering specialization (surface-specific principle is public, specific proxy is ours).
Full 025 (drainage-area by face, Orlandini-LTD) will replace the proxy and add slope-lines on the
flank that prominence does not catch.


---

## 2026-06-23 — TIN flow direction (026): wall = barrier, contour is passable

**Decision.** `downstreamEdge` (per-face anti-gradient) treats a WALL edge (break-edge, `wall=true`)
and the convex hull boundary as IMPASSABLE to flow: if the exit edge is a wall/boundary
(`neighborFace<0`), flow does not exit (nullopt, face accumulates at the barrier). Contour constrained
edges (non-wall) are PASSABLE — water physically crosses an isobath. This matches DCEL semantics:
`neighborFace` already breaks adjacency only at walls, not at contours.

**Source/reason.** A wall (quay/embankment) is a vertical physical flow barrier (per problem statement
071); an isobath is not a barrier. Per-face anti-gradient and exit side — Tarboton (1997) per-facet
slope vector + gradient-of-plane; exit side resolved by EXACT `orient2d` (edge outer normal), not float.
Local minima/flat faces are only MARKED (isFlat / pit); depression handling (spilling saddles, without
raster filling) — separate sub-task (027/further).

---

## 2026-06-23 — Flow accumulation: Priority-Flood routing + breach (027/081)

**Decision.** Accumulation routing — **Priority-Flood** (flooding from domain boundary by min-PQ
spill-elevation, each face drains toward wherever it was flooded from). Guarantees that every face
drains to the boundary; pits/flats drain through the saddle. **Breach semantics: depths NOT changed**
(no filling — only flow directions), source nodes immutable. Single-flow steepest-descent REJECTED
(produced spurious pits/2-cycles → 957 sinks, broke thalweg). Determinism — PQ/ready-ties by face-index.

**Numbers.** sinks 957/118 → 25 (real depressions); accumulation traces the channel axis (top-A median
20 m from axis vs 417 broken). Conservation exact.

**Sources (verified).** Barnes, R., Lehman, C. & Mulla, D. (2014), Priority-flood: an optimal
depression-filling and watershed-labeling algorithm for DEMs, *Computers & Geosciences* 62:117–127,
DOI:10.1016/j.cageo.2013.04.024. Breach-instead-of-fill: Lindsay, J.B. (2016), Efficient hybrid
breaching-filling sink removal, *Hydrol. Process.* 30:846–857, DOI:10.1002/hyp.10648; Soille (2004)
spurious-pit removal. Filling banned for bathymetry (dossier §6.2, anti-conservative). Applied
published formula/scheme, not code (RichDEM/WhiteboxTools/TauDEM — GPL).

---

## 2026-06-23 — Densify: depth-cap 50 m + density-adaptive step (082)

**Decision.** Synthetic isobath densification (`src/densify.{h,cpp}`): (1) **depth-cap, default
maxDepth=50 m** — no densification below that (sparse data, not our scenario; config parameter);
source levels not touched. (2) **density-adaptive step** — local face stride from DENSITY PROXY =
mean TIN edge length (`faceMeanEdge`) in world meters: ≤50 m → stride 1, ≥500 m → stride
maxStride=8, linearly between. Where data is sparse (long edges = source nodes far apart) — less
synthetic content. Thinning removes segments on the common deterministic level grid, bracket not
violated. Numbers: US3AK12M cap 50 removed deep levels (33→7), adaptive −63% segments (−84% vs
uniform-no-cap), coastal density preserved.

**Source.** Principle "do not interpolate finer than data supports" — general (data-support /
sampling theory). Specific proxy (face mean-edge-length → integer stride on common grid) — OUR
mini know-how (like §46/§55, JOURNEY). Defaults: denseEdgeM=50, sparseEdgeM=500, maxStride=8,
maxDepth=50.

---

## 2026-06-23 — Thalweg: contour skeleton (medial axis) as PRIMARY method + sounding-anchor (083)

**Decision (method reversal, found by author, confirmed by literature + agent finding 040).** For
CONTOUR input the thalweg/ridge is built from the **skeleton / Voronoi medial axis of contours**
(Thibault-Gold), NOT from flow-accumulation / plan-curvature over the surface (my hydrological branch
026/027/081 — tradition of dense raster DEMs, degrades on sparse contours; literature: "extreme
curvature maps fail… loci interrupted by interpolation, smoothing, flat areas" — exactly §50/§51).
The skeleton works FROM CONTOUR SHAPE, does not degenerate in flat pockets (it "separates points on
the SAME contour"), gives elevation by constant-slope between contours — without soundings. This closes
flat pockets 041/040 (centroid insertion doesn't handle them — finding 040).

**Refinement from soundings (second author correction).** Thalweg ≠ axial line: the real thalweg is
**pressed to the deep (outer) bank**, asymmetric (point bar — shallow — on the inner). The medial axis
is only a SYMMETRIC PRIOR. A sounding in the corridor breaks the symmetry: deeper than axis → channel
here, thalweg shifts to that half and DIVES to the sounding (depth can be BELOW both enclosing contours
— bracket invariant for MEASURED deep does NOT apply); shallower → point bar, thalweg on the other
half. Result: thalweg = sounding-anchored (deep-bias) curve, skeleton — guide where there is no data.
This MIRRORS shoal-bias (042): bank → shallowest sounding (safety), thalweg → deepest (deep line).
Need `deepVisible` (sibling of `shoalVisible`).

**Sources (verified).**
- Thibault, D. & Gold, C.M. (2000). Terrain Reconstruction from Contours by Skeleton Construction.
  *GeoInformatica* 4(4):349–373. DOI:10.1023/A:1026509828354. (Voronoi skeleton → points splitting flat
  triangles; elevations by constant-slope.)
- Dakowicz, M. & Gold, C.M. (2002). Visualizing Terrain Models From Contours — Plausible Ridge, Valley and
  Slope Estimation. *Proc. ISPRS Workshop on Visualization and Animation of Landscape*. (ridge/valley from
  skeleton separating points on the same contour.)
- Moretti, G. & Orlandini, S. (2008). Automatic delineation of drainage basins from contour elevation data
  using skeleton construction techniques. *WRR* 44, W05403. DOI:10.1029/2007WR006309.
- Leopold, L.B., Wolman, M.G. & Miller, J.P. (1964). *Fluvial Processes in Geomorphology.* (thalweg at
  outer bend bank; point bar inside — cross-section asymmetry.)
- Hutchinson, M.F. (1989). ANUDEM. *J. Hydrology* 106:211–232. (streamlines + spot heights as constraints;
  drainage enforcement.) Cayley 1859 / Maxwell 1870 — structure lines (already in 028).
- Filling/raster — do not use (dossier §6.2). Skeleton — TIN-native (Delaunay already available).

---

## 2026-06-23 — Data-dependent triangulation: diagonal orientation by gradient (084)

**Decision.** Separate edge-swap pass AFTER CDT (and again after thalweg break-edge insertion 083),
orienting diagonals by DATA, not by the empty Delaunay circle (which is blind to terrain → diagonals
across channel/slope). Criterion — **ABN (Angle Between Normals)**, Dyn-Levin-Rippa 1990: for the
shared edge of two faces cost = angle between normals of their P1 planes; flip if cost decreases
(diagonal lies ALONG feature, normals more consistent = closer to local gradient). This is NOT
Delaunay (long triangles along channel are acceptable and desirable). Flip legality — EXACT orient2d
(quad convexity); constrained (contours/walls) NOT flipped; cost — double on depths/gradients
(topology fixed, like 041). Generalizes 041 (Ware flat-swap = special case). Timing: before densify
(upscale inherits orientation) and after thalwegs.

**Sources (verified).**
- Dyn, N., Levin, D. & Rippa, S. (1990). Data Dependent Triangulations for Piecewise Linear
  Interpolation. *IMA J. Numerical Analysis* 10(1):137–154. DOI:10.1093/imanum/10.1.137. (diagonal-swap
  by data-cost; 4 cost functions NC1, including ABN.)
- Rippa, S. (1992). Long and thin triangles can be good for linear interpolation. *SIAM J. Numer. Anal.*
  29(1):257–270. (anisotropic triangles along feature better than Delaunay.)
- "A refined angle-between-normals criterion" (refined ABN, scattered data). DDT already noted in
  DECISIONS (055, data-dependent triangulation + Steiner sources).

**Addition to 084 (direction + HODT, 2026-06-23).** ABN — smoothness only; diagonal direction is
aligned to the feature via ANISOTROPIC METRIC (depth Hessian / structure-tensor): diagonal along the
minor eigenvector (= along isobath/channel/wall). Near a quay (breakline) the metric is sharply
anisotropic → diagonals along the wall. Criterion = w1·ABN + w2·alignment(diagonal, feature-direction).
To NOT reintroduce slivers (077), DDT must be BOUNDED — Higher-Order Delaunay (order k). Sources:
Huang (2001) metric tensors for anisotropic mesh generation; Gudmundsson, van Kreveld & Speckmann (2002),
Higher-Order Delaunay Triangulations, Algorithmica; Rippa (1992) SIAM JNA 29:257–270; Alboul et al.
(anisotropic best DDT).

**Sliver policy with DDT (084↔077, 2026-06-23, author ideas).** RULE: constrained edges — ONLY chart
features (contours/coastlines/walls); "protecting" an interior edge with a constraint is FORBIDDEN and
NOT needed. Not every thin face is bad: thin ALONG feature (channel/quay wall) is good (Rippa 1992).
Policy: (1) **guard** — do not flip if a SKEW sliver results (min-angle below threshold AND not-along-
feature); (2) **kill (and it does NOT flip back)** — if a skew sliver is at a feature, the sliver-
killer (077) inserts a vertex ON THE FEATURE AXIS (channel floor) with bottom depth; this changes the
point set — the bridging diagonal endpoints (L,R) are no longer Delaunay neighbors (vertex inside their
empty circle), the cross diagonal does not return, the surface dives to the vertex. Constraint
protection NOT required. CONSEQUENCE: define sliver in 077 direction-aware (spare faces along feature).
CONVERGENCE: at feature locations flip (084) = sliver kill (077) = thalweg bottom vertex (083) — one
operation (vertex on feature axis with correct depth); guard needed only for skew slivers without a feature.

**DDT/densify validation criterion — "zero visible inadequacies", NOT average boost (2026-06-23,
author principle).** The goal of the method is NOT to give a large average accuracy gain, but to NOT
MISS inadequate behavior that would undermine trust. **If even one place shows a visible inadequacy —
the rest of the gain is worthless.** Consequences for validation: (1) gate/harness metrics measure the
WORST CASE and look for regressions (where it got worse/an artifact appeared), not only average
RMSE/adequacy; (2) an operation (flip/insertion) is accepted only if it makes things worse NOWHERE —
conservative significance threshold + guard is exactly about this (better not touch than create a
visible artifact); (3) stage acceptance = "not a single visually inadequate place", not "average error
dropped". Apply to the whole pipeline, not just 084.

**Debug-draw probe — instrumentation-as-logger + probe_scene.js contract (085, 2026-06-23).** The
pipeline itself "draws" debug primitives via an injected `Probe&` (NVI abstraction, `NullProbe` no-op
by default → output byte-identical), `SceneProbe` accumulates in `DebugScene`, exported to
`probe_scene.js` (`window.LEADLINE_PROBE`), the viewer builds the layer tree ITSELF. Author decisions
Q1–Q4: (Q1) feedback channel — viewer click writes world coordinates+note to `feedback.json` (endpoint
in `serve.py`); (Q2) "phases" = pipeline stages, primitive tagged with source stage, filter by stage;
(Q3) jump-to-location = named landmarks FROM CODE; (Q4) primitives points/line/polyline/arrow/faces/label.
**Contract correction:** landmark = WORLD point+radius, NOT cam/look from C++ — C++ does not know
vexag/centering/scene `pos()`, camera framing is done by the viewer ("framing in JS, logic in C++").
**Where NOT to place probes:** exact-predicates and hot CDT loops (determinism/perf) — only stage
boundaries and geomorph operators. **YAGNI:** circle/rect/surface deferred until a real consumer.
**Invariant (project rule):** instrumentation does not move geometry — no-op test compares serialized
viewer_data Null vs Scene byte-for-byte.

## 2026-06-23 — Local gate: split commit/push/CI (fast lint on commit, heavy on push)

**Problem.** `scripts/check.sh` ran format+cppcheck+lizard+build+test as one monolith AND was not
connected as a git-hook (`.git/hooks/pre-commit` absent) — ran manually only. So lizard violations
(functions above thresholds in 083/084/085) slipped through and turned red only in CI (after the fact).
Lizard parameters in check.sh and CI were identical — the gap was that **nothing automatically ran the
gate before a commit**.

**Decision (following established practice, sources below).** Three layers by speed:
- **`scripts/hooks/pre-commit`** — ONLY fast linters (format-check + cppcheck + lizard), WITHOUT
  build/test. Lint is fast, it belongs at commit time. Key principle: a hook slow enough to be bypassed
  with `--no-verify` is worse than no hook — so no build/tests here.
- **`scripts/hooks/pre-push`** — HEAVY (build Debug + ctest). Less frequent than commits, doesn't
  interfere with frequent commits.
- **CI (`.github/workflows/ci.yml`)** — authoritative invariant on the server, cannot be bypassed with
  `--no-verify`.
- **`scripts/check.sh`** — orchestrator "run everything at once" (both hooks + clang-tidy); source of
  truth — the hooks themselves.

**Setup.** Hooks are versioned in the repo (`scripts/hooks/`, since `.git/hooks/` is not versioned);
enable in a clone once: `git config core.hooksPath scripts/hooks`. Keep local tool versions in sync
with CI (clang-format-18, etc.) — otherwise version skew of cppcheck/clang-format causes false local
failures (canonical fix — version pinning).

**Sources (git-hooks / pre-commit practice):**
- Memfault Interrupt — Automatically format and lint code with pre-commit (C/C++/firmware):
  https://interrupt.memfault.com/blog/pre-commit
- Pro Git — Customizing Git: Git Hooks: https://git-scm.com/book/en/v2/Customizing-Git-Git-Hooks
- IO Tools — Git Hooks: Pre-commit, Pre-push, and Stopping Bad Code at the Door:
  https://iotools.cloud/journal/git-hooks-pre-commit-pre-push-and-stopping-bad-code-at-the-door/
- cpp-linter-hooks (clang-format/clang-tidy via pre-commit framework): https://github.com/cpp-linter/cpp-linter-hooks
- Thoughtworks — Pre-commit: Don't git hooked! (keep hooks fast; CI as invariant):
  https://www.thoughtworks.com/en-us/insights/blog/pre-commit-don-t-git-hooked

## 2026-06-24 — pre-commit hook: scope to STAGED files (not the whole tree)

**Problem (from practice).** The first version of pre-commit ran lizard/cppcheck/format over all of
`src/`. The tree almost always contains neighboring WIP (e.g. 086 `contour_generalize.cpp` with
functions above thresholds), so the hook failed on FILES the commit doesn't touch, and was routinely
bypassed with `git commit --no-verify` — the gate became useless (exactly the anti-pattern "a hook
that gets bypassed is worse than no hook").

**Decision.** Linters moved to `scripts/lint.sh <files...>`; pre-commit passes it ONLY the staged
files (`git diff --cached --name-only --diff-filter=ACM`). The hook now checks only what you are
committing — neighboring WIP doesn't break the commit. `scripts/lint.sh` without arguments = full
tree run (for `check.sh`/manual use). This is what pre-commit/cpp-linter-hooks do (scope to changed
files). lizard per-file gives the same per-function verdicts (function complexity doesn't depend on
the file set); full tree invariant remains in CI.

## 2026-06-25 — Corridor classifier: 8-direction closure profile instead of 2-axis probe (089/103)

**Problem (uncovered by probe #103).** The old `classifyCorridor` rule took "across-corridor" direction
from the structure tensor dominant and confirmed the shape with a pair of cross-probes + a pair of
along-probes (elongated vs closed). On sparse/coarse data **the structure tensor axis flips**: on the
channel axis (coarse mesh, 60 m sounding step) the probe gave `cross-drop [+0.72 +0.06]`,
`along-drop [+4.27 +6.19]` — "across" was looking ALONG the thalweg (nearly flat), "along" was
pointing across the walls. Result: the channel was classified as a pit. And sparseness is leadline's
working zone, so this is not an edge case.

**Decision.** Shape is determined by **closure profile in `kCorridorDirs`=8 FIXED directions** around
the point (orientation-independent). Plan curvature sign `kc` gives the candidate (concave `kc<0` /
convex `kc>0`); for each direction `drop = sgn·(z_center − z_probe)` (>0 — surface "closes" in that
direction). Aggregates (`closureStats`): how many opposite PAIRS are closed on both sides (threshold
`closeFrac·max`) and isotropy `aniso = min/max`. **All pairs closed AND `aniso ≥ roundness`** →
pit/bank (closed in all directions); **an open pair exists** → channel/ridge (elongated); **none** →
slope. Dependency on `crossAngle`/tensor in corridor removed.

**Source.** Wood, J. (1996) — morphometric classification of local form (pit/channel/ridge/pass/
peak/planar) by signs of slope and curvature; implemented in LandSerf and SAGA (`ta_morphometry`) —
verified, already in dossier (see entry "Wood 1996", GLOSSARY "Curvature morphometry"). Peckham 2011 —
consistent sign of the contour pair across the corridor (already in plan curvature). 8-direction profile
= discrete sampling of closure isotropy (curvature anisotropy per Wood), not tied to one estimated axis.

**Stop-flags (calibrated compositions, NOT published constants; tune only for label correctness, not
"for the picture").** `closeFrac=0.2`, `roundness=0.3`, `probe=1.5×faceMeanEdge`, `kCorridorDirs=8`.
Calibration so far on few synthetic points (3 pits/3 banks/4 channels/2 walls) + coarse test fixture —
fragile, verify on real tiles.

**Honest negative result — probe distance from `s`.** Tried tying the probe step to contour step `s`
(×1.5 and ×4) instead of `faceMeanEdge`. **Became worse**: `s` is the chart RESOLUTION (vertex step
≈5 m), while features are at tens-of-meters scale; `1.5·s≈7.5 m` undersamples (pit→channel,
channels→slope from triangulation noise). `faceMeanEdge` is effectively adaptive (mesh denser at
features) and gives a better overall result. **Residual:** on an anomalously dense face (channel floor
(501,600)) the step is tiny (≈22 m vs ≈50 m for neighbors) → the probe sees a local closed
micro-pit of reconstruction and calls it Pit (at the face/centroid level the pipeline gives Slope,
doesn't leak outside). Correct treatment — **robust median edge of neighborhood / floor to a step**,
not `s` (deferred, flag).

**Diagnostics — in base code (#103), not throwaway.** `CorridorProbe`/`closureStats` exposed from
`corridor.h` (single source: `classifyCorridor` = `classifyCorridorProbe(...).label`); `inspect_at`
prints the profile and aggregates as `corridor:` line alongside the CLAIMED label — judge by numbers,
don't trust the enum.

**Correction from real data (census on 12 ENC tiles US3AK/AL).** Bug invisible on synthetic data: at
hull boundary / sparse zone `step` is huge (up to 250000 units), most of 8 directions go outside hull,
ONE pair remains → `nClosedPairs==nPairs` trivially true at `1/1` → false pit/bank on empty ground
(e.g. `Pit @(84586,4143)` at very edge of tile). Guard: "closed in all directions" now requires
`minPairsClosed≥3` closed pairs out of 4 AND `minPairsJudge≥2` determined pairs, otherwise nothing
to judge → slope. After guard, false boundary pits disappeared (US3AK1HK Pit 4→2, US3AK1IJ 10→8),
real ones (4/4, aniso 0.3–0.5) remain; synthetic 287/0 unaffected. Side observation: on real tiles
the **Bank** label is almost entirely produced by `bankMembershipAt`, not by the corridor profile (bank
samples `closedPairs=0/4…3/4`, aniso<roundness) — worth separately verifying membership on real data.

## 2026-06-26 — Channel/ridge: area-vs-line, and slope-independent feature support on map (103, ext. 028/082)

**Channel/ridge — TWO different objects (web research, clean-room).** Distinction: (1) LINE — thalweg/
ridgeline, 1-D curve (slopeline locus where plan curvature is extremal; Cayley 1859, Maxwell 1870,
Moretti & Orlandini 2023) and (2) AREAL form-class — per-face label of concave-convergent (channel)/
convex-divergent (ridge) neighborhood form (Evans 1979; Zevenbergen & Thorne 1987; Wood 1996; geomorphons
Jasiewicz & Stepinski 2013; TPI Weiss 2001; Iwahashi & Pike 2007 — ALL areal). Our `corridor.h`/
`feature_label.h` is an AREAL layer by face (TIN face = raster cell): this is the standard, not a bug.
Linear layer (thalweg network `thalweg.h::traceNetwork`) is separate and deferred to upscale. "Connect
channel edges into a line" = edge-typing of valley/ridgeline edges (Yu, van Kreveld & Snoeyink 1996;
exact integer predicate — wings vs least-slope plane, van Kreveld & Silveira 2011) — a THIRD way to
get a line, duplicates traceNetwork → not introduced (YAGNI).

**RISK #1 — curvature sign convention.** Plan/profile curvature has geographic (hills convex, +) and
differential-geometric conventions — they SWAP channel↔ridge; plus elevation=−depth (bathymetry:
"ridge"=shallow). `corridor.h` is tied to kc<0=channel — we hold this convention, any new rule must
comply (Evans 1979; Florinsky 2017).

**Map representation (top-down, per author review).** Pit/Bank — point-type forms (Wood 1996) →
VERTICES, taken from POINT detector — Morse critical points (`classifyCritical`, Peucker & Douglas 1975),
NOT from corridor. Census check (2026-06-26): corridor is STRUCTURALLY blind to pits (Pit ~0–17 faces
vs Morse **37–71** vertices/chart), because pits/banks are point-like while corridor is an areal probe
with isotropic closure. elevation=−depth: Morse Pit = local depth maximum (pit floor), Peak = minimum
(bank crest); one point per extremum. Slope/Flat — triangles. Channel/Ridge — form-class fill where
bracket-supported; where corridor sees form but data does not confirm → **"uncertain" hatching** (not
hidden in background; BRIEF §0.5). Author principle: what cannot be classified confidently — label
explicitly, don't substitute a different label.

**Feature support — slope-INDEPENDENTLY, from data facts (not size/distance).** Cross-contour distance
and face size = 1/slope (large edge on gentle seafloor — normal, not undersampling) → NOT a data
measure; `--density` showed both edge-size and datum-distance are slope-contaminated (**honest
negative result**). What is regulated/known: along-contour step (horizontal) and contour INTERVAL
(vertical). v1 `featureSupported`: face is supported iff not a sliver AND its depth is bracketed by
source contours with interval ≤ `kGapFactor`×chart median gap (and not extrapolated beyond contours).
On data cleanly separates: EC09M deep features at 732 m interval and US3AK95M extrapolation beyond 2
contours → suppressed; CA1DI (91 m interval — normal for depth) → retained.

**Source (all public; our contribution = integration = know-how level 028/082).** Depth→step: **IHO S-44**
(line spacing 3–4× depth; "spacing limits size of features likely to remain undetected"; 5th ed. 2008 /
6th ed. 2022). Resolution: **Nyquist/Shannon 1949** → bathymetry Smith & Wessel 1990, Tozer 2019
(SRTM15+: Nyquist λ=2×step); data-driven **Hengl 2006** (resolution ≤ ½ mean point spacing). Large
element = not data-supported: **Amenta & Bern 1999** (local feature size / ε-sample). Along-contour:
Li & Openshaw 1992; Douglas-Peucker 1973. Density estimation (full field, ahead): Voronoi-area Ord
1978, k-NN Clark & Evans 1954, KDE Diggle 1985, declustering Isaaks-Srivastava 1989. Size-field
refinement: Persson 2006, Ruppert 1995, Garland-Heckbert 1995, Dyn-Levin-Rippa 1990. **OURS**
(mini know-how): merging sounding step + contour segment length into ONE depth+space expected-step
field and reusing it threefold (resolution floor / face artifact flag / size-gate densify) over the
half-edge TIN — extends 028 (prominence lines) and 082 (density-adaptive densify); engineering
specialization on public methods, NOT a research contribution.

**Open limitations (flags).** (1) v1 bracket — contours ONLY. Tried adding sounding-anchor (face corner
= source sounding; provenance exact — sounding vertices matched 1:1, 320/320, 283/283, 210/210) →
**rejected by data**: in a sounding-sparse chart (US3AK95M, 36% vertices = soundings) almost every
large triangle has a corner-sounding, the filter was cancelled, artifact "large colored triangles"
returned (one sounding does NOT determine feature curvature — curvature taken from neighbor probe).
Conclusion: sounding **density** (sufficient to RESOLVE the feature) is about **densify size-gate** (082,
"is there data to ADD detail"), NOT about the map support filter; for the map bracket-only remains.
(2) Horizontal axis (along-contour step + contour crenulation — "rule of V's", source of plan curvature)
not yet enforced. (3) `kGapFactor=4` — documented knob (relative to chart median interval).

**Diagnostics — in base code (#103).** `inspect_at --density`: source density by depth, corridor
adequacy by depth-band, feature bracket-support, contrast global-cap vs depth-aware vs bracket —
keepable, single source. Map: `--mapdump` → `faces.csv`(+`supported`) + `points.csv`; render —
`tools/render_chart_map.py`.

## 2026-06-26 — Channel/ridge DIRECTLY from contour geometry: crenulation (rule of V's) (103, horiz. support axis)

**What.** Independent data-direct channel/ridge detector from BENDS of source isobaths — not a probe
on the interpolated surface (corridor), but the actual fact of contour bending. Slope-independent by
construction. Intended as the horizontal feature-support axis (complement to the vertical bracket):
where a contour truly crenulates — form is confirmed by data; smooth distant contour — not.

**Rule (clean-room: depth-inversion of the PUBLIC land rule of V's, NOT a proprietary method).** An
isobath bends at a channel/ridge: CONCAVE side toward DEEP → channel (trough, deep axis inside the
bend, apex toward shallow); concave toward SHALLOW → ridge (shallow crest on convex nose). Source:
land rule of V's (LibreTexts Intro to Geology 7.3; GIS Geography "Contour Lines"); submarine inversion
— Munk & Traylor 1947 (submarine canyon isobaths V toward the head). NB: "one-line invariant" from
web research ("deep always on the concave side") is WRONG for ridges — working rule:
concave-deep=channel / concave-shallow=ridge.

**Algorithm (canon).** Per degree-2 contour vertex: (1) bend sign — EXACT `orient2d(prev,v,next)`
(predicates.h; >0 left turn → concave on left) — under non-negotiable exact-predicates. (2) relevance —
Discrete Curve Evolution relevance `K=turn·l1·l2/((l1+l2))` meters (Latecki & Lakaemper 1999), suppresses
digitization noise spikes between long straights (`kCrenRelevance=10m`). (3) deep-side — TIN depth
sample perpendicular both ways (`kCrenStep`·mean edge) + straddle guard: sides MUST fall on opposite
sides of the level (otherwise transit/noise → skip). (4) channel = concave side is deeper.

**Verification (real data, manual).** EC09M trough: concave 20.7 > level 18.2 > convex → channel ✓;
CA1DI shoal: concave 5.3 < level 5.4 < convex 5.9 → ridge ✓. Typing matched physics and real tile
geomorphology (left/right `orient2d`↔normal not swapped). CA1DI: 668 channels + 811 ridges (threshold
10), all clean level crossings. Tool: `inspect_at --crenulation <dir>` → `crenulations.csv` + hand-check;
render places × (channel)/+ (ridge).

**Status / next.** Currently a SEPARATE diagnostic layer (overlay), NOT wired into `featureSupported`.
S-57 contour orientation as deep-side cue is UNRELIABLE (closed loops flip) → deep-side from TIN
sample, not from handedness (Simav et al. 2009; Hormann et al. 2007).

**IMPORTANT CORRECTION (author, 2026-06-26) — A SINGLE CONTOUR IS INSUFFICIENT.** "Deep always on
the concave side" — WRONG. Counterexample (author): a winding coastline — the isobath bends back and
forth while deep is always on the seaward side → CONCAVE flips, deep does NOT flip. Deeper: a single
contour bend is geometrically INDISTINGUISHABLE between a TRANSVERSE channel/ridge (feature runs
down-slope, CROSSING isobaths) and a LONGITUDINAL meandering coastline/contour (along isobaths).
Deep-side sample distinguishes channel↔ridge but NOT "feature↔meander". So crenulation is a PRIMITIVE
(bend + deep-typing), NOT a standalone classifier; commit 0b087fc overrated it. The correct feature —
INTER-CONTOUR coherence: Vs nested across ≥2 adjacent levels along the slope = medial axis between
isobaths (= DECISIONS 083, thalweg method). Quick stringing test (same-level within 60m) gave 2% —
NOT the right test (the question is transversality, not clustering). CONCLUSION: do NOT wire crenulation
into `featureSupported` as-is; an inter-contour gate is needed — and that is the thalweg territory
(083) that was agreed to defer. Crenulation remains as an ingredient/diagnostic.

## 2026-06-26 — Contour skeleton TYPED: channel/ridge/transit by transverse test (083, prototype implementation)

**What (083 unparked per author decision).** `contourSkeleton` (Chordal Axis Transform, Prasad 1997 /
Thibault-Gold 2000) already gives the FULL medial axis between isobaths. TYPING of each segment was
added: transverse depth test at midpoint (h = faceMeanEdge of local face) — medial axis DEEPER than
both perpendicular sides = trough floor (**channel**); SHALLOWER than both = **ridge**; otherwise =
**transit** (slope between different levels).

**Solves the single-contour meander problem (author correction above).** An axis along a winding
coastline runs ALONG between two contours → perpendicular sides straddle (one toward shallow, one
toward deep) → TRANSIT, filtered out. Channel/ridge — where the axis runs ACROSS, along the trough/
crest. CA1DI: 8489 segments → 305 channel + 95 ridge + **8089 transit** (95% of axis is transit along
contours, discarded). This is the cross-contour coherence that single crenulation could not give.

**Cross-check (two INDEPENDENT methods: contour medial axis vs corridor surface probe).** 29–55% of
typed axis segments land on a face with the same corridor label (CA1DI 55%, IJ 42%, CB 29%). Moderate:
where they agree — confident; medial axis is the principled locus (083, literature), corridor is a noisy
probe, so disagreement MORE OFTEN = corridor is wrong (its weaknesses already documented: Pit-blindness,
bank-membership).

**Status — working PROTOTYPE, not final.** Axes are fragmentary (per-segment typing, not linked into
clean lines); tuning the transverse h, linking into polylines, and validation against held-out bathymetry
(BRIEF §7) — refinement. NOT wired into `featureSupported`. Next step — resolving "uncertain" through
AGREEMENT of medial+corridor (where both support the feature → confirmed; disagree → remains uncertain).
Tool: `inspect_at --skeleton <dir>` → `skeleton.csv` (typed segments) + cross-check; render —
channel axis cyan / ridge magenta.

## 2026-06-26 — Isobath recovery from depth-area boundaries (DEPARE → DEPCNT), #3

**Why.** Some ENC cells carry DEPARE (depth areas with DRVAL1/DRVAL2 depth range) but do NOT carry
DEPCNT (isobaths). Previously the converter required DEPCNT → such cells were not built at all
(class "convert-fail"). Author request #3: "be able to recover isobaths from depth areas… read how it
is done in the literature".

**Method (public, clean-room).** An edge SHARED by exactly two adjacent DEPARE with ranges [a,b] and
[b,c] is an isobath at level **b = min(DRVAL2) = max(DRVAL1)** at their boundary. Sources (agent
research, verified against IHO primary sources):
- IHO S-57, Appendix B.1 Annex A (UOC), ed.4.1.0, §5.4.1–5.4.3, Fig.5–6 — DRVAL1=shallowest, DRVAL2=deepest
  depth of the area; areas are built FROM contours, DRVAL values taken from the DEPCNT level set.
- IHO S-58 (ENC Validation Checks) ed.6.1.0 — Check **1771**: VALDCO of contour between two DEPARE =
  min(DRVAL2); Check **44**: each DRVAL must equal some VALDCO; Check **74**: a "floating" contour
  inside a single area lies between its DRVAL1 and DRVAL2.
- Coastline (LNDARE) = DRVAL1 = −H (usually 0); cell frame edges do not carry isobaths (UOC §5.4.2).
- Mirror implementations: ESRI "Depth areas"; GDAL/OGR S-57 driver (RETURN_PRIMITIVES → Edge/Face).
Local copy of S-58 for re-citation: `data/refs/iho_s58_ed6.1.0.pdf` (data/ gitignored).

**Implementation — exact integer edge matching, WITHOUT tolerances.** `contoursFromDepare`
(src/depare_contour.{h,cpp}): unoriented edge key by integer endpoints (matches regardless of ring
traversal direction); over areas sharing the edge, accumulate maxZmin and minZmax. Isobath emitted
ONLY if edge is shared by exactly two areas AND `maxZmin == minZmax` (ranges are flush). Depth levels
are discrete serialized chart constants (VALDCO/DRVAL), comparison exact (not "nearly equal"):
near-miss = mismatch, should be discarded (mirrors S-58 Check 44/1771). This is NOT a geometric
predicate — the float-predicate ban is about orient2d/incircle, here depth attributes are compared
and edges matched by integers.

**Verification on REAL data (before concluding "it works").** On charts with rich canonical DEPARE
staircases, reconstruction === source DEPCNT, exactly: US3AK1DM (362 DEPARE → 5 levels, extra=[], missing=[]),
US3AK1BE (187→20), US3AK1EX (1163→9), US3AK1DW (12→2). Topology clean (>2-sided edges = 0).
Gate: gates/103_depare_recon{,_zoom}.png — connected nested isobaths, correct gradient, classification correct.

**Method boundary (deliberate, safe).** Nested/overlapping encodings ([0,18.2] ⊃ [5.4,18.2], US3WA1CF)
give maxZmin≠minZmax: the contour value at the boundary from THOSE ranges alone is AMBIGUOUS (geometrically
5.4, but neither min(DRVAL2)=18.2 nor max(DRVAL1) without knowing which side is locally deeper gives a
reliable answer). The method ABSTAINS (does not fabricate an isobath) — this is honest (BRIEF: do not
contradict the chart). Resolution of nested encodings (from VALDCO of the contours themselves, if present,
or from soundings) — future refinement. Empirically: DEPARE-only convert-fail cells are almost all
single-band (US3LA01M: 9 areas [0,1.8]; US3WA1CF: nested) → almost nothing to recover in them; rich
staircases exist only where DEPCNT already exists.

**Wiring.** `cdtInputFromChart`: if `chart.contours` is empty — constraints taken from `contoursFromDepare(
chart.depare)` (DEPARE-only chart also gets a TIN); when DEPCNT is present behavior is unchanged (areas
already match contours — otherwise duplicate constraints). Converter `enc_to_chart.py`: DEPCNT now
optional (read_opt), bbox when absent — from DEPARE/land/soundings; for DEPCNT charts bbox is byte-
for-byte as before (determinism verified: CONTOUR+SOUNDING+DEPARE body US3AK1BE is identical). Gate
utility: `depare_contours <in.chart> <out.chart>` (all geometry in C++, renderer reused). Test
invariant: tests/depare_contour_test.cpp (junction→isobath at value; mismatch→empty; bracket).

## 2026-06-26 — Working WITHOUT isobaths: sounding-only ingest + sounding-density feature support, #1

**What was verified (on real data, before conclusions).** Pipeline on a chart with soundings only
(contours+DEPARE removed from US4AK1DW: 1072 soundings) does NOT crash — builds Delaunay-TIN
(13148 faces) and classifies sensibly (Flat/Slope/Ridge/Channel/Bank, not garbage). Plus the converter
now makes DEPCNT optional (#3), so real DEPCNT-less cells also convert. I.e. "without isobaths"
structurally WORKS.

**Gap.** Bracket-support (`featureSupported`) requires source contours; without them `bracketGap`=−1 →
ALL features unsupported → map entirely "uncertain" (hatching). This is partly honest (CATZOC-U:
without isobaths confidence is lower), but too coarse — a feature in a cluster of soundings is
essentially confirmed by data.

**Fix — support by sounding density (Tobler 1987 / S-44 data adequacy).** When no contours exist, a
feature is "supported" if a real sounding lies within `kSoundingSupportFactor(=2) × typical sounding
spacing` from the face centroid (sitting on data, not in an interpolated void). Reference spacing —
**median nearest-neighbour distance between ORIGINAL soundings**, NOT mesh edge: densify drops points
inside features and underestimates the edge (first attempt with median edge gave radius << sounding
spacing → only ~5% supported, no discrimination). With median sounding spacing: US4AK1DW_snd → ~65%
features supported (dense zones solid), ~35% uncertain (voids). Map: gates/103_sndonly_support.png.

**Boundary / decisions.** (1) Per-face binary test gives light speckle (neighboring faces flip support
by local density) — honestly reflects data, but not smoothed; neighborhood smoothing — future. (2) k=2
and reference-median are relative (absolute S-44 survey order unknown from bare chart) — relative
adequacy within chart, not absolute. (3) Contour path NOT touched: `Support{levels,maxGap,
soundingRadius}` just packages the existing parameters (≤4), with non-empty levels behavior is byte-
identical (regression verified). (4) Logic in `inspect_at` tool (like bracket/crenulation/skeleton),
gate — visual + real data; library-ization of `medianSoundingSpacingGrid`/`soundingSupported` + unit-test
— clean follow-up. Surface smoothing for sparse soundings (Sibson natural-neighbour) — separate larger
work (STANDARD_SOLUTIONS no-isobaths).

## 2026-06-26 — Seafloor cross-sections by analysis transects, #6

**Author request.** "Cross-section pictures along the transects you use for analysis would be useful."

**What.** `section_profile <chart> x1 y1 x2 y2 out.csv [n]` (tools, C++): samples TIN depth
(library sampleDepth) at n points along a world line → CSV (dist_m, depth_m, wx, wy). `render_section.py`
draws the depth-vs-distance profile (depth axis down, water column filled, dashed isobath levels).
Channel = V/U, bank = plateau-crest, slope = ramp. Geometry in C++, Python only draws (CLAUDE.md split).

**Gates (verified).** (1) Analytic data/sparse.chart, horizon y=500: clean U-channel to 20 m +
plateau-bank 8 m, levels 10/15/20 match — correctness check. (2) Real US3AK1DM (isobaths from
DEPARE, #3), N-S through basin: channel/pit 22.4 m (deeper than contour 18.2 = real Pit), banks,
troughs — rich readable bathymetry, 281/281 on-mesh. gates/103_section_*.

**Connection to analysis.** A transverse cross-section is the same test the 083-skeleton uses to type
channel/ridge (medial axis vs perpendicular sides). A section across the LONGEST "channel" axis in
US3AK1DM gave a monotone slope, not a V — the section REVEALED a mistype by the skeleton (prototype,
29-55% agreement with corridor). So a section also works as a classifier diagnostic, not just a picture.

**Boundary.** (1) Profile over land = 0 (no land mask from LNDARE) — cut along water or mask (future).
(2) Transect placement — currently world coordinates by hand (or from skeleton.csv); auto-placement
perpendicular to detected axes — next step. (3) Tool — thin wrapper over tested sampleDepth; gate is
visual (like other tools/*_gate), no unit-test added.

## 2026-06-26 — #5b: feature support recount in census (operationalizing the #5 report)

`--census` now prints the line support: features(ch+ri)=N supported=N uncertain=N (% OF ALL FACES)
slivers=N (%) basis=contour-bracket|sounding-density. This fixes the misleading metric from report #5
(unc/feat bloated on charts with few features → false "100% uncertain"): now uncertain is fraction of
ALL faces + absolute feature count, slivers in a separate bucket, and it is visible what the support
basis is. US3AK1DM: uncertain 3.5%, slivers 14.8%; sounding-only US4AK1DW: uncertain 5.7%, slivers
32.6% — both low, confirming "100% uncertain" was an artifact of a tiny denominator, not reality.
Refactor: shared `makeSupport(mesh, levels)` (writeMapDump and census take Support from it;
map output byte-identical).

## 2026-06-26 — Support: <2 contour levels -> sounding-density (#5b demo revealed)

The #5b demo on "100% uncertain" charts revealed: US4AK4NF/MH have 1 contour level, but bracket
requires ≥2 ADJACENT levels (interval, straddling the depth) — 1 level always gives bracketGap=−1 →
all features unsupported, even though NF has 903 soundings. The support predicate changed from
`levels.empty()` to `levels.size() < 2` (one level is not enough to bracket) in all three places
(featureSupported / makeSupport / census basis). Effect: US4AK4NF 100%→1.1% (basis sounding-density,
soundings confirm features), US4AK4MH 100%→0.3%. Contour charts (≥2 levels) untouched (US4AK4PZ 1.4%,
US3AK1HK 2.0%). This is the "1–2 levels can't bracket" from the #5 report, now closed by sounding
density.

## 2026-06-27 — Channels from coherent connected components, not scattered per-face curvature (103, fix dd41b3b)

**Problem.** Per-face plan-curvature labelled isolated faces as Channel/Ridge, scattering the signal —
a "channel" that is one face here and one face there is noise, not a feature. A real channel/ridge is a
spatially **coherent, elongated** run of same-label faces.

**Decision.** `src/geomorph/feature_coherence`: group same-label faces into connected components over the
DCEL adjacency (`neighborFace`, which already returns −1 across walls and the hull, so a component stops
at a barrier), then keep a component as a linear feature (Channel/Ridge) only if it is elongated — PCA on
the component's face-centroid covariance (closed 2×2 eigensolve, as in the structure-tensor coherence
already in DECISIONS 2026-06-XX) with an elongation/size threshold. Scattered singletons are dropped.

**Source.** Standard, textbook building blocks — connected-component labelling on a face-adjacency graph
and principal-component analysis of a 2-D point set (covariance eigen-decomposition). No proprietary or
uncited technique; this is general expertise, consistent with the clean-room rule (CLAUDE.md §1).

## 2026-06-27 — Citations approved for 7 clean-room stop-points (032/034/035/036/054/055/092)

Author approved (chat) the public-source citations found for the seven `needs-citation`
stop-point tasks. Full verified candidate list + adversarial verification: `backlog/citation_decisions.md`.
Five stop-flags lift; two (032, 036) are honestly NOT method-citable and stay as documented
frontier heuristic / product decision, now with cited background support.

- **034 — UKC / passability `depth − draft − UKC_margin`:** **PIANC Report n°121 (2014),
  *Harbour Approach Channels — Design Guidelines*, ISBN 978-2-87223-210-9.** Defines gross
  UKC = depth − draft and net UKC (squat/heel/wave/density); normative min net UKC 0.5 m
  typical, up to 1.0 m rock/hazardous. The default margin is a parameter to fix at
  implementation, framed advisory — not a normative nav claim. (IHO S-129 is a data-product
  spec, NOT cited for margins.)

- **035 — advisory least-cost routing with draft/clearance over TIN:** **He, Mansuy,
  Verwilligen, Delefortrie & Lataire (2024), *Ocean Engineering* 312:119172,
  DOI 10.1016/j.oceaneng.2024.119172** (depth as continuous cost field in fast marching) +
  **Mannarini et al. (2016), VISIR-I, *Geosci. Model Dev.* 9:1597-1625,
  DOI 10.5194/gmd-9-1597-2016** (UKC = z − T passability per edge). HONEST SCOPE: no source
  runs over a TIN; the combination TIN + depth-as-cost + UKC is leadline's own documented
  advisory construct, citing these two for the constituent ideas. Not a navigation model.

- **054 — wall = breakline (z-double):** **Hugentobler (2004), *Terrain Modelling with
  Triangle Based Free-Form Surfaces*, PhD Univ. Zürich** (hard breakline = G0 discontinuity) +
  **Petrie & Kennie (1987), *Computer-Aided Design* 19(4):171-187,
  DOI 10.1016/0010-4485(87)90062-2** (engineering DTM breaklines); CDT-infra Tsai (1993),
  *IJGIS* 7(6):501-524, DOI 10.1080/02693799308901979. "z-double" is not a standard term
  (ESRI models a vertical face as two parallel breaklines, top+bottom z); the breakline
  *concept* is cited, the z-double data structure is our own design choice.

- **055 — crease detection + C1 patch stitching:** (A) crease by dihedral angle —
  **Botsch & Kobbelt (2004), Proc. SGP, DOI 10.1145/1057432.1057457** (+ book *Polygon Mesh
  Processing* 2010, ISBN 9781568814261); threshold value = own calibration (see 2026-06-21
  entry). (B) C1 Coons/Bézier stitching — **Farin (2002), *Curves and Surfaces for CAGD*
  5th ed., ISBN 9781558607378, Ch.20+22** + **Du & Schmitt (1990), *Computer-Aided Design*
  22(9):556-573, DOI 10.1016/0010-4485(90)90041-A.** Do NOT cite Coons 1967 for stitching
  (it introduces the patch, not C1 joining).

- **092 — contour correspondence + slope lines:** correspondence — **Christiansen & Sederberg
  (1978), SIGGRAPH '78, DOI 10.1145/800248.807388** (nearest-point) + **Fuchs, Kedem &
  Uselton (1977), *CACM* 20(10):693-702, DOI 10.1145/359842.359846** (optimal min-cost;
  founding prior Keppel 1975, *IBM J. Res. Dev.* 19(1):2-11). Slope-line skeleton —
  **Dakowicz & Gold (2003), *IJCGA* 13(4):339-357, DOI 10.1142/S0218195903001220** (+ Ardiansyah
  & Yokoyama 2002, already cited). Mutual-nearest = stable matching — **Gale & Shapley (1962),
  *Amer. Math. Monthly* 69(1):9-15, DOI 10.2307/2312726.**

- **032 — real-obstacle vs generalization-artefact discriminator:** NO public source for the
  discriminator itself (confirmed) → stays a documented project frontier heuristic, NOT claimed
  solved. Background justifying why the artefact exists: **IHO S-4 §B-411** (shoal-biased
  isobath generalization), **IHO S-57 Ed 3.1 / S-101 Ed 2.0** (DEPARE/DRVAL encoding),
  **Guilbert (2016), *Transactions in GIS* 20(1):126-143, DOI 10.1111/tgis.12147**,
  **Skopeliti, Tsoulos & Pe'eri (2021), *ISPRS IJGI* 10(4):197, DOI 10.3390/ijgi10040197**,
  CATZOC IHO S-67/S-68.

- **036 — AIS green/amber/red thresholds:** NOT a method citation — product design decision,
  to be fixed in this log when 036 is implemented. Supporting language (optional): **Zhang,
  Kujala & Hirdaris (2022), *Reliab. Eng. Syst. Saf.* 226:108697,
  DOI 10.1016/j.ress.2022.108697** + **Sederlin & Flötteröd (2024), *WMU J. Maritime Affairs*
  23:437-455, DOI 10.1007/s13437-024-00338-5.** AIS data: CC0 is verbatim only in the NOAA OCM
  GitHub repo README; InPort metadata says "For coastal and ocean planning" — cite the GitHub
  README for any CC0 claim.

**Source.** All citations independently web-verified (DOI/ISBN/official URL) with an adversarial
check that each source actually describes the named method, per CLAUDE.md §1. Research record:
`backlog/citation_decisions.md`.

## 2026-12-04 — Measurement architecture: shape quality is the objective, depth RMSE is the guard

**Decision.** Every insertion promotion/ablation gate is scored on two axes, not one:

1. **Objective (must improve): surface shape quality.** Primary: hidden-isobath reconstruction
   deviation in world metres (`strip_bench`, #145 — hold out a charted rung, reconstruct through the
   surface, plan-view deviation) and absent-level isobath horizontal error in the crossband corpus.
   Secondary: `isoStats` of the densified output (mean turning angle, fragmentation/tiny islands —
   "a cartographer rejects zigzag"), flat-face/terrace census.
2. **Guard (must not degrade beyond tolerance): depth fidelity.** Band-5 SOUNDG RMSE geomean ratio
   ≤ 1.02 vs the naive baseline, no cell catastrophically worse; hard zero on the invariants
   (bracket, originals-exact, no inverted, dangling/land isobaths). RMSE *improvement* is welcome but
   is NOT required for promotion, because the probe is structurally insertion-hostile: a P1-height
   insertion leaves the surface unchanged (ratio exactly 1.0 — measured on the NO pairs), and any
   other height is a bet scored at 90–400 sparse truth soundings over 46k–280k nodes (24–97% of
   samples untouched per pair — measured). A metric that cannot reward shape and mostly measures noise
   cannot be the objective of a shape product.
3. **Probe honesty rules.** RMSE effects are reported stratified to insertion-affected samples
   (`XB strata`), never only as whole-chart geomeans; a ratio of exactly 1.0000 on a pair means
   "probe blind there", not "no effect", and does not count as evidence either way.

**Reason.** Three consecutive insertion lines (strip corpus-worse, greedy 1.0010, naive-default
restorations) were read as "insertion loses to plain CDT". That reading confuses the mechanism with
the product: the mechanisms were genuinely weak (greedy did not improve even absent-isobath
deviation), but the arena also structurally cannot reward what the product is for. Author steer
2026-12-04: the goal is where to insert and how heights settle for a smoother, more geomorphological
surface — and the dedicated shape-measuring machinery (the isobath eye, the hidden-rung bench, the
viewer gates) exists precisely to score that, not to decide whether a point may exist at all.

**Public source.** No new method — a measurement-design decision; the shape metrics themselves are
the already-cited #145 hidden-isobath bench and the #122 isobath eye.

**Staging amendment (author steer, same day).** The depth-RMSE guard is *harnessed later*, not now.
The author's analogy: bolting two wheels on a car, observing it does not drive, and concluding the
other two wheels are unnecessary. While we cannot yet build smooth surfaces, baseline RMSE is 4–34 m
of structural missing-morphology error, and every mechanism scores within noise of it — the probe has
no discriminating power, so even the ≤ 1.02 guard band is noise-chasing (the 0.9945 promotion win is,
honestly, noise too). At this stage depth sanity is enforced **by construction**, not by measurement:
inserted heights live inside hard rung brackets, DEPARE clamps, and pinned sounding nodes — those
invariants are the real guard. RMSE returns as a discriminating instrument in phase B, once shape
quality exists and the residual error is small enough that mechanism differences exceed the noise
floor; a catastrophic-regression tripwire (strip-style +8%/+77% cells) still applies because that is
visible above any noise.

## 2026-12-06 — Dense ODT TIN + Tensioned Continuous-Curvature Spline (`tension_surface`)

**Decision.** Add an opt-in surface densifier (`src/interpolate/tension_surface.{h,cpp}`) that builds
an adaptively dense, regular constrained TIN (free integer vertices inserted in water at ≥ 2× local
source density, graded by depth, relaxed with ODT/Lloyd smoothing while pinning all originals and
constrained edges) and solves a **tensioned biharmonic (continuous-curvature) spline** directly over
the TIN using positive cotangent weights and preconditioned conjugate gradients (PCG), with exact
Dirichlet boundary conditions at all original contour vertices and cartographic `SOUNDG`, plus strict
per-strip `[l1, l2]` and `DEPARE` bracket clamping.

**Reason.** Two findings from patch exploration on `GR4APP12` and `US3EC08M`:
1. Sparse P1 refinements (4096 points over a full chart) leave 200–500 m triangles that cannot yield
   smooth hydrographic contours regardless of height accuracy (`turn_deg ~ 29°`).
2. On a dense regular TIN, pure 2D harmonic interpolation ($\Delta z = 0$) has a $\ln r$ point
   singularity that pinches concentric "mound/dimple" rings around isolated `SOUNDG` points, whereas
   the biharmonic operator ($\Delta^2 z = 0$) has a $C^1$ fundamental solution ($r^2 \ln r$) so
   soundings smoothly bend the surrounding slope; adding a small harmonic tension term
   $\varepsilon = 1 / (2.5 h)^2$ plus per-strip bracket clamping eliminates thin-plate overshoot
   while preserving smooth, non-staircasing intermediate isobath families.

**Public sources (clean-room):**
- **Smith, W. H. F. & Wessel, P. (1990).** *Gridding with continuous curvature splines in tension.*
  Geophysics, 55(3):293–305. DOI: `10.1190/1.1442837`. (Tensioned biharmonic energy functional;
  adapted here directly to an unstructured constrained TIN without any raster grid.)
- **Bobenko, A. I. & Springborn, B. A. (2007).** *A Discrete Laplace–Beltrami Operator for Simplicial
  Surfaces.* Discrete & Computational Geometry, 38(4):740–756. DOI: `10.1007/s00454-007-9006-1`.
  (Positive-weight cotangent Laplacian on Delaunay meshes.)
- **Chen, L. & Xu, J. (2004).** *Optimal Delaunay Triangulations.* Journal of Computational
  Mathematics, 22(2):299–308. (Area-weighted ODT vertex smoothing on free interior nodes.)

## 2026-12-07 — Geomorphological Principles in `tension_surface` (`#159`): Promoted Defaults, Opt-In Hooks & Rejected Ideas

**Decision.** Promote the corpus-positive geomorphological quartet (**P1 + P2/P10 + P3 + P8**) to
`TensionSurfaceParams` defaults, wire standalone geomorphology primitives (**P5**, **P6/P7**) and
fluvial bend curvature (**P9**) as opt-in levers, verify quay walls (**P4**) via dedicated berth unit
tests, and **reject** zero-curvature / FC-slope capping on isolated `SOUNDG` vertices (**P11**) and
standalone AMLE (**P12**).

**Promoted defaults (verified on 5 ENC probe charts + 5 Band-5 cross-band pairs):**
- **P1 (`navierContours = true`, `fcNormalWeight = 4.0`):** Zero curvature ($\Delta z = 0$) on
  constrained contour vertices + Fritsch & Carlson (1980) monotone harmonic-mean normal slopes.
  Stops biharmonic lever overshoot across shelf breaks (`GR3CFQQK` `ref 98.7 → 87.1 m`,
  `AU439145` `recon 79.0 → 65.1 m`, removes 140 m fake trough on `GR4APP12 rc=22`).
- **P2 + P10 (`adaptiveDepthPower = true`):** Dean (1991) power-space solve $w = z^p$ with chart
  exponent $p \in [1.0, 1.7]$ estimated from contour slope ratios $S_-/S_+$ across consecutive depth
  levels (`GR4APP12 1.475`, `AU439145 1.569`, `GR3CFQQK 1.251`, flat `US3EC08M 1.032`, `JP34NC8G 1.000`).
  Contour slope ratios are used instead of `SOUNDG` depths because cartographic soundings are
  systematically shoal-biased (IHO S-4) and skewed naive sounding-based $p$ estimates below `0.5`.
- **P3 (`planCurvGain = -0.5`):** Open-coast wave-refraction plan-curvature modulation (steeper off
  convex headlands, gentler in concave bays; improves 4/5 charts).
- **P8 (`anisoGain = 1.0`):** Merwade et al. (2006) along-contour-strike cotangent conductance boost
  via diffused double-angle contour tangent $(\cos 2\theta, \sin 2\theta)$. Improves 4/5 probe charts
  and 4/5 cross-band pairs (`GR3CFQQK recon 291.3 → 279.4 m`, `JP34NC8G ref 369.0 → 359.8 m`,
  `US3EC08M b5_p95_over 1.234 → 1.173 m`).

**Kept opt-in (`0.0` default):**
- **P5 (`bankWeight`, Wood 1996 / IHO S-4)** & **P6+P7 (`thalwegWeight`, Thibault & Gold 2000 /
  Prasad 1997 / Dakowicz & Gold 2002):** Wired from `src/geomorph/bank_pit.h` and
  `src/geomorph/skeleton.h`, helping `JP34NC8G` / `AU439145` slightly, but competing with biharmonic
  `SOUNDG` domes and over-deepening wide flat bays on `US3EC08M` (`recon 170.8 → 177.3 m`).
- **P9 (`planCurvGain = +0.5`):** Fluvial river-bend asymmetry (*cut bank* steeper, *point bar*
  gentler — opposite sign to open-coast **P3**). Verified by synthetic bend test; kept opt-in until
  an explicit river-corridor detector separates fluvial bends from open wave coasts.

**Rejected ideas (do not re-introduce without a different mathematical mechanism):**
1. **P11 — Hinged-pin ($\Delta z = 0$) at isolated `SOUNDG` vertices (`sg=1`, `sg=2`):**
   - *Observation:* Locally cut `GR3CFQQK rc=10` vertical profile RMSE (`11.02 → 8.66 m`, gate
     `gates/159_p11_rc10_profile.png`), **but regressed 4/5 charts** (`US3EC08M ref 258.6 → 277.8 m`,
     `JP34NC8G xb ref 369.0 → 505.3 m`) and tripped Band-5 `p95_over` on `US3EC08M` (`1.23 → 1.70 m`).
   - *Root cause:* In 2D, 1D contour lines have non-zero harmonic capacity so Navier $\Delta z = 0$ on
     contours works cleanly; isolated 0D `SOUNDG` points have **zero harmonic capacity** and rely on
     biharmonic bending stiffness at the point to pull the surrounding seabed. Zeroing curvature at
     `SOUNDG` turns soundings into zero-influence pinpricks.
2. **P11 — FC monotone slope penalty at `SOUNDG` keeping full biharmonic capacity (`sg=3`):**
   - *Observation:* Improved 4/5 probe charts (especially `US3EC08M` −4.5 m), **but failed the
     cross-band corpus**: regressed `GR4APP12` (`recon 99.8 → 117.1 m`), `JP34NC8G` (`ref 369 → 447 m`),
     and tripped Band-5 `p95_over` on `US3EC08M` (`1.234 → 1.764 m`, worse than `naive 1.500`).
   - *Root cause:* Initial `zP1` slopes incident to isolated soundings on long coarse triangles are noisy
     (e.g. bridging 100 m → 27 m), so anchoring PCG slopes to `zP1` at point soundings locks in P1 artifacts.
3. **P10 (sounding-based `p` estimator):**
   - *Rejected before C++ port:* Estimating Dean $p$ from interior `SOUNDG` depths vs. contour distance
     produced `p ≈ 0.4` across nearly all shallow strips due to IHO S-4 cartographic shoal-bias of
     charted soundings. Replaced with contour slope-ratio estimator ($S_-/S_+$).
4. **P12 — Standalone AMLE / $\infty$-Laplacian (`amle400`, Oberman 2005 / Almansa et al. 2002):**
   - *Rejected (`#158`):* Worse than both `naive` and `s2.5` (`GR4 50.0 m`, `GR3 103.4 m`, rougher
     `turn° 19.4–22.1°`). Kept as opt-in `amleIters = 0` only for diagnostic comparison.

**Public sources:** Fritsch & Carlson (1980, *SIAM JNA* 17(2):238–246); Dean (1991, *J. Coastal Res.*
7(1):53–84); Merwade et al. (2006, *J. Hydrology* 331:731–741); Wood (1996); Thibault & Gold (2000);
Prasad (1997); Dakowicz & Gold (2002/2003); IHO S-4 / C-13; Oberman (2005); Almansa et al. (2002).

## 2026-12-08 — One Surface Registry and a Frozen Product Default (`#161`)

**Decision.** `leadline densify` selects its product surface through one registry in
`src/densify.{h,cpp}`: `naive`, `canonical`, `strip`, and `tension` are registry entries reached by the
single `buildSurface(chart, method, params)` entry point, not separate CLI branches. The CLI spelling is
`densify --surface <name>`; `--naive` and `--strip` are deprecated aliases kept for one release. The
product enum is scoped as `leadline::surface::SurfaceMethod` because the Stage-4 estimator already owns
`leadline::SurfaceMethod` for per-face interpolation methods.

**Default-promotion rule.** The product default stays `canonical` until `#170` decides otherwise. After
that decision, the default may change only with **both** artifacts recorded together: (1) a hold-out
gate/promotion report showing the candidate's shape win and regression cost on data not used to tune it,
and (2) a dated DECISIONS entry naming the evidence, the old default, the new default, and the rollback
condition. A convenient implementation win, a bench-only scalar, or a viewer default is never enough.

**Reason.** In the week of 2026-12-01…2026-12-07 the product default moved three times while the bench
and viewer spoke different flag dialects; the most promising surface, `tension_surface`, was not even
reachable from the product CLI. One registry plus a recorded promotion rule removes the silent drift:
reachability is a product invariant, while changing the default is an evidence-backed decision, not a
side effect of landing an experiment.

**Public source.** No new geometric or interpolation method — this is an API/measurement-governance
decision. The surface methods themselves keep their existing citations: strip/canonical in the 2026-12
entries above, and tensioned continuous-curvature splines in the 2026-12-06/07 entries.

## 2026-12-08 — Chart-table visual tokens (`#179`)

**Decision.** Viewer-facing visual constants live in the permissive `web/tokens/` package, separate from
pipeline geometry. The continuous bathymetric ramp is cmocean `deep` embedded as 17 control samples with
its MIT permission text preserved. Relief is an independent weighted six-direction diffuse shader over TIN
normals for display only. The four-shade mode is explicitly **S-52-like/advisory**, uses draft plus
under-keel clearance for its default safety contour, resolves a missing requested contour to the next
deeper available contour, and keeps the non-navigational-depth notice.

**Reason.** The existing dark HSL viewer ramp is not perceptually uniform and mixes analysis overlays with
application chrome. A token package gives `#178` one display contract without changing the C++ surface or
introducing raster terrain logic.

**Public sources.** Thyng et al. (2016), “True colors of oceanography”, *Oceanography* 29(3),
DOI `10.5670/oceanog.2016.66`; cmocean MIT license, copyright (c) 2015 Kristen M. Thyng; Esri,
“Introducing Esri’s Next Generation Hillshade” (2014) and ArcGIS Pro hillshade documentation for the public
six-direction/Imhof-inspired display principle (principle only, not Esri's raster algorithm); IMO
Resolution MSC.232(82) §§5.8–5.9 and IHO DIPWG paper TSMAD24-DIPWG4-09.9B for safety-contour emphasis and
next-deeper-contour fallback. No non-public symbology or rendering implementation is used.


## 2026-12-08 — Product-output confidence contract (`#171`)

**Decision.** Product confidence is attached to the artifacts that carry depth rather than kept as a
Stage-4 demonstration grid. `leadline densify` writes ISO2 rows with per-segment mean/min confidence,
and probe scenes serialize the per-vertex array as `_CONFIDENCE` (the wire contract already established
by `#179`; the lowercase word in the ticket names the conceptual attribute, not a second JSON spelling).
The confidence model is the documented composition now in `GLOSSARY.md`: distance to original chart
constraint geometry, local contour-strip width normalized against the chart-wide reference width, and a
morphology/bracket-ambiguity multiplier based on directional disagreement of bracketing rungs plus
mixed/outside-bracket penalties. ISO2 writing fails if a segment has no confidence value; it never silently
invents 1. Scene surfaces without measured confidence omit the array, and viewers treat omission as
display confidence 1 only for backward compatibility with old fixtures.

**Reason.** BRIEF §0.5 makes uncertainty a property of every depth-bearing output. Confidence sampled
only into `confidence.grid` never reached the `.iso` artifact or live product surface. Keeping the model
on the product TIN also avoids resampling the chart through a raster, preserving the TIN-only constraint.

**Public sources.** Amante & Eakins (2016) for distance-from-data as an uncertainty driver;
Heuvelink & Pebesma (2002) and the kriging literature already cited in `docs/GEOMORPHOLOGY_METHODS.md`
for uncertainty as a spatially varying field. The exact exponential/width/ambiguity composition remains a
project engineering composition under stop-flag 031, not a copied or externally validated uncertainty law.


## 2026-12-08 — tension surface promotion evidence; agent recommendation is keep opt-in (`#170`)

**Decision.** No product-default flip is taken in this ticket, and the author promotion decision remains
pending. The agent recommendation is **keep `tension` opt-in, not reject it**: the mechanism produces a
large smoothness/eye improvement, but the frozen promotion rule is not met.

**Evidence.** The #170 registry corpus ran all 68 tune+hold-out cells with zero failures. On the frozen
12-pair hold-out, tension's hidden-rung shape geomean is 0.9474 with deterministic 95% bootstrap CI
[0.8515,1.0264], four charts better and three worse; JP44MONC is 1.0632 and AU439145 1.0614, so two
charts breach the +5% per-chart limit. Against the coarse-only flip control, positional shape is 0.9567
with CI [0.8695,1.0338], while mean turning angle is 0.6865 with CI [0.5193,0.8748]. Guard RMSE is a
tripwire, not the objective: its geomean improves to 0.9152, but NO3B1208__NO5E1209 is 1.0660, above
the +2% block. Flat-face fraction and isobath turning angle improve in every hold-out chart. On AU439145,
tension's maximum bench wall time is 132.29 s versus 176.99 s for canonical, but peak RSS is 533.7 MiB
versus 351.9 MiB for naive. Full evidence is `backlog/glm/tension_gate/REPORT.md`.

**Reason.** Promotion requires the upper end of the hold-out shape interval below 1.0, no chart worse
than +5%, and a clean guard tripwire. Tension fails all three independent requirements despite a positive
shape point estimate. Keeping it opt-in preserves a useful experiment while making the wall-depth and
hidden-bench instrumentation discrepancies explicit before any future default proposal.

**Public sources.** No new geometric method is introduced here. The measured method remains the public
biharmonic/tension literature cited for `#159`; the interval rule uses Efron & Tibshirani (1993),
*An Introduction to the Bootstrap*, Chapter 13, as recorded in the `#167` decision.

## 2026-12-08 — One product server: web/gateway plus leadline_service_worker (`#175`, `#188`)

**Decision.** The only product server is the Node `web/gateway` in front of `leadline_service_worker`.
`tools/viewer/serve.py` and the separate `tension_viewer_recompute --worker` mode are legacy and are to be
retired by `#188`; `#178` must consume gateway APIs only.

**Reason.** The gateway owns the worker pool, per-worker failure isolation, content-addressed artifact
cache, runs/jobs, and `/schema` proxied from `leadline params --json`. Keeping the Python viewer server as
a second endpoint implementation would duplicate security limits, cache semantics, crop behavior, and
failure handling. Consolidation does not invalidate the #165 hardening requirements: localhost-first bind,
bounded bodies, exact crop behavior, serialized worker access, and bounded caching must be carried into
gateway tests.

**Public sources.** No new geometric method or third-party algorithm — this is a service-boundary decision
based on the implementation evidence recorded in `#175` and the hardening requirements recorded in `#165`.


## 2026-12-08 — Lazy exact super-triangle rescue in constrained CDT (`#141`)

**Decision.** `delaunayConstrained` still tries the historical scale-1 super-triangle first, so inputs
whose constraint walks already completed keep byte-identical meshes. Structural strip-walk failures are
now typed, bounded errors (no proper entry triangle, hull boundary before the endpoint, more crossed
slots than the mesh contains, or a collinear apex outside the constraint span). Only that failure makes
the batch constrained build retry at super-triangle scales 100 and then 1024. The unconstrained
`delaunay` entry point intentionally keeps the legacy scale-1 behavior; the rescue belongs to the
constraint phase because the strip walk is the witness that the hull-rim contamination matters. For the
enlarged super-triangle, `inCircle` keeps the existing `__int128` fast path inside its proven input box
and falls back to an own exact sign-magnitude 256-bit integer path outside it; no floating-point
predicate or external dependency is introduced.

**Reason.** On the soundings-free v2 scaffold the scale-1 super-triangle is close enough to contaminate
the hull-rim triangulation: the 102-node set produced 156 faces instead of the full-hull 187, leaving
no properly crossed opposite edge for contour segment 9→10. Eagerly enlarging every super-triangle fixed
coverage but changed the already completing `verif_gate` thalweg (914→973 segments), violating the
valid-walk compatibility requirement. The lazy ladder fixes only inputs whose walk demonstrably fails;
`verif_gate` and the viewer scene remain byte-identical.

**Public sources.** No new triangulation method: Bowyer–Watson insertion and Anglada constraint insertion
remain the methods cited in the 2026-06 CDT entries; robust exact predicates follow the Shewchuk citation
in the 2026-06-19 predicate entry. The multiword integer arithmetic is ordinary schoolbook exact integer
arithmetic implemented in-project.

## 2026-12-09 — #134 metric audit is diagnostic-only; no projection conversion chosen

**Decision.** `tools/enc_metric_audit.py` is the standing ingest metric diagnostic, and
`tools/enc_to_chart.py --metric-audit` exposes the same measurement at conversion time. The audit compares
planar endpoint distances induced by the current `GEOREF` conversion with WGS84 inverse geodesics from the
PROJ `geod` executable. It also evaluates two diagnostic candidates — WGS84 meridian/parallel derivatives at
the cell mean latitude and a cell-centred transverse Mercator — without changing `Quantizer`, chart output,
or product geometry. Standalone `.chart` recovery uses CONTOUR-block extrema because the ingest bbox is
contour-derived whenever DEPCNT exists; other layers may legitimately extend outside it.

**Reason.** The projection design decision was under-specified without worst-cell corpus evidence. The 24
available real crossband ENC cells show current worst deviation 3687.605 m (3.4078%) on NO3B1208. WGS84
axis derivatives remove the fixed meridian bias but leave 3454.927 m (3.4092%) on the same cell's north edge.
A cell-centred transverse Mercator is millimetre-level on small/narrow cells but still metres on overview
cells (7.494 m worst), so a universal few-centimetre target is not evidence-supported. Choosing how the
product should trade piecewise frames, residual error reporting, and interface complexity remains the human
design decision named in #134.

**Public sources.** Karney 2013, “Algorithms for geodesics”, *Journal of Geodesy* 87(1):43–55, DOI
`10.1007/s00190-012-0578-z` (inverse geodesics as implemented by PROJ `geod`/GeographicLib); Snyder 1987,
*Map Projections: A Working Manual*, USGS Professional Paper 1395 (ellipsoidal curvature radii and transverse
Mercator); PROJ 9 documentation for the public executable behaviour. PROJ is Expat/MIT-style permissive and
is recorded in `THIRD_PARTY.md` as diagnostic-only.

## 2026-12-10 — canonical: evidence-allocation spacing cap + morphological enclosure gate on sounding guidance

**Decision.** Two coupled corrective changes to the frozen `canonical` product surface, measured together
on the typed crossband corpus (`backlog/glm/flat_floors/corpus_gated/summary_holdout.md`, 102/102 cells,
0 failures, vs the `corpus_typed` baseline and the `corpus_candidate` pre-gate intermediate):

1. **Allocation spacing cap** (`src/interpolate/insert_generators.cpp`): the minimum spacing of strip
   candidates inside wide open brackets is capped by the scale of the real cartographic sounding scatter
   (`min(0.15 * stripWidth, 0.4 * medianSoundingSpacing)`). Without the cap, candidates inside dredged or
   naturally flat beds were generated but rejected as `spacing` almost everywhere, so evidence-bearing
   beds received no free nodes at all (v2 fixture: axis pinned at 10.0–11.6 vs 12.0 truth).
2. **Enclosure gate** (`src/interpolate/tension_surface.cpp`, `enclosedSoundingMask`): a cartographic
   sounding carries depression evidence into the Shepard guidance term only when shallower contour
   vertices or shallower soundings surround it in at least 6 of 8 compass octants within its support
   range. Gated-out soundings still pin the surface exactly as original vertices; only their broadcast
   onto free nodes stops. On an open slope there are no pits or banks, so mid-slope soundings must not
   manufacture a depression.

**Evidence.** Depth guard is clean corpus-wide: worst canonical/naive ratio 1.0000 (limit 1.02); the
former blocker pair GR4APP12__GR5V6K03 moved 1.0400 → 0.9829, GR3CFQQK 0.8266, US3EC08M__US5BALAE 0.9733.
On the GR4 worst cluster the mean depth at holdout soundings went 163.3 → 135.8 m (naive 134, truth ~127).
The shape axis is a deliberate trade: geomean 0.9594 baseline → 0.9853 gated, with regressions
concentrated in NO3B1208/JP44MONC/US3EC08M and improvements in GR3CFQQK/AU439145. Recorded measurement
tension: the pre-gate broadcast *improved* hidden-rung shape scores on GR4 (0.771) while lying +44 m at
individual soundings — the shape axis rewards average deepening because sparse charts are shoal-biased,
so it must never be read without the guard axis. Regression coverage: v1 curved-channel and v2
dredged-channel axis recovery tests plus an open-slope no-broadcast test (the enclosure gate is the only
change; a negative-control build with the gate disabled shows the slope defect is gate-intercepted).

**Rollback condition.** If the flat-floor census on the gated candidate shows the shelf improvements
of the pre-gate allocation fix were lost, or if the allocation shape regressions on NO3B1208/JP44MONC/US3EC08M
are not understood by the end of the #191 corrective wave, revert the spacing cap first (it is the shape-axis
driver), keep the enclosure gate (it is depth-guard-positive and shape-neutral).

**Public sources.** Shepard 1968 IDW (already in GLOSSARY.md); Hutchinson 1989, "A new procedure for gridding
elevation and stream line data with automatic removal of spurious pits", *Journal of Hydrology* 106:211–232
(drainage/morphologic enforcement: depressions only where evidence declares them); Inaba et al. 1988 /
Gousie 1998 slope-line contour interpolation doctrine (open-slope depth read from bracketing contours, not
from point soundings), cited in the 2026-12-10 session analysis.

## 2026-12-11 — sounding guidance burned entirely: the term was an uncited invention

**Decision.** The scattered-sounding broadcast is REMOVED from the codebase, not merely defaulted off
(author's explicit order: "выжечь, сжечь, записать в тупики"): `tension.soundingWeight` and its
`addSoundingGuidance` penalty term, the enclosure-octant mask machinery that only existed to tame it,
and the clamp bracket widening by soundings are deleted; the solve returns to the `8ea0e20` formulation.
What stays: the allocation spacing cap (orthogonal insertion mechanism, measured shelf benefit) and the
open-slope no-broadcast regression test as a permanent guard against reintroduction. The v1/v2 channel
tests are recalibrated to the honest post-burn capability with the gap explicitly owned by #191-B —
they were born inside the broadcast session and encoded it as their premise.

**Provenance finding (author-ordered audit).** The term was introduced 2026-12-10 inside the v1
channel-fix session as an agent invention: inserted channel-bed nodes kept flat P1 heights, and
instead of repairing the cited geomorphological machinery the session added an asymmetric
deep-only inverse-distance pull of free nodes toward nearby deeper soundings. The GLOSSARY citation
(Shepard 1968) covers inverse-distance weighting as a scattered-data interpolation method, NOT this
usage as a one-sided soft constraint inside a tensioned-spline solve; no public source for the usage
exists or was cited. Under CLAUDE.md §1 that made it a trip-wire violation in spirit from the start.

**Evidence.** (a) GLM clean-baseline control (pit_census night run): the +28..+44 m GR4 open-slope
cluster never existed at `8ea0e20` — the broadcast itself manufactured it, and the enclosure gate's
GR4 effect was removing the broadcast's own defect. (b) Dose-response on JP44MONC hidden-rung
reconstruction: weight 0/0.5/1/2 → recon 118.2/122.0/123.2/127.1 (naive 123.5, baseline 115.1).
(c) Corpus `corpus_sw0` vs `corpus_gated`: shape geomean 0.9669 vs 0.9853 (baseline 0.9594), guard
clean, worst ratio 1.0007. (d) v2 dredged-channel axis survives on the allocation spacing cap alone
(11.0–12.07 m vs 12.0 truth); cost of removal is ~0.5–0.7 m mid-channel.

**Doctrine recorded (author, 2026-12-11, with the author's correction on enclosure).** Channel depth is
restored by reconstructing the bed ALONG the channel line (the thalweg/skeleton-axis machinery,
`thalwegWeight`); a depression deepens crater-like inward from its enclosing isobath — and enclosure
does NOT require a closed ring: the contour may wrap the feature only partially and continue on along
the slope (author's explicit correction 2026-12-11). **The commissioned literature audit
(`docs/refs/HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST.md`, same day) was itself critically reviewed on the
author's order (review appended as digest §H): its citations survive but its verdict answered a
strawman. Post-review synthesis: (a) no source licenses radial-symmetric crater deepening with a
computable amplitude — and none was claimed; (b) continuation-vs-flattening IS settled by published
doctrine in the author's favour — anti-terrace correction (Ware 1998), contours-always-close map
reading, and the Inaba/Gousie monotone slope line all make flattening the choice that needs evidence,
not continuation; (c) partial wrap licenses inward continuation and axis orientation, not depth
magnitude — amplitude comes from soundings/strip profile, uncertainty goes to the confidence field;
(d) hydrographic asymmetry (shoal bias normative, deep bias contextual) governs charting practice, not
reconstruction fidelity. The crater mechanism stays restricted to closed rings as a project heuristic;
any partial-enclosure mechanism is built in axial/monotone form (see #191-B);
a sounding outside those two is a point on the slope PROFILE and may at most warp that profile
monotonically (the Inaba/Gousie slope-line doctrine). Any future sounding-influence mechanism must be
one of these cited forms; a radial broadcast of depth values is not an acceptable form regardless of
kernel shape (the 2026-12-11 depth-class-affinity kernel variant was measured and rejected as ineffective).

**Rollback condition.** None: the mechanism is deleted and must not be reintroduced in any radial
form. The measured cost accepted by the author: mid-channel depth of the v1/v2 fixtures is carried
by allocation alone (v2 axis 11.10–11.99 vs 12.0 truth; v1 downstream bed does NOT recover — the
honest gap), to be closed by the along-axis/crater mechanisms of #191-B, never by reviving the broadcast.

## 2026-12-13 — a fixed PCG cap is not a convergence criterion (#195 contour-hinge study)

**Decision.** (1) Nothing is promoted: no hinge release, no `tensionScale` change, no dense-node configuration;
the product default is unchanged. (2) A result of a tensioned solve with a dense node set may be quoted only
together with the true relative residual of the holdout solve (`LL_DIAG=1`, the second `DIAG pcg` line; the
first belongs to the guard solve) and only after the measured quantity has stopped moving under a longer cap.
(3) The 2026-12-11/12 results "zone B 106 → 66 m (dense, hinge off, FC 16, tensionScale 10)" and "the contour
hinge is the layer that keeps the slope of the neighbouring strip from the free nodes" are withdrawn as solver
transients.

**Evidence** (`backlog/glm/hinge_study/REPORT.md` §2–§5, images in `backlog/glm/hinge_study/img/`). At the
product cap of 250 PCG iterations the holdout residual of every dense configuration is above 1 (tensionScale
2.5: 1.02, 10: 1.29, 20: 1.23), and between the 250- and the 5000-iteration control solves 49 % of the
hidden-rung samples of GR4APP12 move by more than 5 m. At 5000 iterations, releasing hinges gives zone B
194–208 m against 114 for the control, adds 9–11 reconstructed components and puts a flat 50.0 m terrace on
the section. With default nodes the product default is converged (GR4APP12: identical holdout records at 250
and 2500 iterations), and the committed kink rule does not help there either: zone B unchanged (105.7 m), both
directions 2.5–3.3 m worse. What stands at convergence: tensionScale 10 is worth 1.2–1.7 % on default nodes
(better or equal on six charts on the all-rows measure, mixed on bracketed means: GR4 −4.4 %, JP44 +4.5 %);
dense nodes are worth about 10 % on the whole hidden rung, at 2–8× the time and 3–7× the memory, and are
unconverged on two of six charts at 2500 iterations. None of this touches the product default, which runs
with default nodes.

**Public source.** The stopping rule is the textbook one for Krylov methods: Barrett, Berry, Chan, Demmel,
Donato, Dongarra, Eijkhout, Romain, van der Vorst, *Templates for the Solution of Linear Systems: Building
Blocks for Iterative Methods*, 2nd ed., SIAM, 1994 (preconditioned conjugate gradient, stopping tests on the
residual). This entry introduces no method.

**Rollback condition.** None: the product is not changed.

**Next.** The solve has no convergence criterion today (`solveTensionPcg` stops on the cap; the true residual
is printed afterwards by the diagnostic and is not used to stop): give it one (true-residual tolerance with
restarts), print the residual in the product log, re-take the dense baseline, and only then re-ask the hinge
question. A tolerance changes the run time of stiff charts (US3EC08M reaches 1.3e-7 only far beyond the cap),
so it lands behind a flag with its measured cost. Instrument: the positional truth-isobath metric must report
truth samples inside a pocket that lies exactly at the level separately from ladder terraces (`REPORT.md` §3.1).

## 2026-12-09 — post-#191/pre-#192 tension control evidence; no default decision recorded (`#170`)

**Decision.** No product-default flip is taken in this ticket, and the author promote / keep-opt-in /
reject decision remains pending. The post-#191/pre-#192 intermediate-control reading is narrower than the pre-#191 keep-opt-in
recommendation, but it is not final post-wall evidence: dense `tension` is a diagnostic reference rather
than a distinct default candidate in that state,
because canonical now uses the derivative-aware tension height solve on a much smaller scheduler topology
and dense tension still fails the frozen promotion rule.

**Evidence.** After #191 but before the #192 typed-wall head, the frozen #170 corpus was rerun unchanged: 17 pairs over 7 coarse charts,
naive/canonical/coarse-only/dense tension, 68/68 cells complete and 48/48 hold-out cells complete. On the
frozen hold-out, canonical has shape geomean 0.9594 with CI [0.9217,0.9927], no chart worse than +5%, and
guard worst 1.0002, so its row is `MET`. Dense tension has shape geomean 0.9405 with CI [0.8488,1.0147],
but the interval crosses 1.0 and AU439145 is 1.0616, so its row remains `NOT MET`; its hold-out guard
worst is clean at 1.0022. Tension versus the post-#191 coarse-only topology control has positional shape
0.9521 CI [0.8778,1.0178] and turning angle 0.6851 CI [0.5156,0.8702]. Because coarse-only now also uses
the tensioned height solve, this is a topology-density control, not the pre-#191 raw-height flip control.
AU439145 max total wall / peak RSS are canonical 93.82 s / 562.6 MiB and tension 70.42 s / 532.0 MiB.
Dense-tension duplicate-cell spread is zero in this corpus. Fixed-window visual crops and full evidence
are in `backlog/glm/tension_gate/REPORT.md` and `corpus170_post191/`; pre-#191 evidence remains only as
superseded context in `corpus170/`.

**Reason.** Shape is the objective and guard is a tripwire. Dense tension keeps the best positional point
estimate and smoothness, but it fails the frozen upper-interval/per-chart shape rule and exposes a tune
guard regression (US3EC08M 1.1459). Those intermediate facts support using it as a diagnostic reference while leaving
the product consequence to the author; they do not authorize an agent default flip. Because #192 changes
wall semantics and real-chart constraints, the authoritative corpus must be rerun post-wall before any
promotion conclusion is trusted.

**Public sources.** No new geometric method is introduced here. The measured methods and bootstrap rule
remain the public sources already cited for `#159`, `#167`, and `#191`.

## 2026-12-09 — post-#192 typed-wall #170 corpus is blocked before a verdict (`#170`)

**Decision.** No product-default flip is taken, and the author promote / keep-opt-in / reject decision
remains pending. No promotion conclusion is recorded from the post-#192 corpus: the authoritative typed
input corpus cannot produce a complete frozen verdict while AU439145 fails constrained-CDT construction.

**Evidence.** The frozen inputs were regenerated separately from all 24 required raw S-57 `.000` files with
current `tools/enc_to_chart.py` into worktree-local `data-local/crossband_typed/`; the shared legacy inputs
were not modified. All conversions completed with `collapsed=0`, and non-wall chart content is byte-identical
to the frozen legacy inputs after stripping `WALL` blocks. Typed ingest adds real CATSLC 4/5/6 `SLCONS`
quays (all at the default 3 m top height in this corpus where `HEIGHT`/`VERLEN` is absent) and makes
coastline ownership/zeroing explicit at shared vertices. On the typed AU439145 chart, `crossing_audit`
finds 27 crossing constraint pairs (24 contour/wall, 3 wall/wall). The first hard failure is a 3 m `QUAY`
segment crossing a `COASTLINE` segment; all four variants fail in all three AU439145 pairs. The full
68-cell corpus therefore ends 56 succeeded / 12 failed, with the 12 failures exactly the AU cells. The
frozen summarizer's Markdown path also crashes on the missing rows, so no replacement full verdict is
invented. A no-AU diagnostic using the same frozen summarizer gives canonical 0.9526 CI [0.9137,0.9864]
and tension 0.9219 CI [0.8255,0.9945], both nominally `MET` on six charts, but this omits the chart where
dense tension failed pre-wall and is not promotion evidence. Full evidence: `backlog/glm/tension_gate/REPORT.md`.

**Reason.** Shape evidence is authoritative only on the frozen seven-chart hold-out. Silently dropping AU,
falling back to legacy untyped inputs, or averaging older control rows would fabricate a verdict. The
exposed defect is upstream of tension: typed ingestion can produce mutually crossing hard constraints from
independently generalized published chart features, while the constrained CDT correctly rejects crossing
constraints. Repairing exact intersection/splitting or ingest semantics is outside #170; the complete
corpus must be rerun after that repair before the author decides the default.

**Public sources.** No new geometric method is introduced here. S-57 COALNE/SLCONS and HEIGHT/VERLEN
semantics are the public sources already cited in the typed-wall decision; the corpus rule remains the
bootstrap citation recorded for `#167`.

## 2026-12-14 — promote `tension` (#159 defaults) as the product default (`#170`)

**Decision.** Author verdict on `#170` (2026-12-14): **promote** `tension` (tensioned biharmonic surface
with `#159` defaults) to become the new product default, replacing `canonical`. The actual default flip
in `src/densify.cpp` lands in `#172` (Stage-4 headline gate and closure), per `#170` DoD.

- **Old default:** `canonical` (frozen by `#161`)
- **New default:** `tension` (`#159` defaults, wired via `#161` surface registry; flipped in `#172`)
- **Evidence:** `backlog/glm/tension_gate/REPORT.md`, `backlog/glm/tension_gate/corpus170_post196/`, and
  `backlog/glm/tension_gate/crops_post196/` (commit `e49c545`, measured on the post-`#194`/`#196` typed
  corpus with 0 crossings across all 7 coarse charts, 68/68 cells complete). On the frozen hold-out gate
  (`#167`, 12 pairs / 7 coarse charts), `tension` achieves `rule=MET`: shape geomean `0.9207` 95% CI
  `[0.8347, 0.9876]` (vs `canonical` `0.9582` CI `[0.9197, 0.9932]`), turning angle `×0.6684`, `0` charts
  worse than `+5%`, guard geomean `0.9643` CI `[0.9301, 0.9832]`, guard worst `1.0022` (`US5BALAF`). On
  `AU439145` (all 3 pairs), forward shape is `1.0082` (`+0.82%`, down from `+6.16%` pre-`#192`), backward
  `ref` improves `-10.1%`, RMSE improves on all 3 pairs, flat faces drop `56.3% → 44.0%`, and `tension` is
  faster and uses less RAM than `canonical` (`45.71 s` surface / `83.65 s` total / `536.0 MiB` RSS vs
  `65.04 s` / `113.47 s` / `613.5 MiB`). The sole guard tripwire is on tune pair `US3EC08M__US5BALAD`
  (`+14.59%` RMSE in a wide DEPARE band away from soundings), while both hold-out pairs of `US3EC08M` are
  clean (`0.9832`, `1.0022`).
- **Rollback condition:** revert the default in `src/densify.cpp` back to `canonical` (or promote a
  successor) if (a) Stage-4 eyeball review in `#172` rejects the `tension` headline panels/sections on
  real charts, (b) a subsequent hold-out gate after `#200`/`#201` (per-insertion local relaxation per
  BRIEF §1.1) beats `tension` on `#167` two-axis evidence, or (c) a production chart triggers a
  regression in surface invariants (`dangling_interior_ends > 0`, `isobath_on_land > 0`, or non-convergence).

**Public sources.** No new geometric method is introduced here; cites `#159`, `#161`, `#167`, `#194`, `#196`.


## 2026-12-14 — whole-`.iso` x-ray: what makes a closed ring "charted" (`#207`)

**Decision.** A closed ring of a product isobath at level L counts as charted terrain only if the chart
says something inside it, and the chart's own answer is read at the chart's own resolution:

- a sounding inside with `|z - L| > 0.1 m` — `support=sounding`;
- an original contour segment inside, of any level — `support=contour`;
- otherwise `support=none`: no chart data inside (the surface's invention), or marks inside that all sit ON
  L within 0.1 m (`level_mark`, the interpolation overshooting a pinned mark).

**Why 0.1 m and not a level fraction.** S-57 writes DEPCNT/DEPARE/sounding depths to 0.1 m, so a mark
closer than that to the level is the level; it cannot be evidence of terrain past it. The population that
decides this: with a 0.5 x level-step margin the overshoot rings disappear from the count on `GR4APP12`
(9 unsupported, 2 level-mark loops out of 699 closed loops) while `JP44MONC` keeps 29 level-mark loops out
of 208 — the same mechanism, resolved differently on two cells. A margin of a fraction of the level step
would have excused the 0.1-0.3 m overshoot rings, which are the common case on a 1 m level ladder.

**Why any contour level counts.** A contour inside the ring means the chart records relief there; whether
that relief is on the correct side of L is the bracket invariant's job (`#151`, `#199`), and duplicating it
inside a ring classifier would report the same defect twice in two currencies.

**Counters, not silence.** Ring assembly reports `openComponents` (isobath stopping at a chart/TIN/land
boundary), `pinchedComponents` (two loops touching at one vertex) and `degenerateSegments` (endpoints
inside one snap cell) per level. A component the assembler cannot turn into a ring is counted, never
dropped: a `0` that hides its own exclusions is not a measurement (the `#198` rule, same reason).

**What this is not.** Not a gate and not a product-default argument (`#161`): it is a measuring eye. Its
numbers on the promoted default (`d2f8651`, interval 1.0 m, cap 50 m) are in
`backlog/completed/207_product_iso_xray_verifier.md` and `gates/207/GALLERY.md`.

**Public sources.** No new geometric method: even-odd point-in-polygon (standard), uniform-bucket spatial
hashing, the ring/support verdict is a measurement rule over the chart, and the break verdict reuses the
`#199` derived-near field (DECISIONS 2026-12-14).

## 2026-12-14 — in-loop elastic gets mean-value (linear-precise) weights (`#203`)

**Decision.** `LiveCdt::vertexNeighbours` now returns **mean-value weights** instead of `1/d` for the #200
in-loop relaxation (`src/cdt.cpp`, `src/interpolate/local_relax.*`). A barrier-free vertex whose neutral
ring reproduces as a proper star uses

`w_j = (tan(a_{j-1}/2) + tan(a_j/2)) / |p_i - p_j|`, with `a_j` the fan angle at `p_i` between consecutive
ring neighbours in world metric (the chart's per-axis scales, task 133);

a ring a wall/land barrier cut open (a sector reaches `pi`), or a ring with fewer than three neighbours,
keeps the previous inverse-distance stencil — that is the wall-adjacent case and behaves exactly as
before. `LiveCdt::ringVertices` is the unweighted barrier-guarded ring, so the relaxation ball is walked
without building weights. The opt-in `localRelaxTension` (`--sched-local-relax-tension`, default `0.0`)
adds a damped biharmonic correction to each in-loop sweep; measured, it does not move the answer and stays
off (see below). The product default is untouched (#161): `localRelax` is still opt-in.

**Reason.** The sweep is a weighted average of the 1-ring, so it reproduces a plane only if its weights
satisfy `sum_j w_j (p_j - p_i) = 0` (linear precision). `1/d` satisfies that only on a symmetric ring; on
the irregular rings a real constrained CDT produces it pulls each interior height toward the densest part
of its ring — the densely digitized shallow contour — which is the shallow bias #201 measured
(15–41 m across the GR4APP12 50–200 m strip, `4 557 258` bracket clamps, max shift `180.87 m`).

**Evidence (frozen GR4APP12 hidden 100 m site, `#201` Site 2; `ref_sample_hash=588d4595e7573a40`,
`--holdout 100 --sample-step 25`, crop `[26807.44,32365.42,34807.44,40365.42]`, `budget=32768
--sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile`; raw:
`data-local/inverse203/`; "with answer", BRIEF §7).**

| run | in-loop relax | `unexc50` | `maxUnexc10` | crop `ref→rec` mean/p95/max (m) | clamps / max shift |
|---|---|---:|---:|---|---|
| `naive` | — | 13 | 132.04° | 164.9 / 520.5 / **964.9** | — |
| before, `1/d` | r 1000 m, 32 sweeps | 17 | 145.28° | 253.0 / 696.8 / 1021.3 | 4 557 258 / 180.87 m |
| after, mean-value | r 1000 m, 32 sweeps | **6** | **87.72°** | 230.9 / 589.9 / 989.1 | **2 601 971 / 63.40 m** |
| after, mean-value | r 250 m, 4 sweeps (product defaults) | 7 | 77.83° | **223.8 / 571.1** / 988.5 | 25 636 / 66.17 m |
| after, mean-value | r 2000 m, 64 sweeps | 8 | 85.99° | 231.3 / 590.0 / 989.2 | 16 916 746 / 63.37 m |
| after + tension 0.1 | r 1000 m, 32 sweeps | 6 | 93.21° | 230.8 / 589.9 / 989.1 | 3 682 303 / 66.26 m |
| after + tension 0.5 | r 1000 m, 32 sweeps | 10 | 117.97° | 230.1 / 589.8 / 989.8 | 4 439 805 / 62.61 m |
| global canonical | (no in-loop relax) | 1 | 51.60° | 102.5 / 288.3 / 393.5 | — |

1D section `(29500, 37209) → (31800, 37209)` (`--holdout-section`), depth at the 50→200 m trough:
`1/d` `55.9 m` at x=30650 vs `68.3 m` global and `60.8 m` mean-value — the shallow bias halves
(12.4 → 7.5 m) but is not removed.

**What the weight change did not fix (measured, not excused).** Three things survive: (a) the crop `refMax`
is still worse than `naive` (989.1 vs 964.9) and that maximum sits at `(31508, 37124)` — the NE embayment
`#201` already named unreachable without a slope-carrying term (global solve: 393.5 m there); (b) a false
`< 100 m` dip at `x ≈ 30100–30150` (98.9 m) still produces two spurious 100 m crossings
(`30115.6 / 30146.3` vs the single global crossing at `30469.6`), unchanged by the weights (the `1/d` run
has the same dip at `99.1–99.8 m`); (c) every ball size from 250 m to 2000 m and 4 to 64 sweeps lands
within 0.3 % of that same `refMax`. So the residual is not a weight artefact: it needs either a
slope-carrying term that a harmonic 1-ring elastic cannot supply, or the proposal heights themselves.
Follow-up filed for the dip and the embayment.

**Why the biharmonic term cannot supply it here.** The damped correction `z_i += omega * (L M^-1 L z)_i`
is `O(h^2 k^2)` of the harmonic defect for seabed features of wavenumber `k` on edges `h` — on this site
`h ≈ 65 m`, `k ≈ 1/(3.7 km)`, so the term is ~3 orders of magnitude below the term it is meant to
modulate, and raising `omega` to compensate breaks the 1D stability bound (`omega <= 0.5`, tested). A
local biharmonic *solve* over the ball (a small dense system, not a Jacobi step) is the real form; that is
not a one-day change and is filed as follow-up. The flag stays because it is tested (affine fixed point
and bounded perturbation), and turning it on is documented as an experiment, never a promotion.

**Rollback condition.** `meanValueWeights` returning `false` restores the inverse-distance stencil for
every vertex in one line; take it if a hold-out gate or a real chart shows the mean-value stencil worse
on shape. The canonical params hash moved `bcc1e7a8df3f9fe6 → 8ecb13160243d72b` only because a declared
scheduler field was added (`localRelaxTension = 0.0`); the surface the hash names is unchanged.

**Public sources.** Floater, M. S. (2003), *Mean value coordinates*, Computer Aided Geometric Design
20(1):19–27, DOI `10.1016/S0167-8396(03)00002-5` (weights, positivity, linear precision). Bobenko, A. I.
& Springborn, B. A. (2007), *A Discrete Laplace–Beltrami Operator for Simplicial Surfaces*, Discrete &
Computational Geometry 38(4):740–756, DOI `10.1007/s00454-007-9006-1` (cotangent weights; positive only on
a Delaunay star, which a constrained contour edge breaks — hence mean value in the loop). Smith, W. H. F.
& Wessel, P. (1990), *Gridding with continuous curvature splines in tension*, Geophysics 55(3):293–305,
DOI `10.1190/1.1442837` (the tensioned-biharmonic energy the opt-in correction is adapted from). Briggs,
I. C. (1974), *Machine contouring using minimum curvature*, Geophysics 39(1):39–48 (the swept relaxation
the loop already cited).

## 2026-12-14 — confidence admits spline departure from the original-chart P1 height (`#208`)

**Decision.** `ConfidenceField` multiplies its #171 distance/strip/morphology composition by one
evidence term at every sample point:

```
C = exp(−(1 + a)·(d/s)²) · exp(−(3·Δ / L)²)
```

where `Δ` is the absolute difference between the surface depth and the original-chart TIN P1 depth at
the sample (the #195 height-evidence reference: original chart vertices/constraints, same `trueP1`
barycentric read the tension solve audits against `height_evidence::kCoplanarEpsM`), and `L` is the
depth interval between the two charted contour rungs bracketing that original-chart P1 height
(`strip_detail::ladderLevels`; outside the ladder the factor is 1). Departures ≤ 1 cm
(`kCoplanarEpsM`) are treated as coplanar, and surfaces with no inserted free vertices keep the term at
1 (their P1 is the chart itself). The L/3 characteristic scale keeps the term in (0,1] and makes a node
displaced by three level intervals score far below the 0.55 hatching threshold. Confidence remains a
report only: no height, TIN or isobath coordinate changes.

**Evidence.** Before/after `headline_stage4` census on the three #172 scenes in
`backlog/glm/conf208/REPORT.md` and `backlog/glm/conf208/{before,after}/*.stats`:

- `trench_80`: hatched error mass 0.252 → 0.382; worst 7.68 m cell confidence 0.551 → 0.251; segment
  low-confidence fraction 0.119 → 0.145.
- `GR3CFQQK`: hatched error mass 0.593 → 0.612; segment low-confidence fraction 0.184 → 0.227
  (+4.31 pts, inside the +5 guard).
- `GR4APP12`: hatched error mass 0.375 → 0.389; segment low-confidence fraction 0.037 → 0.054
  (+1.72 pts).
- Sounding-cell calibration is preserved: 0.9973 / 0.9264 / 0.9693 measured vs
  0.7564 / 0.4563 / 0.5345 empty (before 0.9979 / 0.9286 / 0.9695 vs 0.7675 / 0.4740 / 0.5415).
- Geometry byte-identical before/after on all three scenes (only confidence columns differ).

**DoD target revision (recorded at close).** The ticket's numeric high-confidence-error-share targets
(`trench ≤ 50 %`, `GR3 ≤ 35 %`, `GR4 ≤ 30 %`) are not met as stated: measured 0.618 / 0.388 / 0.611.
The GR4 target is structurally unreachable by any term that vanishes when the surface equals chart P1:
36.5 % of GR4's squared error mass (and high-confidence error mass) lies on all-original P1 faces where
the product agrees with the chart to 1e-9 — that is chart-vs-truth generalization, not spline
departure. Raising the gain enough to reach trench/GR3 targets breaks the +5-point hatching guard on
GR3/GR4 (gain 16 gives GR3 +6.4 pts and still trench high 0.574). The revised close target is the
recorded census: hatched mass improved on all three scenes, trench worst-cell confidence halved-below
threshold, sounding-cell calibration and geometry preserved, hatching guard on GR3/GR4 met.

**Public sources.** Hörmann, Spinello & Schröder (2003), “C1-Continuous Terrain Reconstruction from
Sparse Contours”, *Proc. VMV 2003*, pp. 289–297, eq. 2 bracket-linear between-contour height (reused as
the bracket scale reference; digest `docs/refs/HORMANN_2003_PROFILE_DIGEST.md`); Fritsch & Carlson
(1980), *SIAM J. Numer. Anal.* 17(2):238–246, shape-preserving interpolation / overshoot criterion;
Amante & Eakins (2016) and Heuvelink & Pebesma (2002) for uncertainty growing away from what the chart
states. The exact squared-exponential composition remains a project engineering composition under
stop-flag 031, not a copied or externally validated uncertainty law.

## 2026-12-14 — shared chart vertex depth resolution in CDT input (`#209`)

**Decision.** `cdtInputFromChart` keeps exact-coordinate dedup, but a coordinate shared by several chart
features resolves to the **shallower** depth (min of sounding / contour levels / wall dry-side depth):
deterministic, independent of chart block order, and consistent with the S-4 shoal-safe bias. A charted
contour segment whose endpoint carries another feature's shallower depth stays committed as a constraint
(`mixed-depth`), never dropped. `auditChartIngest` (`src/chart_audit.h`) names the conflict cause (`ContourLevel`, `Sounding`,
`Wall`); `crossing_audit` prints these as `allowed` with the reason and per-class counts; the #172 census
in `tools/headline_stage4.cpp` reports crossings on mixed-depth constraints as
`*_source_crossings_allowed_mixed_depth_constraint` and keeps `*_source_crossings_diff_level` for
disallowed crossings.

**Why.** On the typed corpus all charted contour segments are committed (0 degenerate, 0 uncommitted on
all 7 coarse charts). The 147 GR3 / 67 GR4 #172 crossings were all on mixed-depth constraints at charted
contour-level junctions (lower contour passes through, higher contour branch ends on it) where the TIN has
one height per vertex; first-seen depth was block-order dependent. Shallower-wins makes the rule explicit,
keeps the through-contour at its own level, and leaves the three #172 surface row sets byte-identical
outside the census fields.

**Public sources.** S-57 DEPCNT/SOUNDG/COALNE semantics and IHO S-4 shoal bias already cited; no new
geometric method.

## 2026-12-14 — per-vertex tension length field (`#213`, opt-in only)

**Decision.** Add opt-in `--tension-scale-field` (default off) with `--tension-field-c` (default 0.07)
replacing the scalar `L_t = tensionScale · medianEdgeM` by

```
L_t(x) = clamp(c · w(x), 0.5 · medianEdgeM, 10.0 · medianEdgeM)
```

where `w(x)` is the chart's local bracket-strip width (`LevelLines` on the solve chart, nearest points of
the two rungs bracketing the vertex's original-chart TIN P1 depth; never the reconstruction or proposal
height). The harmonic term carries per-vertex coefficient `a_i = boost_i / L_t(x_i)^2` on symmetric
edge-averaged cotan weights (`scaleGraphForTension`), so it reduces exactly to the scalar operator when
`L_t` is constant; the biharmonic term is unchanged. Vertices outside the ladder keep the scalar length.
The clamp bounds are the extreme `tensionScale` band already swept in #205/#201 (0.5 and 10). The two new
schema rows move the canonical/tension params hashes to `00e86fc49583a135` / `fb2022a1aa1bab09`; the
declared default surface is unchanged (`base213` reproduces #205 base on all five tune charts).

**Evidence (`backlog/glm/213/LEDGER.md`).** Tune sweep c ∈ {0.05, 0.07, 0.09} on the five #167 tune
charts: no `c` met the DoD — best c=0.09 moves whole-chart direction-1 mean by +4.8 / +0.5 / +12.0 /
+2.2 / +2.3 % (AU/GR3/GR4/JP34/US3E) against the 2 % rule, a bite consistent with #205's finding that
local width — not one global scalar — governs the response. #201 sites: JP44MONC 10 m worst unexcused
115.9 → 102.4° (5 → 3) at c=0.09, GR4APP12 keeps `unexc50 = 0` but its crop gate turns PASS →
FAIL(maxStickTurn). Blind #167 hold-out: NO3B1208 unexcused 4 → 0 and JP44MONC 19 → 3, while means rise
2–12 % on four of five shared charts and AU worst unexcused 53.1 → 61.3°. On `headline_stage4` c=0.09
partly cures #212's `trench_80` overshoot (RMSE 1.294 → 1.052 m vs naive 0.973; >2 m cells 10.3 → 6.6 %
vs 5.4) but worsens GR3/GR4 RMSE (5.73 → 6.66 / 3.02 → 3.81 vs naive 6.92 / 4.21); `iso_quality --iso`
GR4 unsupported loops 9 → 3, unexcused breaks 7024 → 7101. The field is a partial lever, not a promotion:
**the product default stays `tensionScale = 2.5`, field off (#161).**

**Rollback condition.** `tensionScaleField = false` is the default and restores the scalar operator;
the field path is one optional branch in `solveWithTensionField` with no effect on product outputs.

**Public sources.** Smith, W. H. F. & Wessel, P. (1990), *Gridding with continuous curvature splines
in tension*, Geophysics 55(3):293–305, DOI `10.1190/1.1442837` (tension length as a spatial field);
Bobenko, A. I. & Springborn, B. A. (2007), *A Discrete Laplace–Beltrami Operator for Simplicial
Surfaces*, Discrete & Computational Geometry 38(4):740–756, DOI `10.1007/s00454-007-9006-1` (cotan
edge weights; symmetric edge-average of a per-vertex coefficient).

## 2026-12-15 — local biharmonic ball solve and chart-bracket option for in-loop relaxation (`#215`, opt-in only)

**Decision.** Add two off-by-default scheduler controls to the BRIEF §1.1 in-loop relaxation:

1. `--sched-local-relax-biharmonic` (`SchedulerParams::localRelaxBiharmonic = false`,
   `LocalRelaxParams::biharmonic`): solve the local discrete biharmonic energy on the free ball
   unknowns instead of explicit Jacobi sweeps. For each support row `k` of the ball plus its 1-ring
   halo (mean-value stencils, Floater 2003), `r_k = W_k z_k - sum_j w_kj z_j`; minimize
   `sum_k r_k^2` over free ball unknowns, all vertices outside the ball fixed (Dirichlet), original
   vertices pinned. Halo rows whose star fell back to inverse-distance weights (wall/boundary sector
   ≥ pi) are dropped from the energy so the affine-plane invariant holds to machine precision. The
   normal system `B^T B` is solved matrix-free by Jacobi-preconditioned CG (`sweeps` is the CG
   iteration cap) with a deterministic active set for bracket bounds (`lo`/`hi` clamp, KKT release).
   Public basis: Smith & Wessel (1990) continuous-curvature minimum-curvature spline energy (the
   `T = 0` limit; Geophysics 55(3):293–305, DOI 10.1190/1.1442837), Botsch & Kobbelt (2004) local
   biharmonic modelling (ACM TOG 23(3):630–634, DOI 10.1145/1015706.1015751), Floater (2003)
   mean-value coordinates (CAGD 20(1):19–27), Hestenes & Stiefel (1952) conjugate gradients
   (J. Res. NBS 49:409–436). No tension blend is added; pure biharmonic was measured sufficient.
2. `--sched-local-relax-chart-bracket` (`SchedulerParams::localRelaxChartBracket = false`): widen an
   admitted candidate's bracket from the owner-face corner depth range to the chart rung interval
   bracketing its proposal height (the same strip bracket the global clamp uses). This removes the
   measured false `<100 m` dip cause at `x≈30100–30150` on GR4APP12 (node at `(30067,37084)` clamped
   at local `lo=125` while chart rungs are `[50,200]`).

Both defaults keep the product surface unchanged (#161); canonical params hash moves
`742a86aca9477703 -> 21439f8ee7032581`, tension hash stays `1fefe6b1655f6ecf`, and the default
product #207 x-ray matches the #207 baseline exactly. No ball-radius/node cap was needed: GR4APP12
frozen mesh `wall_s 27.52 s` at r1000/s32 vs `23.72 s` harmonic (+16 %), `13.72 s` at r250/s4;
AU439145 4096 insertions `56.50–56.99 s` vs `57.95 s` harmonic / `70.56 s` global.

**Evidence (`backlog/glm/215/LEDGER.md`).** GR4APP12 hidden 100 m (`ref_sample_hash=588d4595e7573a40`):
naive `unexc50 13`, `maxUnexc10 132.04°`, crop `ref→rec` mean/p95/max `164.9/520.5/964.9 m`, NE
embayment `964.9 m`, three 100 m crossings. #203 mean-value stayed at `989.1 m` and crossings
`30115.6/30146.3/30448.4`. Biharmonic r1000/s32: `unexc50 5`, `maxUnexc10 84.18°`,
`77.8/196.8/289.2 m`, NE `155.9 m`, one crossing `30520.0`. With chart bracket: `unexc50 3`,
`maxUnexc10 63.95°`, `71.1/204.4/296.2 m`, NE `92.9 m`, crossing `30538.8`. Harmonic + chart bracket
alone removes the triple crossing (`30446.9`, clamps `2.60M -> 0.130M`) but crop max stays `999.2 m`.
JP44MONC hidden 10 m with `--sched-need-gain 10`: biharmonic `unexc50 6 -> 4` but local max unchanged
`813.6 m` and local mean `293.5 -> 299.3 m` (neutral, recorded). Unit tests: affine plane fixed to
`0.000e+00 m`, perturbed spike stable (`10.0 -> 0.0000 m`), curved-strip RMS harmonic `1.7754 m` vs
biharmonic `0.6829 m`.

**Rollback condition.** Both flags default false; turning them off restores the exact #203 harmonic
path and #161 default surface. The only default-visible change is the canonical schema hash from the
two new declared off-by-default fields.

## 2026-12-15 — local tensioned-biharmonic QP relaxer behind an opt-in flag (`#216`, opt-in only)

**Decision.** Add `--sched-local-relax-qp` (`SchedulerParams::localRelaxQp = false`,
`LocalRelaxParams::biharmonicQp`), a local variational relaxer for the BRIEF §1.1 in-loop step, without
touching the product default (#161). One call solves a box-constrained QP on a cascadic Schwarz ball
around the newly inserted seed: barrier-guarded BFS of `k=3` rings or strip-scaled radius
`clamp(0.3·w_strip, 2.5·h_med, 30·h_med)` capped at 128 free interior vertices, plus a 2-ring frozen halo
from the local submesh; symmetric cotangent M-matrix `L` (`0.5(cot α + cot β)`, one-sided negative
cotangents clamped) with lumped barycentric mass `M`; spatially varying tension length
`L_t(v) = clamp(c·w_strip, k_min h_local, k_max h_local)` attenuated to 0 inside a flat sounding's
nearest-neighbour spacing `R_s`; SPD Fritsch-Carlson contour-normal slope penalty on smooth original
contours (kink/wall/flat-pin rows released per #195/#204); box bounds from the #215 chart rung bracket;
solved matrix-free by PDAS (Hintermüller–Ito–Kunisch 2002) + Jacobi-PCG. A local quadratic energy
`E(z) = 1/2 Σ L_t²/M ((Lz))² + 1/2 zᵀLz + 1/2 Σ γ (z_j - (z_c+g_c·(p_j-p_c)))²` makes the affine-plane
invariant exact to `2.1e-14 m` and KKT residual `8.3e-12`. Public basis: Smith & Wessel (1990), Bobenko &
Springborn (2007), Fritsch & Carlson (1980), Hintermüller, Ito & Kunisch (2002), Stein et al. (2018)
boundary rule, Toselli & Widlund (2005) Schwarz motivation; moments Floater (2003) kept as #215 fallback.
The default canonical params hash moves to `35f859d337259870` (one off-by-default schema field); tension
hash stays `1fefe6b1655f6ecf`.

**Measured deviations recorded (`backlog/glm/216/LEDGER.md`).** The flat-sounding gate uses a stricter
`relief < 0.6` than #204's 1.0, and the Fritsch-Carlson target takes the steeper bracketing side rather
than the harmonic mean; both were needed to keep the coastal side of GR4APP12's hidden 100 m bend
(`unexc50 3→2`, `maxUnexc10 63.95→62.35°`, crop max `296.2→285.5 m`, NE max `285.5 m`, one 100 m crossing
instead of three). The frozen JP44MONC hidden 10 m site has 0 closed loops and local mean `299.3→289.5 m`,
but exact-level tie segments at pinned `z=10` soundings remain because the frozen scheduler leaves no free
node in their triangles; recorded as a shortfall with the proposed fix (denser sounding-plateau insertion
or contour plateau tie rule). Product opt-in x-ray b4096: GR4APP12 matches #215 (`unexcused 9498`,
unsupported 2, `<100 m` 121, dangling 0, land 0); JP44MONC `level_mark 29→18` (target ≤7 not met).
Runtime: GR4APP12 product `10.18→10.69 s`, AU439145 `56.02→58.82 s`.

**Rollback condition.** `localRelaxQp = false` is the default and restores the exact #203/#215 path and
all #161 product outputs; removing the flag/field and `local_relax_qp.{h,cpp}` restores the prior tree.

**Open follow-ups filed, not just ledgered:** `#223` (`backlog/new/223_exact_level_sounding_plateau_contour_spikes.md`)
for the JP44 exact-level sounding plateau tie spikes, and `#224`
(`backlog/new/224_216_qp_remaining_quality_targets.md`) for JP44 x-ray `level_mark 29 → ≤7` and the
GR3CFQQK opt-in regression; renumbered from `#221`/`#222` (numbers reserved for `#219`'s design ticket
and the depth band, `AGENTS.md` 2026-12-15: no hidden-isobath gates above 50 m).

## 2026-12-18 — Research modes: single-model default, multi-role for claims that need independent verification

**Decision.** [docs/RESEARCH_LOOP.md](docs/RESEARCH_LOOP.md) names two modes that share the same
iteration, tools and evidence files. Single-model investigation is the default: one agent owns the
question, work and check; the check is labelled "self-review" unless an independent critic can be
run. Multi-role research (orchestrator, executor, optional critic as separate contexts, possibly
different models) is used when a claim must survive a verifier that did not see the reasoning:
tuning against a fixed benchmark, "works on unseen scenes/charts", promotion/default changes,
measured ceilings or dead ends others rely on. The ticket records the mode and any switch.

**Why.** The 15-run experiment (F0-F14) showed that a fixed prompt scores 32/32 on one run and 25/32
on another, and rules tuned on synthetic scenes transferred to unseen charts only for chart-relative
geometry. Independent verification (own scorer, blind maps, closed battery) caught weak-proxy false
passes that the executor's own report had accepted. The cost of multi-role (two contexts, prompt
harness, slower iteration) is not justified for exploration.

**Rules that move with multi-role.** Executor sandbox isolated from blind data (tmpfs over the
experiment root, bind scratch + read-only training data, in-sandbox control-file check); two
batteries (open tests for the executor, closed fixed battery for the orchestrator with PASS/FAIL
summary only); blind-access journal; harness-written `results.tsv`; mutation set for the battery;
five-kind circular-evidence catalogue. Rollback: single-model mode remains valid for everything
without an independent-verification trigger; no product code or default is changed by this entry.

## 2026-12-18 — Channel verification: flank contrast is the defining test; wall-bounded corridor detector still unproven

**Decision.** A channel candidate is accepted only when the axis is deeper than BOTH flanks
(P-ch2), measured by an external flank test, not by a threshold tuned to window size. On the
2026-12-18 series: gr5qqk08 +11.0 m (PASS 1.00), au5has01 +7.8 m (0.88), gr5v6k02 +12.7 m (1.00),
blind jp54nc8h +7.4 m (0.92), blind no5e1209 +6.7 m (0.92); jp54nc8h correctly EMPTY (no corridor,
PCA eigenratio 1.92). A one-sided deepening is a slope. The bay_wall_channel case (channel IoU
0.52-0.64) is a shelf gully sharing the depth-anomaly field with the real channel; separating it
needs a wall-bounded corridor detector (water between opposing WALL/LAND lines), designed but not
verified.

**Why.** Background-scale tuning (sigma from window size) fixed one plateau-edge defect but was not
the class definition. The flank test comes from the hydrographic definition
([GEOMORPH_PRINCIPLES.md](docs/GEOMORPH_PRINCIPLES.md): channel is restricted on either side).
**Limits.** Flank test needs a corridor with bounding contours; open-coast channels and very sparse
soundings give INSUFFICIENT rather than PASS.

## 2026-12-18 — Pit and bank verified by azimuthal closure on the detrended TIN; in-channel shoals exempt

**Decision.** Pit candidates pass a closure gate (ring shallower on all azimuths, perimeter
fraction threshold) and bank open-water candidates pass the dual ring-deeper gate, both measured on
the detrended surface `z - blur(z, 0.15 * scale)`. Truth masks are validated first: a truth
component whose ring is as deep as the object is a fabrication wider than its signal and gets
repaired, not scored. In-channel shoals (inside a corridor whose shoulders are shallower) are
exempt from all-azimuth closure by construction; they are accepted on the morphological shallowness
and sounding-direction checks instead.

**Why.** Closure is what the classes mean (closed local depth maximum/minimum), and a ring test
independent of the detector exposes weak-proxy false passes: 3 of 20 real-chart verdicts from the
sounding-direction proxy failed closure (two open troughs on gr5/gr5v6 and a shelf cell next to a
channel that is deeper inside than its ring).
**Limits.** A real pit or bank on a slope can fail closure because the downhill ring is deeper; the
detrend scale can remove large objects. The detrend sigma is diagnostic (near object radius gives
meddiff ≈ 0), so closure is not a universal verifier.

## 2026-12-18 — Sounding-spacing scale basis `s_snd` replaces export-window scales; only object-resolution gates are kept

**Decision.** `s_snd` = median nearest-neighbour sounding distance is the chart-relative scale
(80 m synthetics, 64-216 m real charts). Wholesale replacement of the object radius `R_obj` by
`s_snd` is rejected: the ratio `R_obj / s_snd` varies 1.9-37x across scenes, so no export-invariant
constant exists. Ported only as minimum-equivalent-diameter gates under `s_snd`: pit >= 0.5 *
`s_snd`, bank >= `s_snd` (removes sub-resolution specks). Detection thresholds that changed by
export-window size were removed.

**Why.** A reset of export extent changed every threshold field and could change labels for the
same bank. **Limits.** Sub-resolution objects are declared unresolvable, not detected.

## 2026-12-18 — v10 semantic redesign not adopted; its verified parts ported one at a time

**Decision.** The semantically clean redesign (v10: full partition wall>pit>bank>channel, s_snd
scales, closure+perimeter verification, DEPARE attribution-only, wall land-adjacency) scored
13/20 on real charts against 20/20 for v9 and is not adopted. Production stays v9-family; v10.py
stays as a research artifact explaining the regression. Of its parts, these are ported and each
re-verified: minimal partition `bank &= ~pit` (the channel envelope legitimately contains banks and
pits; full precedence was measured to cost forked_inlet channel 0.788 -> 0.679), `s_snd` gates,
closure+perimeter verification, DEPARE as attribution only, wall land-adjacency + shore cap.
Each change was regression-checked separately against synthetic scenes, five real charts and the
battery.

**Why.** Wholesale replacement broke at sounding scale: shelf vs shoal is indistinguishable by
closing/dilation at 64-216 m, and hysteresis floods or empties. Surgical porting let each loss be
attributed (the three real-chart verdicts lost were weak-proxy false passes that fail closure).
**Limits.** Remaining fails: bay_wall channel, compound_reach and forked_inlet pit+bank recall of
large morphological regions (compact detectors miss them by construction).

## 2026-12-18 — Geomorphons rejected as class detector; TIN reconstruction noise is the measured ceiling for in-channel and slope objects

**Decision.** Geomorphon forms are not used as class masks. On GR5QQK the geomorphon valley mask
and the channel mask share 0 cells at every search radius tested; geomorphon "valley" is local
incision relative to the horizon, not a contour-bounded corridor. Bank forms cover non-shoal shelf.
No detector tested (TPI/BPI, top-hat, hysteresis, geomorphons) separates ~1-2 m in-channel shoals
and slope pits from TIN reconstruction noise at usable chart scales; this ceiling is recorded with
measurements, not patched. Recall failure on large morphological regions (compound_reach,
forked_inlet pit+bank) is a detector-shape limit, not precision.

**Sources.** Literature in [GEOMORPHOLOGY_METHODS.md](docs/GEOMORPHOLOGY_METHODS.md) §15
(Jasiewicz & Stepinski 2013; Weiss 2001; Lundblad et al. 2006; Walbridge 2018; Kattilakoski 2024;
Kastrisios 2023; Peters et al. 2013; IHO S-4). **Rollback.** None needed: no detector change was
adopted; tests and battery are in `tools/`.

## 2026-12-18 — Region battery v1.1 from the mutation set: both-flank contrast, section centres, boundary contrast

**Decision.** The region verification battery in `tools/verify_morph.py` is version 1.1. Running the
mutation set (`tools/test_battery_mutations.py`) as the first post-import experiment exposed three
battery defects, fixed in this version:

1. The channel flank test compared the axis against the SHALLOWER flank (`min`), so a one-sided
   deepening passed. It now requires the axis to exceed the deeper flank (`max`).
2. Cross-sections were anchored at an arbitrary boundary cell; they are now centred per slice on
   the mask centroid, with local half-width.
3. The scale-relative closure ring passed a flooded mask (mask dilated 12 cells kept closure 0.87).
   A boundary contrast shell (4 cells inside vs outside, fraction >= 0.6 in the class direction) is
   added: truth bank 1.00, 12-cell flood 0.52.

After the fixes truth masks PASS on all 8 #220 fixture scenes; all 11 mutations (negative controls,
class swap, boundary flood, speckle, displacement, one-sided deepening) are caught. The real-chart
run with the stored production prototype under v1.1 differs from the earlier v1.0 record and is
taken as the current measurement: channel PASS balad/au5has01, EMPTY jp54nc8j/jp54nc8h, FAIL
gr5qqk08 (mask sits on the plateau edge, flank meddiff -6.2 m), INSUFFICIENT gr5v6k02/no5e1209;
pit PASS balad/jp54nc8j/no5e1209, INSUFFICIENT gr5v6k02; bank PASS balad/jp54nc8j/gr5qqk08/au5has01,
FAIL jp54nc8h, INSUFFICIENT gr5v6k02/no5e1209. The earlier "channel solved on 5 charts" statement
held for the classifier masks generated in that session and the v1.0 flank criterion; it is not a
property of the stored production prototype under the corrected battery.

**Why.** The mutation set exists to find exactly these false passes; fixing the instrument before
using its verdicts is the rule in [docs/RESEARCH_LOOP.md](docs/RESEARCH_LOOP.md). **Rollback.**
None needed: the battery is a tool, not product code; `BATTERY_VERSION` records the change.

## 2026-12-18 — Free points go between the chart's own data by spacing laws; a regular grid is not the placement model (author)

**Decision (author).**
1. A regular, spacing-driven fill is not an acceptable placement model for the product surface. This
   covers the `tension` path's seeding (`prepareTensionMesh`: free vertices at `densityFactor` × local
   chart spacing within `[minSpacingM, maxSpacingM]`, then ODT/Lloyd relocation). It stays the product
   default only until a replacement passes #161; no further work goes into tuning it as a placement method.
2. Free points are placed **between the source data** — contour vertices, constrained contour edges and
   soundings — by explicit laws for how far from that data a point goes. The laws are derived from the
   chart (local strip width, contour link length, sounding spacing), not chosen per chart. Finding them is
   research under BRIEF §1.1, control "where and how densely points are inserted".
3. **Not adopted:** drawing an intermediate isobath directly as a curve between the two bracketing source
   isobaths and deriving the surface from it. The product is a TIN: the vertices of such a curve would
   still need heights and a triangulation, so the construction moves the problem instead of solving it.

**Why.** BRIEF §1.1 makes insertion a control of the surface; a fill that ignores where the data are
cannot carry a placement law. Evidence that placement relative to the data drives shape defects:
2026-06-22 (targeted insertion into depth-spanning slivers: overshoot 0.75 → 0.077 m, ringing 15 % → 0.4 %)
and #223 (exact-level soundings with no free node within 600 m; local height relaxation cannot reach
them). Public sources for placing points relative to the data: Ruppert 1995, *A Delaunay refinement
algorithm for quality 2-dimensional mesh generation*, J. Algorithms 18(3):548–585; Thibault & Gold 2000,
*Terrain reconstruction from contours by skeleton construction*, GeoInformatica 4, doi:10.1023/A:1026509828354.

**Rollback.** None: a direction decision. The product default is unchanged until #161.

## 2026-12-18 — Smooth surface: C1 patches as an opt-in path; overshoot is governed by the normals at the source data, chosen by geomorphological rules (author)

**Decision (author).**
1. **C1 inside the triangle is allowed** as a separate opt-in surface path (piecewise-cubic macro-elements on
   the TIN, e.g. Clough–Tocher), first prototyped on a few sites; P1 stays the product path until a C1 path
   passes #161. Contouring, the `.iso` format and the validators move only after the prototype.
2. **A crease is allowed across a source isobath.** On a C1 cubic patch the curve along an edge is fixed by
   its end values and along-edge derivatives, so an edge of a polyline source isobath stays exactly on its
   level only if the gradient at each contour vertex is normal to both incident contour edges — at a bent
   vertex that forces a zero gradient and a terrace. The surface is therefore C1 inside each strip between
   source isobaths and may break slope across a source isobath; chart vertices and contours stay exact
   (AGENTS.md §2).
3. **Overshoot is governed by the normals at the source data.** On a smooth interpolant whose node gradients
   are given, an overshoot comes from those gradients (shape-preserving interpolation: Fritsch & Carlson
   1980, SIAM J. Numer. Anal. 17(2):238–246; range-restricted scattered-data interpolation adjusts the
   gradients at the data points, Schumaker & Speleers, *Nonnegativity preserving macro-element
   interpolation of scattered data*, CAGD 27(3):245–261, 2010). The normals are to be chosen by
   **geomorphological rules** — e.g. a steep descent that the chart ends on a flat floor must not continue
   past the contour into a deepening the chart does not show. Finding those rules is research (#227);
   `docs/GEOMORPH_PRINCIPLES.md` is their registry. Bracket bounds in the solver and the post-solve clamp
   are a safety net, not the method.

**Why.** The author's goal is a smooth surface without overshoot (BRIEF §0.1). The present controls treat
overshoot with soft penalties and a post-solve clamp, and the clamp itself creates kinks; the existing
P1–P12 rules act as penalty weights inside the solve, not as the gradients of the interpolant.

**Rollback.** None: a direction decision. The product default is unchanged until #161.

## 2026-12-18 — #226: region battery v1.2 fixes the closure detrend scale; recall gets its own closed scorer

**Decision.** `tools/verify_morph.py` is version 1.2: the closure and cross-axis tests detrend with
sigma = 2 × the object's equivalent radius in cells, as their docstrings always stated. v1.1
computed `max(2, r_cells / dx_metres)`, which is 2 cells on every chart: a high-pass that removes
the relief of any object wider than a few cells. Recall on synthetic scenes is scored by a new
closed tool, `tools/score_region_truth.py`, per truth object, with each object typed from the dense
truth grid alone: `closed` (passes the closure test on the truth grid) or `unclosed`.

**Evidence.** Truth masks of the 8 small scenes PASS under v1.2; mutation set 11/11; a new truth
case (flat-topped bank, radius 32 cells on a slope) fails under v1.1 (closure 0.73) and passes under
v1.2 (1.00), now part of `tools/test_battery_mutations.py`. On the stored v9 prototype the verdict
set is identical at sigma = 1 × r and 2 × r; jp54nc8h bank changes FAIL 0.54 → PASS 0.85. Truth of
the three big scenes fails closure under every sigma for in-channel shoals and slope/coast objects;
a channel-restricted context ring made those worse (0.00–0.05) and was not adopted. Every `closed`
truth object has TIN relief/noise ≥ 4.6 (`z_p1` minus truth grid), so missing it is a detector
defect, not a noise ceiling. Fresh closed instances (pit/bank centres jittered ±80 m, axes ×0.8–1.25,
amplitude ×0.85–1.15, new sounding seeds; bay_wall channel line/width/depth jittered) are generated
by `tmp/landform-experiment/heldout/fresh/gen_fresh.py` and stay in the closed zone.

**Why.** The morphology battery judges only emitted masks; an EMPTY class passes it, so deleting a
hard class would read as a fix. **Limits.** Unclosed objects have no verification test; real
charts have no recall reference. **Rollback.** Tools only; `BATTERY_VERSION` records the change.

## 2026-12-18 — #226: executor sandbox becomes a whitelist after a measured leak of the unseen charts

**Decision.** `scripts/research/run_executor.sh` mounts tmpfs over `$HOME`, `/tmp` and, inside the
repository, `data/`, `data-local/`, `tmp/`, `.git`, `.worktrees`, `gates/`, `backlog/glm/`; it binds
back only the devin CLI state and the scratch directory. Training charts, grids and TSVs are copied
into the scratch. The in-sandbox check also fails when any of those directories is non-empty.

**Evidence.** Under the previous sandbox a shell inside it listed
`~/flash-prompt-test/heldout/real/{gr5qqk01,…}.tsv`, read the battery copy there, and read
`git show HEAD:tools/verify_morph.py`; `data/enc/crossband` and `~/.codex/...` copies of
JP44MONC/NO5D1211 were readable. After the change the check passes and turns red (exit 3) when
`--data data/enc` is bound. The blind journal records that the three unseen charts were readable by
the F13–F15 executors. **Rollback.** None; the sandbox only removes reads.

## 2026-12-18 — #226: classifier v11 (F16 run rA) adopted as the research prototype; rB and rC rejected

**Decision.** `tmp/landform-experiment/F16/rA/prototype.py` (sha256 `8f4c8bd2…`) replaces v9 as the
research prototype and the `tools/run_battery.py` default. No `src/` or product default changes.

**Rule (written before scoring, `S226/LEDGER.md`).** Real-chart PASS count must not drop and no
new FAIL; closed fresh recall (pit + bank `closed` objects) must exceed v9's 10/24 with bank
false-positive components ≤ 21; fresh channel median IoU ≥ 0.70.

**Evidence (harness `scripts/research/score_run.py` → `battery.tsv`).**

| run | real PASS / FAIL | fresh closed pit | fresh closed bank | bank fp | fresh channel med | fresh bay med |
|---|---|---|---|---|---|---|
| v9 | 10 / 1 | 7/16 | 3/8 | 21 | 0.73 | 0.55 |
| rA | 10 / 1 (jp54nc8h bank PASS → EMPTY, jp54nc8h pit EMPTY → PASS) | 12/16 | 6/8 | 20 | 0.73 | 0.55 |
| rB | 9 / 2 (jp54nc8j bank PASS* → FAIL) | 11/16 | 5/8 | 21 | 0.79 | 0.66 |
| rC | 10 / 1 | 7/16 | 3/8 | 21 (+3 pit fp) | 0.73 | 0.55 |

rA meets the count rule only net: it deletes the jp54nc8h bank (455 cells) that battery v1.2 passes
(pooled ring closure 0.85, boundary 0.93). rA's own check counts ring sectors: 5 of 8 sectors deeper
(0.625 < 0.65) at its 2 × r detrend. The two operationalizations of P-ba1 "deeper on all azimuths"
disagree on this bank; the sector count is the stricter reading. Which one the battery uses is an
open decision for session 2, to be validated on truth before any verdict depends on it.
Unseen charts gr5qqk01, jp44monc, no5d1211, run once after adoption: v11 has no FAIL and adds a pit
on no5d1211 (closure 0.87); v9 the same minus that pit. Controls without objects stay empty.

**Limits.** One of three runs met the rule, so the prompt is not shown to move recall reliably.
rB's detector runs only when DEPARE coverage < 25 % (synthetic path). In v11 the in-channel pit
closure check is non-selective (rA measured: disabling it changes no output); fixed-constant gates
select. Fresh instances share the generator family. Bank false positives (20) remain far above
target. Review was self-review. **Rollback.** Point `tools/run_battery.py` back at
`F5/scratch/prototype.py` (v9) if session 2 finds a v11 regression on a closed set.

## 2026-12-18 — Contour tie: an exact-level vertex that only touches the level takes its neighbours' side (#223)

**Decision.** In `contourLevel`, a vertex whose depth equals the level keeps the old tie (`z >= level` is
above) unless it is free (not on a chart constraint) and every off-level neighbour lies below. Such a vertex
is classified below. On an edge whose ends are both exactly on the level but got different sides, the crossing
sits next to the end classified above. The side is decided once per vertex for every face.

**Why.** A chain of exact-level soundings that only touches the level (shallower all round, deeper water at
one end of the chain) has a zero-area level set. The old tie put it on the deep side, and the walk drew a
zero-width there-and-back tongue along the chain: the 93–180° turns on JP44 hidden 10 m (#216, #223). One sign
per vertex keeps the walk a closed 1-manifold, so #151 holds; constrained vertices keep the old tie, so source
contours are reproduced exactly. Consistent per-vertex symbolic perturbation: Edelsbrunner & Mücke,
*Simulation of Simplicity*, ACM TOG 9(1):66–104, 1990.

**Evidence** (`backlog/glm/223/LEDGER.md`, with answer for the hidden isobath). JP44 hidden 10 m, frozen #216
command: `unexc50` 4 → 1, `maxUnexc10` 180° → 76.5°, `recon_br` mean 149.3 → 144.4 m, 0 closed loops.
Product x-ray GR4APP12 / AU439145 / JP44MONC: `dangling_interior_ends` and `isobath_on_land` 0 / 0 before and
after; unexcused 7024 → 7024, 5712 → 5711, 723 → 722; degenerate segments 693 → 674, 2462 → 1774,
582 → 459. GR4APP12 hidden 30 m opt-in QP unchanged (130.6 / 628.7). The surface is untouched: this is a
contour-extraction fix, not a default surface change (#161 does not apply).

**Old / new.** Old: every exact-level vertex is above. New: as above. **Rollback** if a source contour stops
reproducing exactly or #151 fails on any corpus chart.

**Open.** The 76.5° corner at `(11136,11839)` lies in the piecewise-linear level set through an exact-level
sounding on long edges; only placement can round it (#228 check site).

## 2026-12-18 — Experimental opt-in: source isobaths as curves through their original vertices (#231, author)

**Decision (author).** After looking at charted vs curved isobaths on ten windows of six charts (branch
`exp/231-curved-isobaths`, `gates/231/`), the author asked for an opt-in flag in `master`:
`--curved-source-isobaths` (`DensifyParams::curvedSourceIsobaths`, default `false`). AGENTS.md §2 gains a
matching exception. The flag is **experimental**: if an artefact appears near a source isobath in a run with
it on, rerun without it first. The flag is recorded in the output provenance (`params_hash`), and the run logs
`curved_source_isobaths (EXPERIMENTAL #231): source isobath vertices=N, added=M (+X%)` to stderr.

**Method** (`src/chart_curve.{h,cpp}`, applied in `buildSurface` before any method runs; *correction, same day:*
the hidden-isobath bench builds its thinned mesh outside `buildSurface`, so it ignored the flag until
`StripBenchOptions::curvedSourceIsobaths` was added; see the #231 smoothness entry below). Each positive-level
source isobath becomes a
centripetal Catmull–Rom curve through its original vertices (Barry & Goldman 1988; Yuksel, Schaefer & Keyser,
*Parameterization and applications of Catmull–Rom curves*, CAD 43(7), 2011). Vertices are placed by adaptive
flattening, as vector graphics flattens a curve to a flatness tolerance: a span is split at its parameter
midpoint only while the curve departs from the sub-chord by more than 2 % of the local source step (median of
the five source spans around it), at most three levels deep. **Density guard (author):** no new sub-segment is
shorter than half the local source step, so curving at most about doubles the local vertex density, and only
where the line bends. New vertices are rounded to the chart grid and carry the exact level. A span stays
straight when it is an end span of an open line, when the curve is within tolerance, within one span length of
a quay, when any new sub-segment would cross or touch another chart line (exact `orient2d`), or when a sounding
lies in the lens between the span and its curve. DEPARE boundary segments that coincide with a curved span
follow it. Level 0 (coastline) is not curved. Man-made shapes without a chart attribute are not recognized yet.

**Evidence.** Step 1 (`tools/isobath_curve_probe`, 24 charts, vertex decimation inside one chart): the curve is
closer to the dropped original vertices on 24 / 24 charts (mean ratio 0.60 at k = 2); vertex corners above 50°
fall 6 444 → 61. Product run `leadline densify <chart> <out> 1.0 50 [--curved-source-isobaths]`:

| chart | source vertices | added | invariants #151 off / on | unexcused breaks off → on | time off → on (s) |
|---|---:|---:|---|---:|---:|
| JP44MONC | 10 078 | 1 499 (+14.9 %) | 0/0 / 0/0 | 722 → 726 | 2.3 → 2.4 |
| GR4APP12 | 31 487 | 8 130 (+25.8 %) | 0/0 / 0/0 | 7 024 → 6 974 | 9.9 → 12.7 |
| AU439145 | 182 837 | 2 826 (+1.5 %) | 0/0 / 0/0 | 5 711 → 5 605 | 55.7 → 57.2 |
| NO5E1209 | 58 803 | 11 126 (+18.9 %) | 0/0 / 0/0 | 1 427 → 1 331 | 12.3 → 14.7 |
| US3EC08M | 32 810 | 7 019 (+21.4 %) | 0/0 / 0/0 | 609 → 688 | 17.9 → 18.9 |

**US3EC08M breaks, resolved (same day).** The first guess, that the x-ray loses its excuse at rounded corners,
is wrong: the x-ray builds its source-break field from the original chart in both runs. The rise is not on the
source levels (they have no unexcused breaks in either run). It is spread over the intermediate levels, mostly
mild turns of 50–70°, and 382 of the 497 breaks found only with the flag lie more than 100 m from any source
isobath. Half of all breaks move more than 200 m between the two runs. A **chord control** settles the cause: the same new
vertices placed on the straight chord instead of the curve (the flattening decides where, then the point is
put on the chord; a throw-away local patch, not committed). Unexcused breaks off / chord / curve:

| chart | off | chord control | curve | curve − chord |
|---|---:|---:|---:|---:|
| US3EC08M | 609 | 664 | 688 | +24 |
| NO5E1209 | 1 427 | 1 372 | 1 331 | −41 |
| JP44MONC | 722 | 726 | 726 | 0 |
| GR4APP12 | 7 024 | 7 099 | 6 974 | −125 |

Adding vertices that leave the geometry unchanged moves the count by −55 … +75, as much as the flag does, so
most of the US3EC08M rise (+55 of +79) is not the curve shape. Against the chord control, the curve shape is
neutral to better on three charts and +24 on US3EC08M, inside that spread. New chart-CDT edges do not explain
it either: only 8 % of the new breaks lie within 2 m of an edge that exists only with the flag, against 9 % of the kept
breaks. As expected, a new vertex changes the triangles that span to the neighbouring isobaths, so the
surface moves across the whole band between them. This sets the noise floor of the break count; #228 records it.
**Rule from this:** judge the flag against the chord control, not against the run without it.
Not measured yet: hidden-isobath sites with the flag, and the confidence field near the new vertices.

**Old / new.** Old: source isobaths are always the charted polylines. New: the same by default; curves with the
flag. **Rollback:** drop the flag if any #151 invariant fails with it, or if an artefact is traced to it.


## 2026-12-19 — #231 measurements: two instrument defects found and fixed; no verdict on the curves while insertion and relaxation are wrong (author)

**What was measured.**
- Instruments:
  - The smoothness lab, `isobath_curve_probe --smoothness` (`tools/surface_smoothness.{h,cpp}`). It measures crease angle across free TIN edges and isobath turning at 10, 25 and 50 m. Cells are paired 2 km cells; statistics are a bootstrap CI of the median and Wilcoxon.
  - The hidden-isobath bench.
- Variants: `off`; `chord` (the same new vertices placed on the straight chord, `CurveOptions::chordControl`); `curve`.
- Pipeline: canonical surface with the local relaxer, insertion budget 1 048 576 (saturated on every chart).
- Data: `data-local/r231/{smooth2,acc2,scalefix}`.

**Defect 1, the bench.** The hidden-isobath bench builds its thinned mesh outside `buildSurface`, so it ignored the flag. Fixed: `StripBenchOptions::curvedSourceIsobaths` / `curveChordControl`.

**Defect 2, the scale.**
- Every scale in insertion and relaxation was measured on the chart *after* curving: `strip_detail::medianLinkM`. Its consumers:
  - scheduler resolution target and minimum spacing;
  - spacing grid;
  - strip-relax sounding reach;
  - the QP median edge;
  - the tension density field.
- Shorter links therefore meant about 20 % more inserted points: GR4APP12 94 090 → 114 k, US3EC08M 100 905 → 120 k, NO5E1209 538 k → 597 k.
- When the flag was introduced the author required the reference length to come from the *source* isobaths. That requirement had not reached the code.
- Fix (`src/interpolate/source_spacing.{h,cpp}`):
  - `SparseChart::sourceSpacing` is frozen from the chart as charted before curving: in `buildSurface`, in the bench holdout, and in the lab.
  - All the consumers above read `scaleInput(chart, in)`.
- GR4APP12 after the fix: 89 852 points inserted with curves, against 94 090 with the flag off.

**Defect 3, the principle (author).**
- One median link per chart is wrong in itself. Vertices are dense near the shore and in the shallows and sparse in deep water.
- `SourceSpacing` keeps, per source node, the median length of its incident edges in the charted TIN. At any point it is read along the nearest source TIN edge (the k-ring spacing of GEOMORPHOLOGY_METHODS §8.3–8.4, which had no code until now).
- Opt-in `--sched-local-scale` makes the scheduler's link terms read this local spacing. Not measured yet.
- The relaxer reach, the QP and tension still read one median, now taken from the source chart.

**What the numbers say.**
- The only clean comparison is curve against chord at the same vertex count. Curve is better on `recon_br_p95` at 12 of 13 sites (p = 0.002).
- Every comparison against `off` measured the defects above, plus the insertion and relaxation stage. The author states that stage is still wrong: points go to the wrong places and the relaxation is not right (#228).
- So "curve ≈ off" and "chord worse than off" are findings about the instrument, not a verdict on the idea. A well-founded variant that does not beat off or naive means a broken stage between the idea and the metric (GEOMORPHOLOGY_METHODS §9.9). List those stages before writing a conclusion.

**Next.** #231 is re-measured only after the placement laws (#228) and the relaxer are fixed.

## 2026-12-19 — #228 Experiment 1: shape laws alone lose hidden-isobath quality; height-informed face choice is the stage to keep (opt-in research)

**What was measured.** Opt-in `--sched-placement-law` modes 1 (graded isotropic), 2 (anisotropic along isobaths,
aspect 4), 3 (Bowyer–Watson cavity overlap per #232), and diagnostic hybrids 4/5 (same point laws inside faces
selected by the #161/#204 height ordering). Equal point count (4096 GR4APP12 x-ray; 32768 GR4APP12 hidden 100 m;
16384 JP44 hidden 10 m), fixed constraint vertices, same flags/surface, P1/local-relax path. Details and tables in
`backlog/glm/228/LEDGER.md`.

**Result.** Pure shape ranking loses on hidden-isobath shape: GR4 hidden `unexc50` 2 → 11–19 and local `ref→rec`
mean 75.7 → 91–128.7 m; JP44 hidden `unexc50` 1 → 4–10, max turn 76.5 → 97.9–173.6° (anisotropic folds at the
pinned exact-level sounding `(9817,14057)`; isotropic/cavity at the #223 check corner). On the product x-ray
cavity overlap is least bad (9 227 vs 9 498 unexcused, −15 loops) but doubles near-degenerate segments (857 → 2 484)
and adds slivers<30; the win is small and near the #231 vertex-count noise floor (−55…+75). Hybrids 4/5 preserve
x-ray (9 494/9 491) and GR4 hidden `unexc50=2` (mode 5, `recon_br` 96.6 vs 93.3 m), showing the lost stage is the
ranking, not only the point position. Remaining JP44 failures are moved points on exact-level sounding plateau
faces (new 135° corners), which belongs to #232.

**Decision.** Do not promote shape-only laws or anisotropy. Candidate placement law: keep the #161/#204
height/strip-spanning priority to choose the face; choose the point inside it by the chart-derived graded shape law
(size from `min(local link/source spacing, sounding spacing)` growing by `placementGrade` to half strip width;
isotropic or cavity overlap), keeping centroids on exact-level plateau faces until #232. Default unchanged (#161).
C1 arm pending #229. New parameter fields are off-by-default; canonical surface hash moves only with the declared
parameter set (`d28a17f12a4048f5`; tension unchanged `1ca5e29abb91d0cf`).

**Old / new.** Old: centroid points, height-gain ranking. New: same by default; experimental modes opt-in only.
**Rollback:** drop the experimental modes if any #151 invariant fails or if the default hash changes.

## 2026-12-19 — #228 placement laws and #232 forced plateau: opt-in research verdict, no default change

**Measured.** All #228/#232 work stayed opt-in behind `--sched-placement-law` (modes 0–13, plus lab flags
`--sched-post-loop-height`, `--sched-slope-weight`, `--sched-slope-target-mode`, `--sched-post-loop-odt-iters`).
Reports are in `backlog/glm/228/`; the registered product default surface remains `tension` (#170/#172) and the
scheduler default remains mode 0. Equal-budget measurements on GR4APP12/JP44MONC/GR3CFQQK product x-rays and
hidden-isobath sites, plus the frozen #167 blind hold-out (12 pairs, 7 coarse charts), show:
- pure shape ranking (modes 1–3) loses hidden-isobath shape and creates near-edge slivers; centroid guard
  (mode 7) removes 87–93% of sliver growth, admissibility parity (mode 8) changes almost nothing; height guard
  (mode 9) restores GR4 hidden-100 full `unexc50` 34 but remains mixed; near-source point choice (mode 11)
  recovers most GR4 hidden-100 `recon_br` (93.54 vs mode9 95.31 vs baseline 93.37) with no aggregate win;
  skeleton (mode 6) is neutral/mildly negative; steepest-descent sampling was too sparse.
- forced exact-level plateau mode 12 (live chart-derived >50° turn trigger + angle-bisector placement at
  chart-scale `h_base`) makes JP44 hidden 10 m check true corner 74.68°→47.73°, W9 80.43°→39.78°, crop
  `maxTurn10` 42.05°, `unexc50 0`, loops 0, CLI PASS; GR4 hidden equals mode 0; on the #167 blind hold-out
  mode 0 and mode 12 both pass vs naive (`shape_geomean 0.9582/0.9583`), paired mode12/mode0 `1.0002` CI
  `[0.99998, 1.00048]` includes 1.0 (1 better / 2 worse / 4 unchanged; forced on 7/12 pairs), so no aggregate
  win. Mode 13 = modes 11+12 preserves both effects and adds nothing over their sum.
- #232 separating tests (`WRINKLE_SEPARATING.md`): **B** (bad element shape) explains most #207 x-ray wrinkles
  and DDT free-edge flips remove them at equal vertex count (unexcused GR4 9498→8950, JP44 1477→1475, GR3
  10817→10108; loops fall); **A** is local forced-vertex (one cavity vertex improves several worst sites but
  not all and can add a new worst angle); **C** slope target has no systematic effect; **D** order is not the
  cause of frozen worst angles (final-vertex rebuild gives identical triangle sets; post-loop QP changes counts
  modestly). C1 comparison waits on #229.

**Decision.** No default change and no placement-law promotion; keep mode 12 as a narrow opt-in exact-level
plateau fix and keep all other experimental modes/flags for research. Next: opt-in correction loop (DDT swaps
first, then localized forced vertex for remaining constrained thin fan) and C1 arm after #229; any future
promotion requires a new blind hold-out report and dated DECISIONS entry.

**Old / new.** Old: product default `tension`, canonical scheduler centroid mode 0. New: unchanged.
**Rollback:** drop experimental modes/flags if any #151 invariant fails, default/registered surface changes, or
a blind hold-out shows regression vs mode 0.

## 2026-12-19 — #229 C1 Clough–Tocher prototype: crease at source isobaths, exact contours, range-restricted gradients

**Decision.** Add the opt-in `clough-tocher` surface path (`c1_surface` + `c1_contour`; per
face-corner gradients with C1 free-edge sectors, tangent-zero on constrained source contours,
independent normal derivatives across them; incenter-split reduced CT; range-restricted gradient
contraction so all Bézier ordinates lie in the face corner range; analytic cubic contouring with
canonical shared-edge roots and P1 exact-level tie handling). Cited public methods: Clough–Tocher
(1965), Kosinka & Cashman (2015), Speleers (2010), and range-restricted gradients Schumaker &
Speleers (2010), CAGD 27(3):245–261. `C1Surface` constants are geometric only (barycentric
incenter weights, `1e-12` numerical tolerance, no per-chart constants). Product default remains
`--surface tension`, scheduler default remains `mode 0`; `.iso` format and P1 contouring are
untouched. Legacy centroid `cloughTocherAt` keeps its original formulas.

**Evidence.** `backlog/glm/228/C1_ARM.md`: exact source-contour tangent ≤2.8e-14 and value error
≤1.4e-7 m (floating on GR4), range overshoot ≤2.2e-10 m with zero strip-interval violations on
59 k/111 k faces, deterministic unit tests, #151 `0/0` on masked products and unit fixture. #065
free-edge folds are traced to the `geomorphDepthAt` wall/flat wrapper, not CT; C1 free-edge value
jump ≤1.2e-7 m and gradient jump ≤6e-12. The #228 arms on C1 show a different JP44 forced-corner
response: P1 mode 12/13 PASS crop (`0/42.05°`) while C1 mode 12/13 give `unexc50=5`, max
`166.87°`; GR4 hidden 30 m (forced 0) preserves the P1 ordering. C1 x-ray GR4 is +188 unexcused;
JP44 x-ray is −219 vs P1 baseline.

**Rollback.** Remove the `clough-tocher` registry entry/flag and the `c1_surface`/`c1_contour`
implementation; no default surface, scheduler law or `.iso` output changes on rollback.

## 2026-12-19 — #226: classifier v12 (F17 rA14) adopted as the research prototype after the closed rule and blind reserve

**Decision.** `tmp/landform-experiment/F17/rA14/prototype.py` (sha256 `ac56c08a...`, md5
`f188687c...`; copy `S226/production_v12_rA14.prototype.py`) replaces v11 as the research
prototype and the `tools/run_battery.py` default. No `src/` or product-default change. Research
prototype v11 (`F16/rA/prototype.py`, sha256 `9a8aaf65...`) remains the rollback.

**Rule (written before candidates, `S226/LEDGER.md` 2026-12-18 16:45; unchanged).** Training channel
IoU bay >=0.70, twin >=0.70, compound >=0.83, forked >=0.76; closed transfer fresh_bay median >=0.70
and min >=0.60, fresh twin f1/f2 >=0.65, channel reserve median >=0.65/min >=0.55, no-channel
negative controls exactly 0 cells and 0 components; fresh closed pit >=12/16, bank >=6/8, pit fp =0,
bank fp <=20, train pit >=7/8, bank >=4/4; real battery: balad and au5 channel PASS, jp54nc8j channel
EMPTY, no additional channel FAIL beyond the known gr5qqk08 plateau case, pit PASS >=4, bank PASS >=4,
no new pit/bank FAIL; source inspection passes. If adopted, the prepared real reserve
AU5HIN01/JP34NC8G/NO5D1311 is run once (regression check, not recall; any new FAIL/ERROR blocks).

**Evidence (harness `scripts/research/score_run.py` -> `battery.tsv`, row `F17_rA14`; mutation set
11/11, truth-scorer selftests OK).**

| measure | v11 baseline | rA14 |
|---|---:|---:|
| train channel IoU bay_wall / twin_estuary | 0.56 / 0.60 | **0.83 / 0.74** |
| fresh_bay median / min channel IoU | 0.55 / 0.50 | **0.83 / 0.75** |
| fresh twin f1 / f2 channel IoU | 0.59 / 0.53 | **0.71 / 0.74** |
| closed channel reserve median / min | 0.57 / 0.48 | **0.74 / 0.59** |
| no-channel negatives total channel FP cells | 1677 | **0** |
| fresh closed pit / bank / bank fp | 12/16, 6/8, 20 | 12/16, 6/8, 20 |
| real battery channel verdicts | balad/au5 PASS, jp54 EMPTY, gr5 FAIL | balad/au5 PASS, jp54 EMPTY, **gr5 INSUFFICIENT**, no channel FAIL |
| real pit PASS / bank PASS | 3-4 / 4 | **5 / 4**, no pit/bank FAIL |

rA14 is rA10 plus two narrow changes (`outer_ring_closure` on `ich_pit` with ring+prominence and an
axis-end probe only for PCA aspect >= 8 while `pit_ver` keeps `axis_end=False`, and weak-section
acceptance requiring `ctx_ok` plus positive component profile median or resolution-scale
corridor-shaped component corroboration with `diam >= 2*s_snd`). Rejected F17 attempts rA5-rA13 are
recorded in `S226/LEDGER.md`: rA12/rA9 regressions are not adopted; rA11/rA12/rA13 resolved the two
closed blockers piecewise and rA14 closed the final fresh-pit recall regression without moving any
other closed row. rA10 was the base for the final lineage.

**Final blind reserve.** AU5HIN01, JP34NC8G, NO5D1311 (journal row in `BLIND_ACCESS.md` before
access; now spent): v11 and rA14 battery v1.2.1 outputs are identical except the header classifier
path. AU5HIN01 channel/pit EMPTY, bank PASS (6412 c); JP34NC8G channel EMPTY, pit PASS (755 c),
bank PASS* (1547 c); NO5D1311 all EMPTY. No new rA14 FAIL and no ERROR. All three channel classes are
EMPTY, so the reserve proves no regression, not real-chart channel recall.

**Independent critic rA14.** `F17/critic_rA14/CRITIC_REPORT.md`, verdict REJECT, no leakage found.
Adjudication (`S226/LEDGER.md`): the open gr5 1643 -> 43 mask is the previously adjudicated
one-sided plateau screen false pass (independent battery moves v11 FAIL -> rA14 INSUFFICIENT); au5
pit 0 -> 748 is PASS on the independent battery where v11 was EMPTY. Remaining critic findings are
real limits/open defects: coarse-dx/narrow/low-relief profile witness ceiling, context/pit-closure
entanglement (bay_wall 374 pit FP with gate off; twin pit IoU drop; au5 pit from bridge context),
pit_ver edge-cut trench/apron-terrace unit cases and aspect-8 orientation/dx dependence, and
`score_real.py` circular/unfailable bank/wall/channel-form parts. These bound the transfer claim and
are filed in `STATUS.md` and ticket #234; the fairway/DRGARE real-chart check is #233.

**Rollback.** Point the `tools/run_battery.py --classifier` default back to
`tmp/landform-experiment/F16/rA/prototype.py` (v11, sha256 `9a8aaf65...`) if a closed regression or
a measured false-channel claim appears; product default remains `tension` (#161).

## 2026-12-19 — #227: a normal is bounded by the secant of the strip it acts in; an empty closed ring is a plateau (both opt-in)

**Decision.** Two opt-in controls implement the first normal rules of the 2026-12-18 direction
(`docs/GEOMORPH_PRINCIPLES.md` P13, P14; P15 stays lab-only for #229).
`--tension-corridor-cap` and `--sched-slope-corridor-cap` cap the slope a contour vertex sends into a
strip at 3× that strip's secant. `--tension-empty-pocket-flat` reads a closed isobath with nothing inside
as a plateau at its level instead of continuing the exterior derivative. The product default is unchanged
(#161): the tension path measured near-neutral (+1.7 % / −1.9 % on two frozen hidden-isobath sites, with
answer) and the QP cap has one smoke run on one chart.

**Public source.** Fritsch & Carlson 1980, *Monotone piecewise cubic interpolation*, SIAM J. Numer.
Anal. 17(2):238–246 (sufficient monotone region [0, 3Δ]²); IHO S-4 for the chart reading of an empty ring.

**Why.** Cross-strip Hermite census on tune charts: with max-edge evidence 6.5 % (harmonic mean) and
29–52 % (steeper side) of vertex-strips leave the strip on GR4APP12 and JP34NC8G; the cap restores 0 %.
Evidence in `backlog/glm/227/REPORT.md`; remaining measurement in #235. The pair JP44MONC → JP54MONC
(a `corpus/holdout.txt` row) has been measured with these flags and cannot serve as their blind judge.

**Rollback.** Flags off; no default changes.

## 2026-12-20 — #233: fairway/DRGARE tune split; rA2 partial channel candidate not promoted

**Decision.** The 24 allowed `data/enc/crossband` cells were re-measured for FAIRWY/DRGARE depth
steps; the written split (`S226/session3/tune_split.json`) is 39 tune (36 DRGARE + 3 FAIRWY) and
51 do-not-label of 90 area features. The research channel candidate rA2
(`tmp/landform-experiment/F18/rA/prototype.py`, sha256 `b1d2241c...`) is **not promoted**: v12
(`F17/rA14/prototype.py`, sha256 `ac56c08a...`) remains the research prototype and `tools/run_battery.py`
default; the product default `tension` and `src/` are unchanged. No product default change from #233.

**Rule (written before candidates).** DRGARE tune: elongation >=3, n>=5, median(DRVAL1 - mean flank
sounding) > 0 and frac(centre deeper than both flanks) >= 0.5 at 200 m. Bare FAIRWY tune: same
sounding step criterion; FAIRWY containers with >=50% stations in DRGARE are scored by their nested
DRGARE labels. The 9 exported tune charts cover 34 features; AU439145 (4 DRGARE) and NO3B1208
(1 FAIRWY) were not exported (`regions_bench` did not finish in 21 min on AU439145's 240k contour
segments). Candidate acceptance: open regression bar + closed F17 rule and mutation set 11/11 intact;
tune pooled recall >=0.60, median feature recall >=0.50, every tune chart nonzero, `ru5ntl01` 1698
recall >=0.50 with precision >=0.10, `us5balad` recall 1.00, no-label DRGARE cells <= baseline 200.

**Evidence (open tune set 9 charts; harness `S233_rA2`; `F18/rA/tune/runs/rA2_tune.txt`).**
- v12 baseline: pooled recall 0.21, precision 0.38, IoU 0.15; `us5balad` 1.00/0.46; `ru5ntl01`
  0.11/0.07 (`Korabel'nyy` 1698 recall 0.00); six charts zero overlap.
- rA1 (rejected): chart exact-depth DEPARE (DRGARE `zmin == zmax`) acceptance with zero-spread
  degeneracy and a dense-sounding envelope; open `score_real.py` `jp54` 95,981 cells, `gr5` 20,485
  FAIL; closed F17 real floor FAIL; critic REJECT (copies same chart polygon as truth, no P-ch2,
  envelope flood).
- rA2: envelope removed; exact-depth DEPARE acceptance requires elongation >=2, non-degenerate ring
  spread (>1% `z_rng`), scale-relative flank step (>2% `z_rng` and >25% spread), 8-sector both-flank
  opposing test and skeleton proximity <=2.8*max(s_snd,2dx); when no exact DEPARE is accepted on a
  `real_enc` chart, local sparse-chart corridor components `wet & df_ch>0 & p1_chord_dev<1 &
  parallel_deg>45` kept only if `corridor_ok` and `flank_score>=0.5`. Result: pooled recall 0.40
  (7,719/19,079), precision 0.53, IoU 0.35; median feature recall ~1.0; 31/34 features nonzero;
  `ru5ntl01` 1698 0.56 recall / 0.23 precision, 1697 0.74; `au5cpt01 139` and `jp54monc 220`
  rejected honestly (step ratios 0.07/0.15 inside the no-label reject zone 0.16-0.17); no-label
  DRGARE predicted cells 200 unchanged (au5has01 394/395 baseline only). `jp54monc` zero; pooled
  target 0.60 not met.
- Open regression: `score_real.py` diff vs rA14 only `au5` channel 1,240 -> 1,291 (tune DRGARE
  396/397 added, PASS); `jp54` EMPTY-OK 0, `gr5` 43 INSUFFICIENT, `gr5v6` 78 PASS, `balad` 8,496
  PASS; bank/pit/wall identical; synthetic 38/44 byte-identical; controls 40 PASS; mutation 11/11.
- Closed F17 rule (`S233_rA2`): all four classes PASS, battery rows identical to `F17_rA14`.
- Independent critic rA2 (`F18/critic_r2/CRITIC_REPORT_rA2.md`): ACCEPT_PARTIAL, no leakage,
  reproduces the claims. Limits: exact-DEPARE acceptance corroborates record-vs-flank + shape with
  no interior TIN anomaly check (fabricated exact DEPARE on silent terrain accepted); gated-copy
  recalls on 4 charts measure the accept decision (only `ru5ntl01` is terrain discovery); sector/step
  tests are not independently binding on the open set; local corridor rule n=1 positive with ad-hoc
  `not dep_ch.any()` coupling; P-ch3 dep_ch/corridor unioned after `channel_repair`; `real_enc`
  threshold near jp54 export coverage.

**Public source.** IHO S-57 (FAIRWY, DRGARE with DRVAL1/DRVAL2) and S-101 (Fairway/FairwaySystem,
DredgedArea); `tmp/fairway-study/REPORT.md`; project `DECISIONS.md` 2026-12-19 (#226 v12) and
`docs/GEOMORPH_PRINCIPLES.md` channel P-ch1..P-ch4. Chart exact-depth DEPARE is the sparse-chart
encoding of S-57 DRGARE (`tools/enc_to_chart.py`).

**Rollback / next.** No default to roll back. If exact-DEPARE acceptance is proposed for adoption,
first add an interior-anomaly or sounding-station flank test and run it on a new closed reserve;
sounding-station flank evidence is the next check for `au5cpt01 139` and `jp54monc 220`.

## 2026-12-20 — #233 follow-up: corridor-valid split correction, sounding-station rA4 candidate (not promoted)

**Decision.** The #233 tune split was corrected before the rA3 candidate: AU5CPT01 DRGARE 139 is a
wide irregular dredged area/basin (area 1.06-1.08 km^2, raster PCA axial ratio 1.83, `corridor_ok`
False, width profile 2.06/0.55), not a P-ch1 corridor, so it is **do-not-label** under the ticket's
berth/basin exclusion. Corrected split: 38 tune globally (35 DRGARE + 3 FAIRWY), 52 do-not-label;
on the 9 exported tune charts 33 tune features / 8,441 cells (original 39/51 and 34/19,079 remain
reported unchanged). The rA4 candidate (`F18/rA/prototype.py` = `prototype_233_rA4_final.py`,
sha256 `569c53577b7763b43129cbb1319326e580fa694085884a2d373ab770134c1128`) is **not promoted**:
v12 (`F17/rA14/prototype.py`, sha256 `ac56c08a...`) remains the research prototype and
`tools/run_battery.py` default; product default `tension` and `src/` unchanged.

**Change.** rA3 adds a chart-sounding flank-station route to exact-depth DEPARE acceptance
(`_sounding_flank_route`): for corridor-shaped polygons only (`corridor_ok` on bbox), chart
soundings are sampled by IDW k=4 at perpendicular flank stations of the medial-axis spine, offset
3.75*measured half-width with R=max(2*half-width,dx); requires >=5 pairs, non-degenerate flank spread
>1% `z_rng`, frac(center maintained depth deeper than BOTH flanks) >=0.5, median gap >1% `z_rng` and
>20% spread. rA4 filters non-finite sounding coordinates/depths before IDW (unknown -> refuse;
standing `ctrl_nan_flank_flat_field` PASS), aligns the docstring with the code and removes dead
`s_snd`; no thresholds retuned, behavior identical on the 9 charts.

**Evidence (open data; `S233_rA4`; `F18/rA/RESULTS.md`, `rA4_sensitivity.txt`).**
- Original-split 9-chart tune: pooled recall 0.43 (8,209/19,079), precision 0.55, IoU 0.32,
  no-label DRGARE 200 (baseline au5has01 394/395 only; 139 zero). Corrected corridor split
  (33 features / 8,441 cells): recall 0.97, precision 0.55, IoU 0.54, per-feature median recall
  1.00, every tune chart nonzero; `jp54monc` DRGARE 220 490/490 via sounding route (nSt 50, frac
  0.92, gap/z 0.021, spread/z 0.07); `us5balad` 1.00; `ru5ntl01` FAIRWY 1698 0.56 recall / 0.23
  precision (v12 0.00/0.07), 1697 0.74. Route census of the 8,209 overlap cells: gated-copy 3,984,
  baseline-path 3,918, discovered 307 (ru5ntl01 only).
- Controls: flat-TIN exact DEPARE, flat sounding field, one-flank-deeper and NaN-flank fakes all
  accepted=0; all 17 no-label DRGARE acc=0 (139 rejected by shape/corridor). Open regression:
  synthetic 38/44 byte-identical to rA14; `diag_f17` controls 40 PASS; `score_real.py` diff vs rA14
  only au5 channel 1,240 -> 1,291 tune cells (PASS); `jp54` EMPTY-OK 0, `gr5` 43 INSUFFICIENT,
  `gr5v6` 78 PASS, `balad` 8,496 PASS; bank/pit/wall identical; mutation set 11/11; closed F17 rule
  `S233_rA4` PASS with battery rows identical to `F17_rA14`.
- Extended check: NO3B1208 exported (FAIRWY 345, 11,443 cells at dx 60); rA4 gives 388 channel
  cells / 379 overlap (precision 0.977, recall 0.033, same as v12/rA2). Adding it to the corrected
  split lowers pooled corrected recall to ~0.43. AU439145 export did not finish (>40 min on 240k
  contour segments).
- Critic rA3/rA4 (`F18/critic_r3/CRITIC_REPORT_rA3.md`): ACCEPT_PARTIAL, no leakage, exact
  reproduction; must not replace v12. Limits: exact-DEPARE route is flank-corroborated record
  adoption with no interior TIN anomaly check (fabricated exact DEPARE on silent terrain accepted);
  corrected PASS is 9-chart manifest-scoped; `corridor_ok` gates both label eligibility and route
  acceptance (partly definitional); sounding route has one positive with offset window 3.0-4.5
  half-widths calibrated on it, rejects at R<1.0*hw and at dx=60 (half-width quantizes to 120 m,
  gap/spread fails); P-ch3 exact DEPARE/local corridor are unioned after `channel_repair`;
  ring=2dx; `real_enc` coverage threshold is window-dependent.

**Public source.** IHO S-57 FAIRWY/DRGARE (`DRVAL1`/`DRVAL2`) and S-101 Fairway/DredgedArea;
`tmp/fairway-study/REPORT.md`; project `DECISIONS.md` 2026-12-19 (#226 v12), 2026-12-20 (#233 rA2);
`docs/GEOMORPH_PRINCIPLES.md` P-ch1..P-ch4. Chart exact-depth DEPARE is the sparse-chart encoding
of S-57 DRGARE (`tools/enc_to_chart.py`).

**Rollback / next.** No default to roll back. Before any adoption of the exact-DEPARE route, add an
interior/depth-attribute validation or polygon-derived half-width metric that survives dx=60, and
test on a fresh closed reserve; the local sparse-chart corridor rule needs a second positive sparse
chart beyond `ru5ntl01`. The two raw 2026-12-20 entries remain above as session history; this entry
records the final rA4 state.

## 2026-12-20 — #233 rA5: NO3B1208 corridor transfer and grid-invariant sounding scale; promoted research prototype v13

**Decision.** rA5 (`tmp/landform-experiment/F18/rA/prototype.py` = `prototype_233_rA5_final.py`,
sha256 `6986f20cfc9d5d2c161713ecdf07d675449b09076fc397ff60932a6060f5e9ee`; copy
`S226/production_v13_rA5.prototype.py`) becomes the working research prototype **v13** and the
`tools/run_battery.py` default. v12 (`F17/rA14/prototype.py`, sha256 `ac56c08a...`) remains
rollback and previous baseline. Product default `tension` and `src/` are unchanged; no transfer
claim is made beyond the 10-chart tune manifest and the closed F17 rule.

**Change (chart-data-relative).**
1. Generic local sparse-chart corridor route (when `real_enc` and `not dep_ch.any()`, on coarse
   charts `s_snd >= 10*dx`): connected components of `wet & df_ch>=1`, size >=1% grid,
   `corridor_ok` and `flank_score >= 0.85`; keeps ru5ntl01's existing trace route. On NO3B1208
   keeps the 28,923-cell component (flank 0.91, truth 10,699/11,443, recall 0.935, precision
   0.370) and rejects its 4,740-cell sibling (0.82). All 5 open non-tune charts keep 0 new cells.
2. Sounding-station flank route now uses `_vector_half_width(segs)` from chart DEPARE vector
   geometry (shoelace area / (2*major-axis length)) instead of raster EDT half-width: JP54MONC
   220 vec_hw 96.3 m, offset 3.75*vec_hw = R max(2*vec_hw,dx), accepted at dx 20/40/60
   (nSt 50/50/28, frac 0.96/0.96/1.00, gap/z 0.022); all no-label JP44 features reject at all
   three dx; fake controls (flat TIN, flat sounding, one-flank-deeper, NaN) accepted=0.

**Evidence (harness `S233_rA5`; `F18/rA/RESULTS.md`, `rA5_diag.txt`).**
- Tune 10-chart CORRECTED corridor split: n_ch 43,981, tune 19,884, inter 18,908, precision
  0.43, recall 0.95, IoU 0.42, median feature recall 1.00; original 10-chart precision 0.43 /
  recall 0.62 / IoU 0.34; original 9-chart tables unchanged (POOLED 15,058/19,079/8,209
  0.55/0.43/0.32; CORRECTED 15,058/8,441/8,209 0.55/0.97/0.54); no-label DRGARE 200 total,
  zero inside 139; every tune chart nonzero.
- Discovery census (corrected 10-chart intersection 18,908): gated-copy 3,984 + baseline-path
  3,918 (us5balad) + TIN-ring discovered 307 (ru5ntl01) + generic-envelope discovered 10,699
  (NO3B1208 at precision 0.37); non-gated discovery 58%, with coarse-envelope precision 0.37.
- Open regression: synthetic 38/44 byte-identical to rA14; `diag_f17` controls 40 PASS / 0 FAIL;
  `score_real.py` diff vs rA14 only au5 channel 1,240 -> 1,291 tune DRGARE cells (PASS), jp54
  EMPTY-OK 0, gr5 43 INSUFFICIENT, gr5v6 78 PASS, balad 8,496 PASS; bank/pit/wall identical;
  mutation set 11/11. Closed F17 rule `S233_rA5` PASS, battery rows equal `F17_rA14`.
- Independent critic rA5 (`F18/critic_r5/CRITIC_REPORT_rA5.md`): ACCEPT_PARTIAL, reproduces all
  claimed numbers from a copy, no leakage, open bar byte-exact, dx60 sounding failure closed
  honestly with vector scale; recommends replacing v12 as working research prototype. Preconditions
  fixed/recorded in `F18/rA/RESULTS.md` and `S226/session3/LEDGER.md`: generic route coupling
  dependency stated with counterfactual (us5balae 28,795-cell blob corridor_ok/flank 0.880 passes
  but blocked only by `not dep_ch.any()`; adding its ~26.4k extra cells drops 10-chart corrected
  precision to ~0.27-0.29; au5has01 9,669-cell blob flank 0.928 blocked only by `s_snd/dx 4.5<10`);
  flank threshold 0.85 sits between kept 0.912 and rejected 0.820 (margin +0.06/-0.03); generic
  envelope untrimmed (P-ch3), `df_ch>=1.0 m` absolute floor, generic dx untested beyond 60;
  sounding route n=1 positive with inherited 3.75*vec constant (accept window 2.5-4.0, near upper
  edge); manifest/tune_eval path resolution fixed to scratch-relative local paths; mutation
  artifact and orchestrator tune/closed outputs saved.

**Public source.** IHO S-57 FAIRWY/DRGARE; S-101 Fairway/DredgedArea; `tmp/fairway-study/REPORT.md`;
project `DECISIONS.md` 2026-12-19 (#226 v12) and 2026-12-20 earlier #233 entries;
`docs/GEOMORPH_PRINCIPLES.md` P-ch1..P-ch4.

**Rollback.** Restore `tools/run_battery.py --classifier` default to
`tmp/landform-experiment/F17/rA14/prototype.py` (v12, sha `ac56c08a...`) and treat
`F18/rA/prototype.py` as non-default candidate; product default remains `tension` (#161).

## 2026-12-20 — #233 rA6: fast exact wall path, decoupled local corridors, full 11-chart tune; promoted research prototype v14

**Decision.** rA6 (`tmp/landform-experiment/F18/rA/prototype.py` =
`prototype_233_rA6_final.py`, sha256
`ec6764e77a862b3fe8af22eee292948292bcff4170424c151f01124eccca271b`; copy
`S226/production_v14_rA6.prototype.py`) becomes the working research prototype **v14**;
`tools/run_battery.py` default already points to `F18/rA/prototype.py`. v13 (`6986f20c...`) and
v12 (`ac56c08a...`) remain rollback chain. Product default `tension` and `src/` unchanged; no
transfer claim beyond the 11-chart tune manifest and closed F17 rule.

**Changes.**
1. Exact fast wall distance: `_precomputed_dw_ok` validates a precomputed `d_wall` on 24 spread
   + 24 nearest wet cells against chart-wall segment distance; raw TSV `d_wall` differs on all
   16 real charts (max diff 3.2e2-5.4e3 m) so it is rejected; fallback
   `_fast_dist_to_segments(R=6h)` clips to local segment windows and is exact for all values
   used by wall thresholds (2.5/4/6h); cropped EDT in `edt`/`width_profile` is exact. Audit:
   `fastDiff=0`, `maskEq=1` on full-grid 6 charts + 26 sampled chart/synth checks; AU439145
   classify 17 s vs ~640 s, 11-chart `tune_eval` 43 s.
2. Local corridor routes run for all `real_enc` charts (removed `not dep_ch.any()`): trace
   route `s_snd<10*dx`, size >= max(30, 0.001*ncell), `corridor_ok`, `flank_score>=0.5`; generic
   route `s_snd>=10*dx`, size 0.01-0.30*ncell, `corridor_ok`, `flank_score>=0.85`. Kept only
   ru5ntl01 trace 485 cells (truth 247) and NO3B1208 generic 28,923 cells (truth 10,699); open
   charts kept 0; us5balae 28,795 blob (frac .332 >.30), au5has01 9,669 blob (fine-regime gate),
   AU439145 133,021 blob (.411) rejected.
3. AU439145 DRGARE 2281 recovered via sounding route: `_vector_aspect` vector length/width >=15
   alternate shape gate for very elongated curved corridors (2281 aspect 33; 2088 passes shape
   but fails frac .08/gap -0.112; 2285/2610 reject), and removed global `gap>0.2*spread` while
   keeping nondegenerate spread >1% `z_rng`, frac both flanks >=0.5, median gap >1% `z_rng`,
   >=5 pairs. Placement: nSt 46, frac 0.65, gap/z 0.083, spread/z 0.701; recall 15,497/15,497.

**Evidence (harness `S233_rA6`; `F18/rA/RESULTS.md`, `rA6_diag.txt`).**
- Full 11-chart CORRECTED corridor split: n_ch 68,968, tune 35,590, inter 34,614, precision
  0.50, recall 0.97, IoU 0.49; original 11-chart precision 0.50 / recall 0.75 / IoU 0.43;
  10-chart and 9-chart tables unchanged; no-label DRGARE 827 baseline (627 AU439145 + 200
  au5has01; 139 zero, 2088/2285/2610 exact route acc0); every tune chart nonzero; NO3B1208
  0.93/0.37; us5balad 1.00; ru5ntl 1698 0.56/precision 0.23; jp54monc 220 490/490.
- Open regression: synthetic 38/44 byte-identical to rA14; `diag_f17` controls 40 PASS;
  `score_real` diff vs rA14 only au5 channel 1,240 -> 1,291 tune cells; jp54 EMPTY 0, gr5 43
  INSUFFICIENT, gr5v6 78 PASS, balad 8,496 PASS; bank/pit/wall identical; mutation 11/11.
  Closed F17 `S233_rA6` PASS, battery rows equal `F17_rA14`.
- Critic rA6 (`F18/critic_r6/CRITIC_REPORT_rA6.md`): ACCEPT_PARTIAL, reproduces all claims,
  full-grid wall equivalence exact, no leakage, recommends replacing v13 as working research
  prototype. Preconditions recorded in RESULTS/session3: 0.30*ncell size cap is window-bound
  (us5balae false blob re-segments keepable at +6% window pad; no3b positive lost at -13% area);
  gap>0.2*spread removal is load-bearing for 2281 and admits a synthetic zigzag; aspect>=15 is
  not a wide-shape guard (us5balae no-labels aspects 28.8-49.7 pass shape and reject on
  few_stations/frac; au5has01 9,669 blob rejected by fine regime s_snd/dx 4.5<10 not cap);
  `_precomputed_dw_ok` samples 24 spread + 24 nearest wet cells only (dry garbage accepted but
  all current `dw` consumers are wet-gated; latent interface risk); fresh mutation/orch/closed
  artifacts saved (`mutation_rA6.txt`, `tune/runs/orch_rA6_tune.txt`, `closed_F17_S233_rA6.txt`).
- Carried limits: exact-DEPARE adoption is flank-corroborated record adoption with no interior
  TIN anomaly check; P-ch3 union-after-repair; TIN ring 2*dx; flank .85 and regime 10*dx
  single-chart calibrated; absolute `df_ch>=1.0 m`; sounding offset n=1 positive with 3.75*vec
  near upper edge of 2.5-4.0 window; generic-route dx untested beyond 60; corrected split
  manifest-scoped (11 charts); no new blind reserve.

**Public source.** IHO S-57 FAIRWY/DRGARE; S-101 Fairway/DredgedArea; `tmp/fairway-study/REPORT.md`;
project `DECISIONS.md` 2026-12-19 (#226 v12) and earlier 2026-12-20 #233 entries;
`docs/GEOMORPH_PRINCIPLES.md` P-ch1..P-ch4; Euclidean distance transform Felzenszwalb &
Huttenlocher 2012 (existing project EDT).

**Rollback.** Restore `tools/run_battery.py --classifier` default to
`tmp/landform-experiment/F18/rA/prototype_233_rA5_final.py` (v13, sha `6986f20c...`) or
`F17/rA14/prototype.py` (v12, sha `ac56c08a...`) and treat rA6 as non-default candidate;
product default remains `tension` (#161).


## 2026-12-20 — #233 retraction: DRGARE/FAIRWY are control truth only; exact-DEPARE channel route invalid

Author correction: DRGARE/FAIRWY objects are evaluation/control truth only at this stage.
Channel detection must use depths and isobaths only; using DRGARE/FAIRWY geometry or
maintained-depth records as channel candidates is excluded.

The rA2–rA6 route (`exact_depare_channel`) and the v13/v14 promotion entries above
violated this rule: it parsed chart DEPARE records with `zmin == zmax` (DRGARE polygons
written by `tools/enc_to_chart.py`) as channel candidates and, after shape/depth/skeleton
gates, copied the rasterized polygon into the channel output. The reported 11-chart
CORRECTED tune result (precision 0.50, recall 0.97, IoU 0.49) came mostly from that copy:
all 15,706 AU439145 tune cells, all tune cells on AU5CPT01/GR5QQK01/JP44MONC/JP54MONC/
US5BALAE/US5BALAF, and part of US5BALAD ties; the old base TIN detector also contributed
unsupported blobs outside targets (9,281 extra cells on AU439145, the visible red spots).
This is not a valid channel-detection result under the control-only rule.

Correction applied: the exact-DEPARE route is removed from `F18/rA/prototype.py`; the
invalid v14 snapshot is kept only as `prototype_v14_with_exact_depare.py` /
`prototype_233_rA6_final.py`; `tools/run_battery.py` default is restored to v12
(`F17/rA14/prototype.py`), which has no exact-DEPARE channel route. Terrain-only re-run
with the route disabled (`tune_eval.py --classifier prototype.py --tag
terrain_only_no_depare`): 11-chart CORRECTED n_ch 50,611, tune 35,590, inter 16,257,
precision 0.32, recall 0.46, IoU 0.23; 8 of 11 charts are zero or near zero (AU439145
0.08, AU5HAS01 0, AU5CPT01/GR5QQK01/JP44MONC/JP54MONC/US5BALAE/US5BALAF 0); only
US5BALAD 1.00 (precision 0.46), NO3B1208 0.93 (0.37) and RU5NTL01 0.59 (0.23) carry
recall. Rebuilding channel detection strictly from depths and isobaths is the next task;
product default `tension` and `src/` remain unchanged. No promotion or default claim for
v13/v14.

## 2026-12-20 — #236: axis-first terrain-only channel prototype; measured limits; not promoted

**Decision.** The axis-first research prototype `tmp/landform-experiment/F20/axis_prototype.py`
(sha256 `a44dbe90c45d93cd27d87d71b1a54ae9bc2027ab11e39bbcb721faf2cec82128`; method/version
record `F20/RESULTS.md`, session ledger `backlog/glm/236/LEDGER.md`) is kept as a lab candidate
and is **not promoted**. v12 (`tmp/landform-experiment/F17/rA14/prototype.py`, sha256
`ac56c08a...`) remains the research prototype and `tools/run_battery.py` default; product default
`tension`, `src/` and the F17 closed rule are unchanged. No product-default change from #236.

**Method and written rule.** Rule/targets were fixed in `backlog/glm/236/LEDGER.md` before the
executor (bb child `thr_qfns5m3a2g`, open scratch `F20`, charts sanitized to META/CONTOUR/SOUNDING,
`d_wall`/`d_land` removed from the `feat` interface) produced the candidate. It uses only
`z_p1` and grid geometry: Gaussian scale-space Hessian depth-ridge response (scales
`sigma = k*dx`, line factor for elongated ridges) + non-max suppression -> graph-diameter path
decomposition into ordered axes -> half-depth flank-crossing width (growth capped `1.15 * w0`) ->
bank-crossing recentre -> raw-`z_p1` section evidence `margin_m = center_z - max(left_z, right_z)`
with statuses `supported/weak/absent/insufficient` -> depth-range gate `p50 + 0.55*(p95-p50)` and
longitudinal hump gate `hump <= 0.50*median(relief)` -> cells only in rectangular strips around
supported runs, clipped to the supported-axis corridor with zero axisless components. All
thresholds are in data units; no chart/rcid/scene literals, no control-mask, DEPARE, WALL, LAND,
`d_wall` or `d_land` input (source audit: stdlib + numpy only, no file I/O).

**Evidence (orchestrator `S236/axis_score.py`, independent of executor self-report; control masks
masked to finite cells).** AU439145 (tune union 15,706 cells): 10 axes, 17,646 cells, intersection
5,157, precision **0.29**, recall **0.33**, IoU **0.18** (written 0.35/0.35/0.20 target missed;
precision hard floor 0.25 met); 2281 5,142/15,497, 1606 15/71, 692/693 0; no-label DRGARE 599/4,481;
15 s. Independent raw-depth profile along emitted axes: 83.2% of axis length inside the control is
supported at the emitted width (5,534/6,648 m; median margin +2.54 m), supported outside 11,244 m
vs unsupported outside 6,518 m; control chord centre offset median 125 m, width ratio median 1.05
(p10 0.61, p90 2.50); validation errors/stray cells/axisless components/over-unsupported-axis cells
all 0. Control-centerline diagnostic (raw `z_p1`): only 0.40 of DRGARE 2281 centreline is
depth-supported at its own width (y 60-65 km 0.82; middle y 65.5-69.1 km 0.13, 8/181 rows any
support; y 70-75 km 0.28); small 692/693/1606 0.00/0.00/0.05. Full 11-chart tune: 62,620 cells,
intersection 14,936, P 0.24 / R 0.32 / IoU 0.16; corrected corridor split (35,590 cells) P 0.24 /
R 0.42 / IoU 0.18; no-label DRGARE predicted 2,005/9,953 (target <=827 missed; au5has01 1,101,
AU439145 599, us5balae 305); stray/axisless/over-unsupported 0 on every chart; only AU439145,
NO3B1208 (0.55/0.42), US5BALAD (0.68/0.94) and US5BALAE (0.14/0.51) carry overlap.
Open synthetic controls (straight/rot30/bend/branch/dx20-wide) pass: axis coverage 0.97-1.00,
mean centre distance 0.9-7.9 m, width ratio 0.93-1.01, mask IoU 0.77-0.94; basin/flat 0 axes and
0 cells. Independent closed synthetic controls (orchestrator-only, unseen by executor): first pass
found a closed smooth basin false axis (1 axis, 2,747 cells) while bend/branch/rot45 and flat
passed; the executor reproduced broad-basin false axes on open constructed controls and added the
hump gate; frozen closed set then passes all 5 (basin/flat 0/0; channels bend IoU 0.80, branch
0.78, rot45 0.80). Scorer mutation set on closed controls catches shifted axis, quarter-width,
stray/axisless blob and basin false axis (0 failures; `S236/test_axis_score.log`).

**Independent critic and limits.** Critic report
`tmp/landform-experiment/S236/critic_reports/CRITIC_REPORT_rA.md` (separate bb child
`thr_c89uh87526`, `qwen3.8-flash`; no leakage; all open numbers reproduced): **ACCEPT_PARTIAL**.
Findings kept attached to the candidate: the 83% support metric is width-relative and uses the
same profile offsets as the candidate evidence (candidate/scorer margin correlation 0.998; fixed
±60-100 m flanks reduce AU support to 0.07; 6/10 AU axes saturate at the 556.6 m width cap), so it
is scorer-formula consistency at the emitted width, not independent proof of a dredged channel;
closed flat-bottomed pits (`rx 800/ry 250 m`, gentle rim -> 1 axis, 1,010 cells) and chains of
four round pits (-> 1 axis, 1,481 cells) still emit false axes because the hump gate assumes a
longitudinal maximum; a 60 m all-NaN strip across a channel is crossed silently (no `insufficient`
status; profile group medians need a minimum finite-sample/continuity rule); wide asymmetric
sections centre at a depth ridge (median offset 125 m vs control chord); width is censored at the
max scale and small/shallow cuts below the scale/gate floor are missed; au5has01 short nuisance
ridges drive the no-label miss. Main answer: terrain-only axes are stable on synthetic channels
and on part of AU439145, but at this scale they do not separate maintained DRGARE/FAIRWY channels
from natural channels/extensions; the middle AU439145 stretch y 65.5-69.1 km remains unsupported.

**Public source.** IHO S-32 channel/thalweg vocabulary and S-4/S-57 depth-area context;
scale-space Hessian ridge detection, Lindeberg 1998 (*Feature detection with automatic scale
selection*, IJCV 30(2):79-116) and Steger 1998 (*An unbiased detector of curvilinear structures*,
IEEE TPAMI 20(2):113-125); project `docs/GEOMORPH_PRINCIPLES.md` P-ch1-P-ch4; `backlog/glm/236/LEDGER.md`.

**Rollback / next.** No default to roll back (v12 and product defaults untouched). Remove or ignore
`F20/axis_prototype.py` to abandon the candidate. Next checks before any promotion attempt: add
closedness/rim gate for flat-bottom pits and pit-chain split on unsupported inter-pit valleys;
minimum finite samples and contiguous window per profile group (no silent gap crossing, plus NaN
band control); report fixed-offset support alongside width-relative support and censored-width
status; add the critic's flat-pit, pit-chain and NaN-band synthetics to the control battery;
separate maintained-dredged evidence from natural-channel geometry is outside this terrain-only
prototype.

---

## 2026-12-21 — #238: internal analysis grid allowed for channel-axis detection (author)

**Decision.** Author choice (2026-12-21) between porting the #237 rI3 axis detector as is (raster
analysis on TIN P1 samples) and a new TIN-native detector: port as is. AGENTS.md rule 2 gets a narrow
exception: the detector may sample the TIN P1 depth onto an internal grid to find axes. The grid is
never output; depths, vertices and isobaths stay TIN-only. Only axes leave the detector: polylines
with width and per-section source evidence (sounding or isobath bracket at the CATZOC A1 bar).
Performance budget: a whole chart, isobaths and axes included, in at most 5 s (#238).

**Why.** rI3 is the measured detector. A TIN-native rewrite would need a new quality campaign. The
rule protects charted depths and isobaths from resampling, and the analysis grid does not touch them.

**Public source.** Lindeberg (1998), *Edge detection and ridge detection with automatic scale
selection*, IJCV 30(2):117-156 (scale-space ridge/valley detection on a sampled field); Wood (1996),
morphometric feature extraction from DEMs (PhD thesis, Leicester); IHO S-57 Ed. 3.1 Appendix A
`M_QUAL.CATZOC` (A1 vertical accuracy 0.5 m + 1 % d). No new method beyond #236/#237.

**Rollback condition.** If a gate shows a depth, vertex or isobath taken from the analysis grid, the
exception is void and the detector is removed from the default path.

## 2026-12-23 — Expected thalweg is a distinct geometry-only object; landform track reopened (author)

**Decision.** The author's target term **expected thalweg / geometry-expected channel axis** means a
centreline inferred from water-body or terrain shape — embayment/corridor boundary, contour bends or a
flat-bottom skeleton — up to the boundary of confirmed depth evidence. It may exist where a bay has no
soundings and no directly entering isobath. It is distinct from (1) the #238 source-supported channel axis,
(2) a morphological deepest line measured on an already reconstructed surface, and (3) a fairway/route
centreline. It must carry explicit provenance/confidence and must not be presented or consumed as a measured
deepest-water line.

The Stage-4 landform-object line is explicitly reopened alongside Product v1: #119 (embayment/corridor
geometry), #118 (expected-axis reconstruction), #251 (bank/pit object detection), #252 (measured surface
use without invented extrema) and #253 (classifier/model-layer rendering). #226/#234 remain research
history/benchmarks; the Python classifier is not ported wholesale.

**Evidence.** `docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md` separates four families with confidence flags:
contour skeletons (Thibault-Gold/Dakowicz/Moretti/Prasad), water-polygon centrelines
(McAllister-Snoeyink/Lewandowicz-Flisek BPSplit/Wu), embayment detection (Swirad-Rees supplementary code,
ICEDAP epsilon convexity), and dense-DEM flow/thalweg extraction (D8-LTD, GeoNet, Thommeret, LANDMARK,
LowPath, RivGraph). The literature supports geometry-only centrelines as shape-derived objects, not as depth
evidence. Verified local copies were reorganized to follow the storage policy: explicit CC-BY copies in
`docs/refs/`; free-to-read non-CC reading copies in `data/refs/`; the 2023 LANDMARK paper is CC-BY according
to the publisher PDF text, correcting the older refs note.

**Rollback / boundary.** This entry creates no product default and no surface-guidance promotion. If a future
implementation labels geometry-only sections as observed evidence or assigns depth directly along such an
axis, that violates this decision and must be rolled back.

## 2026-12-23 — #251: one landform object record instead of four parallel bank/pit detectors (agent)

**Decision.** Bank/pit/deep detection is consolidated into `src/geomorph/landform_objects.*`. One
`LandformObject` per support region carries kind, evidence class, state, support faces, ring, extremum
anchor, reference level, amplitude bounds, wall flag, confidence and provenance ids. Evidence is ordered
`SourceExtremum` > `ClosedContourContainment` > `PartialContourOrFlatPocket` > `GeometryOnly` >
`Insufficient`. Only a visible chart sounding can set an extremum; ring containment without one stays a
candidate with a bounded, never invented, amplitude. Wall-adjacent pockets are `Suppressed` unless an
independent sounding anchors them. DEPARE is recorded as a proposal only. No product surface consumes
the records yet.

**Why.** `detectFlatFeatures`, `detectBankLifts`, `floodFlatClass`, closed loops and the merge tree each
answered a different part of the same question with no common record, no provenance and contradictory
sign rules. The consolidation keeps every mechanism but makes its evidence explicit, so a geometry-only
candidate cannot masquerade as a measured extremum.

**Public source.** Edelsbrunner, Letscher & Zomorodian (2002), *Topological persistence and
simplification*, Discrete Comput. Geom. 28:511-533 (merge-tree persistence as an amplitude bound);
Kweon & Kanade (1994), *Extracting topographic terrain features from elevation maps*, CVGIP 59(2):171-182,
and Hu, Liu & Wu (2024), *Detection of terrain feature points from DEMs using contour context*,
Geocarto Int. 39(1):2351904 (peaks/pits as closed-contour containment); Calder & Mayer (2003), CUBE,
and IHO S-44 (shoal-bias extremum selection); IHO S-4 §B-410 (least depth over banks and sills must be
shown); Dyer, Kastrisios & De Floriani (2024), *Chart features, data quality, and scale in cartographic
sounding selection*, Geo-spatial Inf. Sci. 27(5):1542-1567 (least-depth / shoal / deep taxonomy);
IHO S-57 object catalogue (DEPARE is a depth area, not a landform).

**Rollback / boundary.** The module is not wired into the product, so rollback is removing its CMake
entries. Promoting a record into surface guidance or calling a geometry-only candidate confirmed
requires a new dated decision, blind hold-out evidence and the #161 procedure.

## 2026-12-24 — Computed depths are never held fixed; what is assumed is shown as uncertain (author, #254, #257)

**Decision (author).** Depths computed along a valley line stay soft; only charted soundings and isobaths are fixed. Flat bays are shown as uncertain whatever method fills
them. The resulting map gets a confidence layer from green to red (#257).

**Reason.** Favalli & Pareschi 2004 hold the interpolated heights, for land relief. On a chart nothing proves the monotone descent they stand for: in GR4APP12 bay 190 it leaves
a mean error of 4.3 m. Price, measured in #254: more unsupported closed isobaths (one line 8 against 1, principal lines 73 against 8), hardly any depth error.

**Rollback.** None needed: no code changed.

## 2026-12-23 — Water compartments: headland pairs and polarity-checked isobath pairs (#119)

**Decision.** Bays are found as pairs of headlands on one coast chain. A headland is an extremum of the turn angle
smoothed over a fixed number of median chart links; the straight closure between two of them must touch no wall or land.
Corridors are pairs of consecutive isobaths of one level whose interior the chart does not show as shallower. All
contact, containment and side decisions use integer determinant signs; only shape measures (angles, widths, ratios)
are floating point. The detector is a probe-level building block and changes no product output.

**Why.** The method works on chart vertices, so no boundary point is constructed. Epsilon-convexity gives nested
scales as well, but needs buffer polygons and a chosen scale series. Equal isobaths bound ridges and channels alike:
three of the five pairs the first version reported on GR4APP12 were banks.

**Public source.** Swirad & Rees (2015), *Geomorphometric analysis of a rocky coastline*, IJGIS 29(9):1694-1717,
DOI 10.1080/13658816.2015.1061131, with CC-BY supplementary code (headlands as extrema of a smoothed coastline angle);
Wellbrock et al. (2023), ICEDAP, Remote Sensing 15(16):4034, DOI 10.3390/rs15164034 (nested embayments; the
alternative). Even-odd and winding containment: de Berg et al., *Computational Geometry*.

**Rollback condition.** If #118 cannot use these compartments, or the false positives listed in the #119 ticket cannot be
separated without per-chart constants, replace the headland-pair mechanism.

## 2026-12-23 — Reaches between shores, a weak class for bends, one length scale (#119)

**Decision.** (1) Rivers and straits are runs of triangles in a constrained Delaunay triangulation of the shore vertices
alone. Runs end at branches, so a branching river is several reaches that meet. (2) A bay whose shore turns by less than
90 degrees between its mouth ends is `Weak`. It stays in the output. (3) All lengths are multiples of 1/1000 of the charted
extent and no longer of the median link. (4) Land and piers inside a compartment are reported and never remove it.

**Why.** (1) A free edge of that triangulation is a line of sight between two shores, so banks, islands and width come from
chart vertices without a constructed boundary. (2) 90 degrees is where the two shores stop facing each other; the opening
of a reach is bounded by the same angle. (3) The median link made the same bay appear or vanish with the digitizing
density. (4) Piers are common in harbours.

**Rejected.** A depth to width limit for bays: a flat arc and a steep-sided bay can share the ratio. The semicircle test:
it makes the author's target scene weak, and more than half of all bays. Deleting weak bays: the border is a choice, not
a gap in the data. Medial axis pruning by separation angle at triangle circumcentres: it depends on the spacing of the
bank vertices. Banks found as different coast chains: both banks of the AU5HIN01 river are one chain. Depth areas as the
only proof of water: some cells chart rivers without them. Mean link or mean curvature radius as the length unit: a
chart with one sparse bay loses that bay. All ratios and their sensitivity on 27 charts are in the ticket.

**Public source.** Prasad (1997), *Morphological analysis of shapes*, CNLS Newsletter 139 (sleeve, junction and terminal
triangles; known through Prasad 2005); Lewandowicz & Flisek (2020), BPSplit; McAllister & Snoeyink (2000), opposite banks
and width; Swirad & Rees (2015), headlands; Witkin (1983), *Scale-space filtering*, IJCAI, 1019-1022 (coarse-to-fine
tracking); UNCLOS (1982) Art. 10(2), semicircle test; Foskey, Lin & Manocha (2003), DOI 10.1145/781606.781623, separation
angle (abstract and search summary only). The 90 degree limits, the ratio 3 and the ratio 0.5 are our own choices.

**Rollback condition.** If #118 cannot draw axes from these reaches, or the author finds real bays in the weak class that
must not be skipped, revisit (1) or (2). If charts cut to very different extents give unusable detail sizes, take the
compilation scale from the cell instead of the extent.

## 2026-12-23 — Junctions of reaches, square river mouths, shore turn over a window (#119)

**Decision.** (1) The water where reaches meet is an object of its own, `WaterJunction`; every closure has a role. (2) A reach
that leads to no other reach ends where its chord is within 45 degrees of square to both banks. (3) The turn of a bay's shore
is measured between directions over a quarter of the mouth width, with narrower coves closed. (4) A fork is decided for all
triangles on one circle together. (5) Of two charted shores that cross, the shorter is left out of the search and reported.
(6) The detail stays tied to the charted extent and limits depth and length, not mouth width.

**Why.** (1) Expected axes (#118) must be joined at forks, and an index is safer than comparing coordinates. (2) The limit of 90
degrees on the opening of the banks does not see that a chord has left the channel along one coast. (3) The old measure used the
one deepest vertex and marked nearly straight coasts. (4) Otherwise the result changes when the chart is turned. (5) Nothing in
the chart tells which line is wrong; length does not depend on the order of the file. (6) See the ticket.

**Rejected.** Ending a river where its width grows by some factor: funnel estuaries do that along their whole length. The direction
of the shore exactly at the mouth ends: it makes the author's target bay weak. Dropping bays inside reaches or other bays: they
are named instead. Splitting shores where they cross: it would add vertices that the chart does not have.

**Public source.** Prasad (1997), junction triangles, as in the entry above. The 45 degrees, the quarter of the mouth width and
the treatment of cocircular cells and of crossing shores are our own choices, with sensitivity in the ticket.

**Rollback condition.** If #118 needs a junction where fewer than two reaches meet, or the author finds real bays that the
window makes weak, revisit (1) or (3).

## 2026-12-24 — Channels between walls of isobath, coast and quay (#255)

**Decision.** At level L the walls are the shores and every isobath of level L or shallower; elongated water between two walls is a channel where the chart's depths on its
course are deeper than L. The reach search of #119 finds the water, so lines make the candidate and depths only name it. Two isobaths of one level with
shallower water are a ridge, without any depth unknown. Pairs of deeper levels inside a channel are further walls of it. Pairs that meet at a junction without a third are
one channel, which must be 5 times as long as its mean width. A short break in an isobath is joined by a constructed link, which is reported. DEPARE is not read.
Opt-in probe, no product change.

**Why.** #238 looks for troughs in the plain TIN and uses isobaths to confirm them. Where triangles join bank to bank the trough is a string of beads at bank level and there is no
candidate. #119 reads coast and land only and pairs isobaths by the ends of whole lines. Both walls going down into the water is the sign that separates a channel from a
slope: water between a coast and a deeper isobath is shallower than that isobath.

**Rejected.** The one-step crust test for breaks: it fails where the loose ends curl outward. Soundings anywhere inside the ring as evidence: coves and charted shoals
are not the water of the channel. A depth that speaks past a loose end of an isobath: it carries the deep side round to the shallow one.

**Public source.** Dakowicz & Gold (2002), ISPRS XXXIV-5/W3 (skeleton between points of the same contour is a valley or ridge line); Favalli & Pareschi (2004), JGR 109 F04004,
DOI 10.1029/2004JF000150 (flat regions of one contour line; two separate chains are not covered); Ai (2004), ISPRS XXXV-B4 (valleys from contours, splitting at triangles
with three neighbours); Guilbert & Zhang (2012), ISPRS Annals I-2 (isobaths of one depth with deeper water between them); Arrighi & Soille (1999) and Pouderoux &
Spinello (2007), ICDAR (broken contours joined by distance and direction; abstract or citing text only). Per-level search, walls of mixed kind, evidence by section and the
numbers 5 and 45 degrees are our own.

**Rollback condition.** If the bed step or #253 cannot use these objects, or the author finds the share of basins and docks among them unacceptable, revisit the elongation rule
first: the count falls evenly with it and no value is natural.

## 2026-12-25 — A bed along every channel, on by default (#258)

**Decision.** The product surface (`tension`) lays a line along the middle of each channel of #255 wherever a triangle edge would join its two walls, and gives it an estimated depth. Old default:
no line (`--tension-no-channel-beds` still gives it). New default: `TensionSurfaceParams::channelBeds = true`. The line is a breakline of the mesh and a soft target of the solve; no charted
vertex, depth or isobath changes, and no estimated depth is fixed.

**Why.** Between two walls of one depth the triangulation joins wall to wall and the river becomes a string of pools between dams. On ten charts of the tune set 1335 such edges fall to 4. Soundings
hidden from the chart are met better on eight of the ten (AU5HIN01: mean error 2.24 -> 0.89 m), the same on NO5D1211 and 0.01 m worse on US5BALAE, which is noise.

**Hold-out gate (#161).** 12 frozen pairs, `backlog/claude/258/holdout/`. Against the plain TIN: **MET** (shape 0.922, interval 0.834 to 0.991, no chart above +5 %, worst depth cell 1.002). Against
the old product the same rule is not met, because the shape axis is level (1.0005, interval 0.984 to 1.017, NO3B1208 worst at 1.041); no depth cell is worse (worst 1.0000) and two are 3.7 % better.
Three cells do not see the change and two have no soundings to measure.

The gate was run on eight versions and its misses led to fixes, so for this change it is no longer blind. The fixes have no fitted number, but the evidence is weaker than that of a first run. The shape
axis measures from the rebuilt isobath to the true one only; on NO3B1208 that way gets worse (57.0 -> 59.3 m) and the way back better (149.1 -> 144.1 m).

**Rejected.** A line with one depth rule for the whole channel: worse in densely sounded channels. Depth of a sounding divided by the section: blows up beside a wall. The thalweg moved to the outer
bank by curvature with published numbers: they are fitted to one river. Estimated depths held fixed: they are not measured.

**Public source.** Prasad (1997), chordal axis; Craven & Wahba (1979), leave-one-out smoothing; Hutchinson (1989), stream lines as breaklines; Merwade & Maidment (2004) and Deutsch & Wang (1996),
position of the deepest point in a bend, read and not used. One width of reach, half a width of neighbourhood and steps of a quarter of the width are our own choices.

**Cost.** Larger charts take up to twice as long, and the channel search up to 2.2 GB on US3EC08M.

**Rollback condition.** A chart where the bed puts water on land or deeper than the soundings on either side of it, or a hold-out cell above the guard on charts not seen so far: set `channelBeds` to
false and reopen #258.

## 2026-12-25 — Thalweg lines of bays and side valleys, one line per channel (#118)

**Decision.** The product surface (`tension`) writes `<out>.iso.thalwegs`: the middle of every channel (#255, the same line as the bed of #258) and a line from the head of every bay and side valley.
In flat water, triangles with all corners on one charted line, the line follows the middles of the sides that bridge the water, as far as the first triangle with a depth, then goes on over charted
depths. It ends on a channel, on another line, at a deeper isobath, in open water, or at the next deep place. Every stretch says what tells it: channel, charted depths, or shape only. No depth is
assigned and the isobaths do not change.

A line never climbs, so that #252 can hang depths on it: every isobath it meets is deeper than the one before, it ends on a deeper isobath instead of running along it, and the edge of the chart is neither a bank
nor a way. A head takes the shorter of the way to a line that is there and the way out. A way between two banks counts only if one of them has no line beside it: one way around a shoal, not two. An end of a
channel is led on over a longer gap only where the isobaths tell that it goes down into a deeper channel; otherwise the gap stays.

No line touches land, not even at a vertex, and an island that stands in the water, and is not wider than the water beside it, is passed around. The chart as triangulated along a way is not shallower, by more than 0.5 m + 1 %, than the
deepest place reached, where a sounding or an
isobath tells so. A side of a triangle between two banks tells that the bottom is not above them, not that it is as high (a false dam). One exception of 0.13 m on 27 charts is in the ledger. A bridge has one place for all lines.

**Why.** The older branches of this ticket built an axis per compartment of #119 and repaired it with special cases: zigzag in wide water, comb teeth, isobaths crossed in any direction. The flat
region is where the chart is silent, so its skeleton is what is missing, and one rule gives it.

**Public source.** Favalli & Pareschi (2004), JGR 109 F04004, DOI 10.1029/2004JF000150: flat triangles, head and crossed triangles, the place on a bridge farthest from the banks, the end at the first
triangle that is not flat. Prasad (1997), chordal axis, for channels as in #258. S-57 CATZOC A1, 0.5 m + 1 % of the depth: a shallower sounding ends the line only if the difference is more than that.
Our own: the way with the deepest pass first and then the shortest (a priority flood), farthest head first, a bay counts if it is longer than wide and longer than 4 details of #119, coast and 0 m isobath
are different lines, a gap between channels is closed up to four widths of the narrower one.

**Rejected.** Porting the older branches. A line from every corner. Joining ends over a rise of the ground, as at the river mouth of RU5NTL01. Ground between a mainland coast and an isobath as a valley: lines ran along the shore on JP54NC8J. An island of any size as a bank: lines ran along the shores of NO3B1208. A vote of all depths in a water on which side of the isobath it lies: open isobaths join both sides, and bays of JP54NC8J and GR3CFQQK were lost. A bay told only by sides between two places of one bank: it lost harbours whose coast is
drawn in pieces. A fixed tolerance for smoothing: a vertex goes only when the straight way keeps farther from the banks. Depth areas as depths: they say only
where the chart is surveyed.

**Cost.** In `densify` 28 s of 133 on AU439145 and 16 s of 152 on NO3B1208, no more memory that can be told from the scatter between runs. The channel search is shared with the bed.

**Rollback condition.** A line over land, or two lines in one channel, on a chart not seen so far: stop writing the file and reopen #118. Nothing else reads it.

## 2026-12-25 — Isobaths up to the shore: three land masks (#261)

**Decision.** An isobath is drawn on every face of water, also one that touches the shore. Old default: a face that touches the shore at one corner had no isobath. New default, no flag: a face is closed if land
enters its interior (exact predicates), if a corner is on a quay, or if it lies past the end of the data. Relaxation, seeding and routing keep the old, wider mask under its own name, `shoreFaceMask`.

**Why.** Where the water is one or two faces wide every face touches the shore: the creek of US5HPWCM, 100 m wide, had no isobath at all. It has about 6000 segments at 0.5 m now. On 32 charts no isobath is
on land and none ends in the water. Relaxation with the open mask is worse on hidden soundings (NO5D1211 2.87 -> 3.27 m), and routing must not come closer to the shore.

**Hold-out gate (#161).** Not run: every depth is the same, and the bench of the gate slices without a mask.

**Public source.** IHO S-57 Appendix B.1, group 1: areas of depth, land and the like cover all data of a cell, which gives the end of the data. Separating lines for convex shapes: textbook. That the areas are
believed only if they hold every sounding, and that a face at a quay stays closed, are our own.

**Rollback condition.** An isobath on land on a chart not seen so far: slice by `shoreFaceMask` again and reopen #261.

## 2026-12-25 — The bed is held by soundings, not by the depth area (#262)

**Decision.** Five rules in the product surface, on by default, no flag. (1) A bound of a depth area that a charted sounding inside it breaks moves to that sounding; the other bound stays. This holds for areas that say more than the isobaths; one whose bounds are the isobaths
around it is dropped before (all but 24 of 1331 on NO3B1208), and there rule 5 holds. (2) A free node beside
a bed takes its first depth, and with it the charted levels it may not leave, from the triangulation of the chart with its beds. (3) It keeps the deeper of that depth and the old one, so before the solve no node starts shallower
than it did. (4) A bed node is no deeper than the deepest of the soundings within half a width and of the next one on either side along the channel, at any distance. The bed between two soundings is interpolated: from 10 to 30 m it goes
down evenly. (5) Where the bed has come out of a deeper isobath, it is no deeper than that isobath until it goes into one again, unless a sounding in the same water is deeper: no line lies between, or there is a way round the end
of the isobath, over the triangles, on the part of the channel between the sounding and the place. A triangle with corners on both sides of the depth of the isobath is no way: there the chart passes that depth and only the line is not drawn. Old default: the clamp to DRVAL1..DRVAL2 as charted, levels from the chart alone. No charted depth changes, no computed one is fixed.

**Why.** On US5VA1WE the bed stood at 9.1 m between soundings of 13.4 and 12.4 m, because the area said 3.6 to 9.1. Beside a wall whose isobath lies on one side only the bed was a slot with teeth. Mean error on
hidden soundings: US5VA1VG 1.92 -> 1.48 m, US5VA1WE 1.33 -> 1.14, US5VA1VF 0.94 -> 0.81, no chart worse by more than 0.001. Wall-to-wall edges do not grow.

**Hold-out gate (#161).** 12 frozen pairs, `backlog/claude/262/holdout/`. Against the plain TIN: **MET** (shape 0.921, interval 0.833 to 0.991, worst depth cell 1.003). Against the product the axis is level
(0.9991, interval 0.997 to 1.002, worst depth cell 1.0007), so the strict rule is not met there: the pairs have few channels of this kind. No rule was chosen by the gate.

**Rejected.** The broken bound opened without end: the spline went to 15.4 m beside a sounding of 14.0. The depth area left out altogether: where no sounding breaks it, it is the only bound. The new first depth
taken also where it is shallower: a ridge of 56 m across a bay of JP34NC8G.

**After review.** Rule 5 is new. On NO3B1208 the bed was more than 1 m deeper than its depth area at 171 vertices, by up to 72 m: 172 m in a neck between two 100 m isobaths, 191 m where the lines say 100 to 150. The depth came from a pool
behind the isobath. Now 1 is left, where a sounding of 185 m lies in the same water and no line of 150 is drawn. None became shallower than its area. The finished surface is not free of loss: on 136 of 8647 edges of beds the water was more
than 0.5 m shallower than before, for most of the 25 largest an old overshoot below the next sounding; rule 5 adds 214, all between isobaths. Dives beside the bed: #267.

**After the second review.** Rule 5 took every isobath for a closed one. On NO3B1208 18 of 182 pieces of the 100 m isobath are open. Of 9878 bed vertices with a depth on 31 charts 3 changed: AU439145 (24273, 75102), 5.0 -> 9.2 m beside a
sounding of 9.2, where the bed only touches a ring round a shoal. Without the rule for slopes 65 vertices get deeper, 52 on NO3B1208 by up to 41 m, all but these 3 through gaps in lines; without the bound to the part of the channel 12, one of them
through a gap 20 km away. The depth of an isobath is that of the line: its vertex on a shore or an island has the depth of the shore, and the limit was off there. 6223 pieces on 26 charts end so; no bed vertex changed by it.

**Public source.** IHO S-57 Appendix B.1 Annex A (UOC), 5.4.3: DRVAL1 and DRVAL2 are the shallowest and deepest depth of the area. Hutchinson (1989) for the bed as a breakline (#258). The five rules are our own; that water between two isobaths lies between their depths is what an isobath means.

**Rollback condition.** A survey not used here that shows the new bed deeper than the bottom by more than the old one was shallower: put back the clamp to the charted span and reopen #262.

## 2026-12-25 — Isobaths below the deepest charted contour (#266)

**Decision.** Below the deepest contour of a chart isobaths go on at whole multiples of the interval, the first at least half an interval below the contour, down to the deepest sounding or `maxDepth`.
Old default: levels only between two charted contours (#022). New default, no flag. An isobath below the last contour is drawn only round a hollow the chart knows: two soundings
deeper than the level lie in it, or one and the bed of a channel (#258). On every surface of the product. No depth and no isobath above the last contour changes.

**Why.** On US5VA1WE the last contour is 3.6 m and the soundings go to 13.4 m: the bed of #258 was in the surface and not on the map. The old limit was made for a comparison with truth, not for a reason in the
data. Below the last contour nothing but soundings holds the surface: without the condition eight rings stood round one sounding on US5HPWCM, and rings to 50 m where the deepest sounding is 43 on JP54NC8H.

**Rejected.** A smallest size of ring: a constant per chart. One sounding and more than one vertex, the first form of the rule: it depended on the mesh, and a lone sounding of 9.5 m in a square of 5 m kept its
rings at 6 and 7 m (review). The same condition for shoals: a ring round a shoal must stay. Whole metres between the contours too: 9 m beside a charted 9.1.

**Hold-out gate (#161).** Not run: every depth is the same, and the gate measures hidden isobaths at a cap of 0.

**Public source.** #082 (nothing finer than the data support); Carr, Snoeyink & Axen (2003), *Comput. Geom.* 24(2):75-94, for a level set as the border of connected parts of deeper vertices; Edelsbrunner &
Mucke (1990) for vertices exactly at the level. The two conditions on a hollow and the half interval are our own.

**Rollback condition.** If the author finds the new lines misleading in water with few soundings: remove `appendLevelsBelow`; nothing else depends on it.

## 2026-12-25 — No hollow and no hump without a charted depth (#267)

**Superseded in part by #280 (2026-12-26):** an extremum is no longer mixed with the harmonic function.

**Decision.** After the tension solve the surface is limited, on by default (`limitExtrema`, off with `--tension-no-limit-extrema`). A hollow is a connected set of computed vertices deeper than the vertex where
the first charted one joins it; a hump is the same upside down. Where one is more than 0.05 m past its rim, half the step of a charted depth, the surface goes from the spline towards the harmonic function through the
same data, only as far as the extremum needs, and back to the spline over the radius of the extremum. Charted depths, beds of channels (#258) and water inside a charted line past its level stay as they are.
Old default: the spline as solved, inside the bounds of areas and levels. No constant per chart.

**Why.** A fourth-order spline has no maximum principle: the slope from the shore goes on under flat water. On 31 charts 2176 vertices in open water lay more than 1 m below everything charted around them, the worst
by 115 m (JP54NC8J (15921, 6885)), and 602 as far above. Now none does. No charted depth and no bed moves. The time of a build does not change (US3EC08M 5 min 25 s of processor time against 5 min 23 s).

**Bounds.** The limiter runs after the clamp to levels, areas and beds and keeps to it. A bound that makes an extremum itself yields there, 591 of 103874 moved vertices, for most are levels around the first guess of a vertex.

**Hold-out gate (#161).** 12 frozen pairs, `backlog/claude/267/holdout/`. Against the plain TIN: **MET** (shape 0.915, interval 0.846 to 0.978, worst depth cell 1.003; the product of #262 had 0.921). Against the product: **NOT MET**
(0.9935, interval 0.943 to 1.032). JP44MONC is better by 14%; GR4APP12 is worse by 7%, over the line of 5%; the worst depth cell is 1.027, JP34NC8G, over the tripwire of 2%. The reason: in 681 of 10173 checked places the
depth moved, and there the detailed chart is often deeper than every sounding of the coarse one, so an invented dive was by chance nearer (mean error there 13.3 -> 15.4 m on JP34NC8G, 3.9 -> 5.5 on GR4APP12). The loss is on the
shallow side: places more than 2 m deeper than the truth go from 986 to 968. No rule was chosen by the gate. On by default is therefore a choice for safety and not a gain in the mean.

**Hidden soundings.** Level: 16 charts, the mean error moves by -0.085 to +0.076 m, on all but US5BALAF (+0.007) by less than two standard errors. The largest error on the deep side falls from 9.7 to 4.8 m on
8T62B201 and grows nowhere.

**Rejected.** More tension everywhere (not run): short of the harmonic function it has no maximum principle at any value. The harmonic function everywhere (not run): cones round every sounding. A clamp to the depths around: a flat floor with a sharp edge, and a
radius to choose. Lowering the share in the extremum only, without the vertices beside it: not finished after 100 rounds on JP54NC8H; with them at most 38 rounds. The bounds of the solve (levels, areas) kept without exception: 28 humps and 6 hollows of more than 1 m that only a bound held.

**Known loss.** Hollows on beds and inside closed isobaths remain, most of them on NO3B1208: #269, #270.

**Public source.** Smith & Wessel (1990) for the spline and its false extrema; Ciarlet & Raviart (1973) for the maximum principle with positive weights; Jacobson, Weinkauf & Sorkine (2012), *Comput. Graph. Forum* 31(5), for a harmonic
function that says where extrema may be; Zalesak (1979), *J. Comput. Phys.* 31, for a monotone solution plus as much of the high-order one as makes no new extremum. The definition by charted vertices, the halving of the share and the way
back to the spline are our own.

**Rollback condition.** A survey not used here in whose open water the limited surface is worse than the spline: turn `limitExtrema` off and reopen #267.

## 2026-12-25 — Without a method, every entry point computes the product surface (#268)

**Decision.** Client, gateway and worker take `tension` when no method is named, as `leadline densify` does. The `/recompute` scene of the old viewer slices by the function of the product and loses its
own step of 2 m. A solve whose parameters change the mesh builds the surface anew instead of using the mesh of the session. Methods named in a request or a shared link are kept.

**Why.** The browser showed `canonical`, so nothing of the product surface since #161 was visible there, the channel bed of #258 included.

**Evidence.** Service and `leadline densify` agree in nodes, triangles, depths, isobaths and `params_hash` on AU5HIN01, AU5HAS01, US5BALAF, 8T62BD06, RU5NTL01, US5VA1WE and US5HPWCM, `/recompute` too.
The windows the client offers answer in 0.5 s or less, before in 1.1 s or less. The largest whole charts exceed the 30 s limit of a worker step (#247).

**Public source.** None needed: no method changes.

**Rollback condition.** A new product default (#161 rule) moves all entry points together; the tests of #268 fail when one stays behind.

<<<<<<< HEAD
## 2026-12-25 — Shore of LNDARE without COALNE/SLCONS (`#263`, DRVAL1 foot depth)

**Decision.** `cdtInputFromChart` adds every edge of `chart.land ∩ chart.depare` lacking a `WALL` as a wall constraint with foot depth `max(0, DRVAL1)` of the adjacent `DEPARE`/`DRGARE` (exact integer edge match; charts without `LAND` are unchanged; shared vertices take the shallower depth; shallower soundings win).

**Why DRVAL1 is used as a lower bound (not true depth).** Under IHO S-57, `DRVAL1` is the minimum depth guaranteed across the depth area. Using `0 m` on bare deep-water `SLCONS` walls creates a false slope `0 → DRVAL1` and bundles of synthetic isobaths (`JP44MONC`, `RU5NTL01`, `GR3CFQQK`, `AU439145`). Setting the foot to `max(0, DRVAL1)` starts the water surface no deeper than the chart promises (safe side) and avoids drawing the vertical wall face above the foot. This narrows the earlier "DEPARE as partition only" rule for new bare shore edges only; existing `WALL QUAY` edges remain in `#264`.

**Mixed DEPARE/DRGARE block.** `tools/enc_to_chart.py` merges `DEPARE` and `DRGARE` into `chart.depare`, which the product already uses as area limits elsewhere (`src/densify.cpp`, `src/geomorph/landform_objects.cpp`, `src/depare_contour.cpp`, `src/geomorph/embayment.cpp`, `src/cli/route.cpp`). `#263` keeps that same block for consistency. Known gap (`#286`): on `US5HPWCM`, `646 m` of bare shore touch dredged areas — 20 edges at maintained depth `3.4 m` and one `108 m` edge of MARAD Channel at `3.0 m` marked `QUASOU = not regularly maintained`.

**Shared isobath endpoints (accepted effect of `#209`).** Where a new bare shore edge shares a vertex with a charted isobath, `addNode` keeps the shallower depth. Script count across the 14 ticket charts: `+665` newly replaced endpoints (`US5HPWCM +4`, `RU5NTL01 +37`, `JP34NC8G +17`), largest drop `10.0 m` (`10 → 0`, `20 → 10`), shallower only.

**Partial overlaps.** Collinear partial overlaps between `LAND` and `DEPARE`/`WALL` are counted exactly in `__int128` (`partial-shore` in `densify` summary); partial overlaps with `WALL` never emit duplicate constraints (known limit: the uncovered tail, e.g. `(5,0)-(10,0)` when `WALL` is `(0,0)-(5,0)`, stays unconstrained, as in `master`). All 29 checked charts report `partial-shore 0`.

**Public source.** IHO S-57 Appendix B.1 Annex A (UOC Ed. 4.3.0), Group 1 ("Skin of the Earth"), §4.5 (`COALNE`/`SLCONS`), and `DRVAL1` (minimum depth of depth area).

**Evidence.** See `backlog/claude/263/LEDGER.md`. Merged with `origin/master` (`b16d36e1`): 29/29 charts have `partial-shore 0`, `failed-solves 0`, `dangling_interior_ends=0`, `isobath_on_land=0`. Gate `#161` vs `b16d36e1`: vs `naive` `MET` (`shape=0.9085`, `guard_worst=1.0127`, 36/36); vs `master` `shape=0.9947 CI=[0.9777,1.0064]` (`better=4 worse=2 unchanged=1`), `guard_geomean=1.0014`, `guard_worst=1.0189` (< +2%).

**Old and new defaults.** Product default (`master`) unchanged until promotion. Branch replaces bare `LAND ∩ DEPARE` gaps with `max(0, DRVAL1)` wall constraints.

**Rollback condition.** Revert if blind `#161` hold-out against `master` fails or a survey shows systematic unsafe deepening at bare shore edges.

## 2026-12-26 — The confidence layer tells what a depth rests on: measured, bounded, assumed (#257)

**Decision (author).** Three classes by evidence. (1) **Measured**, green: charted data right here, at a sounding or isobath, no farther than half of 3 depths or 25 m, and not on a slope where 20 m of error in the position of
the data make metres of depth. (2) **Bounded**, amber: charted data limit the depth from both sides. Either the place lies between isobaths of different level, or in a triangle of charted depths, one of them at least a sounding, that agree within
one contour interval. A triangle beside a sounding that has two shores or two branches of one isobath on opposite sides does not count, so the channel between soundings stays assumed. (3) **Assumed**, red: everything else, among it empty
bays, flat pockets, closed isobaths without a sounding, strips along a shore, and all places whose depth the limiter decided: moved by its cut or its bounded solve (#267, #280), or on a ramp in a closed isobath (#270). (4) The number `C` has a third of the scale for each class and never leaves it; inside
bounded and assumed it falls evenly with the distance to charted data over half the local gap between them (GLOSSARY). (5) On by default in every export with the class beside the number, and a layer to switch on in the web client. No depth depends on it.
(6) The advisory router keeps the field of #173 and its results; whether Go should ask for this layer is ticket #284.

**What it does not say.** It promises no accuracy. On hidden soundings green and amber did not differ in error relative to the contour interval; only red stands apart. The legend says so.

**Why.** The old field was 1 on every charted line, coast included, and hardly ranked the error of hidden soundings (rank correlation 0 to 0.1). A first version of this layer graded all places by possible error and survey spacing;
75 to 99 % of the water came out red and the map told the reader nothing. The spacing of IHO S-44 is a demand on surveys and no scale for how well a chart supports a depth; it is kept for "right here" only.

**Evidence.** Blind, one run with the engine frozen at a0efe14c: 80 NOAA cells drawn at random (seed 2570) from those no project file names and no earlier draw used; 70 with points, 5 that master cannot read either; folds 0 and 4 of 8, 6478 points.
Error in contour intervals, measured / bounded / assumed: median 0.10 / 0.10 / 0.22, 90 % 0.64 / 0.44 / 0.94, more than one interval 10 % (3 of 30 points) / 1.7 % / 8.7 %. In metres: median 0.40 / 0.64 / 1.46, 90 % 1.9 / 7.3 / 13.8,
worst 10.7 / 481 / 699. Assumed is worse than bounded in all of 1000 bootstrap draws of the charts; measured is better than bounded in 44 % of them, that is, not told apart, and 30 points hardly test it. Corpus, 85 readable charts: geometry, depths and passability of the faces are the same bytes as in master; found routes compared on 4 charts, the same.
Details: `backlog/claude/257/LEDGER.md`.

**Rejected.** Two colours: first see whether the classes separate. Triangles of soundings only (the strict variant): amber by triangles with an isobath corner has the same error (0.48 m median, 3.98 m 90 % with them, 3.99 m without), and the strict one leaves red bands along isobaths.
Triangles with an isobath corner without the exception for channels: parts of the rivers of AU5HIN01 and US5BALAF turn amber. Estimated beds of #258 as evidence: they are computed.

**Public source.** IHO S-4 Ed. 4.8.0, B-410 a: soundings are selected so that none inside a triangle of charted ones, nor between two adjacent ones, is less than the least of them. That limits the shoal side only, and between soundings only.
Kastrisios et al. (2019), DOI 10.1080/10095020.2019.1618636: the same test with all charted bathymetry, isobaths included; they also show that real charts break it. IHO S-57 Ed. 3.1, CATZOC: 1 m + 2 % of depth, 20 m of position (A2). IHO S-44
Ed. 6.1.0, 3.5.2: 3 depths or 25 m. GEBCO Type Identifier grid: a source class beside the value. MacEachren et al. (2012), IEEE TVCG 18(12):2496-2505. Ours: the deep side of the limit and the contour interval as its measure, the exception for channels
(facing banks as in #119), the thirds, the fall inside a class.

**Rollback condition.** Hidden soundings of new charts where assumed ground is no worse than bounded ground relative to the contour interval, or an empty bay or a channel between soundings that is not red: reopen #257.
>>>>>>> 0d0fa017

## 2026-12-26 — Deferred: the bed on the side the chart tells (#265)

**Decision.** Deferred: not taken into the product, the bed stays in the middle of the channel (#258, #262). Bends hardly gain (mean error 1.454 -> 1.430 m on H13685, level on the others), and there the share of water
deeper than the survey by more than 1 m rises on H14216 and H13685. The held-out surveys were not opened and are kept for a stronger method. The code stays on the branch `t/265-bed-side`.

**What was tried.** Four signs of the chart vote on the side of the bed: the deepest sounding within two widths, the wall that is 1.5 times steeper, the outer bank
where R/W < 10, the dredged area. With two votes more on one side the bed goes 0.2 of the width that way, else it stays in the middle. The move fades along the channel over two
widths; it goes back to the middle where the line would fold, touch a bank or leave the water, and where it would give up an edge from wall to wall that the middle cuts. It lays no bed where the middle needs none. Where the bed is moved, a node half way
to each bank takes the depth of the beta section; elsewhere the section stays a wedge. Soundings, isobaths and depth areas stay as charted; no computed depth is fixed.

**What it gave.** A bed in the middle of a bend is too deep by the inner bank, which is the dangerous side, and too shallow by the outer one. Against five surveys the water deeper than the survey by more than 1 m falls
in the channel on four (-0.08 to -0.40 points; the interval leaves out zero on H14216 only) and is level on F00880 (+0.01). The gain is small: mean error -0.001 to -0.019 m, level on F00880. What is left is the greatest depth, which the chart does not give.

**Hold-out gate (#161).** 12 frozen pairs, `backlog/claude/265/holdout/`. Against the plain TIN: **MET** (shape 0.921, interval 0.833 to 0.991, worst depth cell 1.003). Against the product the axis is level (0.9998, interval 0.9994 to
1.0001, worst depth cell 1.0007), so the strict rule is not met there, as with #262. The first run stopped the change: 1.025 on AU439145 / AU5HAS01, over the 2 % of the guard. The moved line had laid a bed in a
mouth where the middle needs none, and lifted it from 13 to 10.7 m. The last rule of the decision came from that fault; it has no number in it. So on this pair the gate is no longer blind.

**Rejected.** Measured before the last two rules: the wedge at the moved place, on H13780 it raises the dangerous share by 0.11 points, the beta section lowers it by 0.40, elsewhere they are level. The line through the deepest sounding:
H14216 +0.21 points. A move only where a depth sign votes: no gain. The bend alone: right on 52 % of the sections, wrong on 22 %.

**Why not taken.** In the bends alone of H14216 the dangerous share rises by 0.21 points (+0.06 to +0.46), of H13685 by 0.47 (-0.74 to +2.05, not certain). On US5SC1LO the isobaths are 0.3 m farther from the survey, on US5PDXOM 0.2 m.

**Public source.** Merwade & Maidment (2004) for the beta section and the shift; Deutsch & Wang (1996) for a channel section with its deepest place off the middle. The votes, 0.2 of the width, the fade and the return to the middle are our own.

**Reopen when** a method tells the greatest depth of a channel or its side on more sections, and the dangerous share does not rise in the bends of any working survey. Then the held-out surveys, once.

## 2026-12-25 — Empty closed isobaths: 2-colour side, deep +0.1 m ramp, shoal next-level−0.1 m ramp (#270)

**Decision.** As an extension of the #267 limiter (`limitClosedRingHollows = true` when `limitExtrema` is on), free vertices inside an innermost closed isobath that holds no sounding, no channel bed (#258/#262) and no nested contour ramp smoothly along the multi-source Dijkstra distance from the ring inward to its discrete skeleton (no new vertices inserted; computed depths remain `LimiterRole::Free`):
- **Side determination:** exact 2-colouring of the water face dual for level `L`. Crossing a constrained edge at level `L` flips colour; BFS stops at any face bearing off-level chart data (`Sounding` or `Line` with `z != L`, ignoring exact `z == L` soundings) so unrelated open contours far away do not taint the ring. Contradictions and open-contour merges are left untouched and counted (`closedRingContradictions`).
- **Deep ring** (`side > 0`): ramp `L -> L + 0.1 m` (`0.1 m` = ENC sounding recording resolution, `SOMF = 10` in IHO S-57 UOC §5.3).
- **Shoal ring** (`side < 0`): ramp `L -> nextShallower + 0.1 m` (safe side; e.g. `5 m -> 2.1 m` when the next shallower chart contour is `2 m`). If the chart has no shallower contour level (or `nextShallower + 0.1 >= L`), leave untouched and count (`closedRingNoNextLevel`).

**Why.** The chart confirms only that water inside such a ring lies between `L` and the next dataset contour, never how far. Ramping deep pockets `0..0.1 m` removes flat interior triangles at `L` without inventing depth below `L + 0.1 m` or creating inner contours (even on fractional feet charts, `1 ft = 0.3048 m`). Ramping shoal pockets to `nextShallower + 0.1 m` stays strictly on the safe side without creating a new chart contour inside.

**Evidence.** On the three named charts (`LL_DIAG=1`, `out_of_rounds=0`, `closed_ambiguous=0` on all):
- `NO3B1208`: `closed_hollows=51 (515 nodes) closed_shoals=25 (38 nodes) closed_contradictions=2 closed_no_next_level=30`.
- `AU439145`: `closed_hollows=12 (217 nodes) closed_shoals=2 (2 nodes) closed_contradictions=5 closed_no_next_level=0`.
- `JP34NC8G`: `closed_hollows=0 closed_shoals=0 closed_contradictions=2 closed_no_next_level=0`.
Ten unit tests in `tests/extremum_limiter_test.cpp` cover deep ramp, fractional feet ring, ambiguous fallback, shoal ramp (`5 -> 2.1`), shoal without shallower level, ring among same-level rings (with exact `z == L` sounding), contradiction, sounding inside, bed inside, nested outer ring, and open/shore/frame rings.

**DEPARE closure and side verification (2026-12-25, #270).** Per IHO S-57 UOC Group 1 (skin-of-the-earth partition without gaps), DEPARE boundaries close open contour endpoints where adjacent intervals bracket level `L`. Under the project's DEPARE rule (#262: soundings hold over depth areas, DEPARE is never authoritative depth), DEPARE serves **only as partition and side**, never as a depth value; any contradicting sounding wins. Corpus audit (31 charts, `backlog/claude/270/LEDGER.md`): of 12 576 open contour endpoints, 12 073 (96.0%) close on a DEPARE split, 196 (1.6%) lie on shore/frame, and 307 (2.4%) end inside a single DEPARE (excluded from the rule). On 1 439 closed rings with soundings, DEPARE side agrees with hidden soundings on 1 419 (98.8%), disagrees on 17 (1.2%, where sounding overrides #262; all 17 listed in `LEDGER.md`), and straddles `L` on 3.

**Public source.** IHO S-57 Ed. 3.1 Main §2.6 (`SOMF`) and App. B.1 Annex A (UOC) Ed. 4.3.0 (2022), §5.3 (`SOMF = 10`, 0.1 m sounding resolution) and §5.4.3 items 5–6; IHO S-4 Ed. 4.9.0 (2021), B-410(b), B-411.3, B-411.5; Barnes, Lehman & Mulla (2014), *Comput. Geosci.* 62:128–135 ([arXiv:1511.04433](https://arxiv.org/pdf/1511.04433)), building on Garbrecht & Martz (1997), *J. Hydrol.* 193(1–4):204–213; Skopeliti, Tsoulos & Pe'eri (2021), *ISPRS Int. J. Geo-Inf.* 10(4):197.

**Rollback condition.** Set `run.limitClosedRingHollows = false` in `takeOutUnchartedExtrema` (or `--tension-no-limit-extrema`).

## 2026-12-26 — False hollows are cut at the rim and the spline is solved again inside bounds (#280)

**Decision.** Supersedes how #267 takes an extremum out; what counts as one is as before. A hollow or a hump without a charted depth is cut at its rim, the depth where the first charted vertex joins it. The rim is a one-sided bound
under which the same spline is solved again: the least change, in the energy of the spline itself, that keeps every vertex in its interval. The levels, areas and beds around a vertex (a clamp after the solve until now) and the ramps
inside closed isobaths (#270, an interval of no width) go into the same solve. Cut and solve repeat until nothing is left to cut; what is left after 100 rounds, or when a round binds nothing new, is cut only and counted (`out_of_rounds`).
A bound that itself makes a false extremum yields, as far as the rim and no further. A solve without a sound answer (not converged, not finite, or not a problem at all) never becomes a depth: the last sound surface stays, its extrema are cut, and the summary of the build says `failed-solves 1`. Behind a charted line the solve may go no further past the line than the spline did before it. The mix with the harmonic function is gone from the product. On by default (`limitExtrema`).

**Why.** The harmonic function has no false extrema, but in the plane a single point does not hold it: its capacity is nothing, the surface comes to it as a logarithm. With #267 the floor between deep soundings rose towards the far shores
and every sounding stood in a pit. On US5AK1NB pits of more than 5 m at soundings went from 1 to 20. Hidden one by one, soundings of US5AK1NB lost 1.27 m of their pull within one step of the mesh before #267 and 2.25 m after it.

**Evidence.** `backlog/claude/280/LEDGER.md`. 32 charts, pits of more than 5 m at soundings: 331 with no limiter, 611 with #267, 474 now. The 150 new ones against no limiter (33 charts) lie beside water that the spline had made deeper than the
sounding: with no uncharted hollow the deepest point of a basin has to be a charted one. Their own slope hardly changes, the ring of the mesh around rises by 0.65 m (median) against 4.33 m with #267. In open water no hollow and no hump of more than
1 m, as before. 51 vertices of 35 charts are past a yielded bound, 16.1 m at most (JP54NC8J); 591 with #267. No solve failed on 35 charts. The far change of the surface by a bed (8 m on US5AK1NB, #282) is 1.7 m at most there; where the mesh differs far from a bed it is still 7.0 m (NO5E1209) and 8.7 m (US3EC08M), and #282 stays open. The angular patches that were there before #267 came from the clamp after the solve and
are smooth now.

**Hold-out gate (#161).** 12 frozen pairs, `backlog/claude/280/holdout/`. Against the plain TIN: **MET** (shape 0.918, interval 0.837 to 0.982, worst depth cell 1.012; the product before had 0.915). Against the product of master
(`fb59bcdb`, without #270 and #280): **NOT MET**, no difference (1.003, interval 0.981 to 1.025; worst depth cell 1.018). No chart worse by more than 5%: GR4APP12 better by 5%, JP44MONC worse by 5%, JP34NC8G by 4%. The isobath drawn again bends less on all 7 charts and falls into 387 pieces
instead of 398.

**Hidden soundings.** 16 charts, against the same master. Better by more than two standard errors on 8T62B201 (1.612 -> 1.556 m), JP44MONC and US5BALAF; worse on NO5D1211 (2.886 -> 2.982 m, 0.096 +- 0.044), where the largest error on the deep side falls from 7.7 to
5.9 m. The rest is within two standard errors.

**Time.** The new solves take 17 s on AU439145 and 17 s on NO3B1208, of 117 and 160 s for the whole build on a shared machine.

**Rejected.** The cut alone: a flat floor with a sharp edge. An active set solved by turns: went round in circles on 3 of 25 charts. Leaving the insides of open lines alone in the new solve: held down in one place the spline swung up in the
next, 69 m into a basin of NO3B1208.

**Known loss.** The levels around a vertex still come from its first guess (#271); the solve hides the steps, not the wrong level.

**Public source.** Jacobson, Baran, Popovic & Sorkine (2011), *ACM Trans. Graph.* 30(4), bounded biharmonic weights; Jacobson, Weinkauf & Sorkine (2012), *Comput. Graph. Forum* 31(5); Dostal & Schoberl (2005), *Comput. Optim. Appl.*
30:23-43, for the solver. The rim as the bound, the order of cut and solve and the rules for yielding are our own.

**Rollback condition.** A survey not used here in whose open water the surface is worse than the spline: turn `limitExtrema` off and reopen #280.

## 2026-12-26 — The main line of a channel goes on into the deeper arm (#281)

**Decision.** In the product by default. At a fork the main line takes the way with the deeper pass, the other ways end on it. An arm between two parts of one bank is a way if it is longer than its mouth is wide. The bed (#258) stays on the middle, the surface does not change.

**Equal passes** (within 0.5 m + 1 %, CATZOC A1). Where the channel has an open end the line stays in it, because the channel goes on past the known data and its length is not known. It stays also where the rest of the channel is no longer than wide. Otherwise the longer way is the main one; an arm with an open end counts as longer than any closed way.

**What it gave.** Lines change on 7 of 27 charts and on US5AK1NB, where the line now leads to the entrance. Deeper arms left aside 15 -> 14, `slope` 34 -> 35.

**Rejected.** The longer way at every equal pass: lines turned into corners at the ends of channels.

**Public source.** Prasad (1997) for the chordal axis, Favalli & Pareschi (2004) for the deepest pass, Wu, Yin & Li (2019) for strokes through junctions. The length over which passes are compared and the rules for equal passes are our own.

**Rollback condition.** A chart where the line leaves a channel for an arm that a survey shows to be shallower.

## 2026-12-26 — One page of surface rules; the author's rules on soundings, open isobaths and the naive surface (author)

**Decision (author).** `docs/SURFACE_RULES.md` is the one list of what the surface must do and stands above this log where they differ.
New in it: only banks and pits stand out at soundings, and nothing is a spike; a bank or a pit needs an isobath that goes round it at
least partly, not a closed one; the landform classifier (#251) is the one place that names them; the naive surface is never a bar;
mesh sizes follow the chart.

**Why.** The rules were spread over 145 entries here, tickets and `JOURNEY.md`. #267 pulled soundings out into spikes, #280 took most of
it back, and no test noticed, because the rule was written nowhere. "Partly surrounded" (2026-06-22) had turned into "closed" in the
classifier tests. The classifier was built and no product code calls it.

**Evidence.** `backlog/new/289_only_banks_and_pits_stand_out_at_soundings.md`. No code changed.

**Rollback.** None needed.

**Added the same day (author).** Classification is a stage before the surface: chart, forms, surface. Channels, banks and pits are found
once and every later step reads the result (rule S7, #289).

## 2026-12-26 — Even mesh, faces bent when a result is made, water up to the shore (#288)

**Decision.** In the product by default. (1) Free vertices are as dense as the soundings around ask for, six cells to their spacing, twice
as fine at the top of a bank and the bottom of a pit, nowhere else. (2) The TIN keeps its vertices and gets a slope at every corner; a
face is a reduced Clough-Tocher patch. `baryDepth` is the one reader of depth. `drawTin` makes flat triangles for one result and throws
them away; slicing a curved TIN as a flat one is an error. The mesh itself is not split (author). (3) A face is left out of the solve only
if it is land or has a corner on a quay, whose top is no bottom. A face that touches the shore is water. Beside a quay the reference depth
is that of the nearest vertex off it (2026-06-20). `shoreFaceMask` is left to routing alone. (4) The rim of the triangulation is no charted
line and gets cells too. (5) The tension length is twice the spacing of the soundings. (6) An area dredged to one depth bounds the
bottom from above only: that is its least depth. (7) A free vertex that lies on a link of a channel bed goes. (8) The old `clough-tocher`
surface method (#229: `c1_surface`, `c1_contour`, `--c1-*`) is gone: one surface, one way to slice it. `SurfaceMethod::CloughTocher` of the
diagnostic estimator is another thing and stays. (9) A patch that shows a new top or bottom, drawn as the product draws it, gets gentler and
in the end is the plain triangle. (10) The result does not depend on the order of the objects in the chart: middles are rounded to even,
ties go by place, and free vertices are numbered along a Morton curve.

**Why.** Every shore face used to count as land, by one corner alone, so between the shore and the first sounding there was no surface but
long flat triangles. A flat facet breaks an isobath at every edge.

**Folds of #065.** Slopes match across every free edge up to the rounding of the grid. Large breaks came only from needles on the rim, so
those stay flat. A slope that would carry a patch past a charted level is made gentler; depths are never clipped.

**What it gave.** Turns of 1 m isobaths over 10 m chords in open water, over 30/60/90 degrees, master -> now: US5AK1NB 1779/196/44 ->
370/37/7, US5VDZGF 4117/314/43 -> 1422/54/6, NO5D1211 1245/130/34 -> 325/29/6, AU5HIN01 779/146/34 -> 586/109/16, JP44MONC 3374/532/112 ->
1112/163/49. One sounding in eight hidden: tension length of one or two spacings, mean error within 0.5 % on four charts, so
`verif_v2_dredged_channel_axis_recovers_maintained_depth` decided for two.

**Cost.** Build and slice, master -> now: US5AK1NB 2.7 -> 5.7 s, JP44MONC 9.2 -> 21 s; processor time 5.2 -> 12.8 s and 18 -> 47 s; memory
175 -> 380 MB on JP44MONC. The largest item is the solve inside bounds: its operator runs by rows on up to eight threads, in chunks of a
fixed size, so the numbers do not depend on the cores. `.iso` 2.5 to 4 times as large.

**With the restored isobaths of #292.** They are in the chart before the mesh is made, so the density, the water up to the shore and the
rim take them as isobaths: on five charts the surface is bit for bit that of the same chart with those lines charted. The drawn surface
keeps their mark and their lower confidence. Same count, master with #292 -> now, turns within 20 m of a restored line apart: US5AK1NB
1792/204/49 -> 371/36/7 in open water and 50/10/6 -> 30/7/4 at restored lines, JP44MONC 3357/530/115 -> 1101/165/48 and 108/41/14 -> 94/19/4.

**Rejected.** Exact cotangents and a free edge (Stein, Grinspun, Wardetzky & Jacobson 2018) for the solve: exact on a plane, but on real
charts the surface runs away past the last soundings (JP44MONC 1130 -> 100320 turns over 30 degrees; hidden soundings 0.62 -> 2.85 m). The
slope of the charted triangles as a condition on the edge: within noise on charts, and US5AK1NB turns more at the rim. Biased random
insertion order in the triangulation: no faster. Rings of cells round soundings (rule M4). Splitting the mesh for good: the same lines, twice the memory.

**Open (#294, #295).** The solve levels off towards the edge of the data. On a tilted plane with soundings 83 m apart it is up to 0.64 m off near the rim,
between two soundings 3.4 m apart in depth; bending the faces adds nothing to that. Where a bottom is flat at exactly the level of an isobath, the isobath draws the outline of the flat (NO5D1211 near 250, 1050).
More saddles than before lie on a level. On JP44MONC the limiter fills hollows inside dredged
areas, and two vertices end up to 0.74 m shallower than the charted least depth. A chart with soundings on an exact grid has more than one Delaunay
triangulation, and turned by a right angle it may get another one.

**Public source.** Clough & Tocher (1965); Kosinka & Cashman (2015) and Speleers (2010) for the reduced patch; Max (1999) for the slopes;
Schumaker & Speleers (2010) for keeping bounds; Ruppert (1995) and Shewchuk (2002) for the mesh; Mücke, Saias & Zhu (1999) and Morton (1966) for its order; IHO S-57 for DRVAL1.

**Rollback condition.** `--tension-no-curved` gives the flat faces back.

## 2026-12-28 — One ODT relocation after channel-bed insertion (#259)

**Decision.** Keep one constrained ODT relocation pass after channel-bed insertion and before the normal
bed reference and depth solve. The pass moves only non-bed, non-fixed vertices in bed-adjacent triangles.
All vertices of the actual constrained-edge pieces remain fixed, including computed vertices where an
original chart/restored-isobath/M3 segment was split. The bed line stays in place and the regular solve
and depth clamps still determine computed depths. This is a correction to the default `channelBeds=true`
execution path: it changes no parameter default, but may change free-node XY and the resulting depths.

**Rules touched.** M1 (remove the measured long-thin cell), D1 (preserve original chart nodes), D2 (do not
pin computed depth), C1/C2 (keep the channel bed and its topology), and J3/J5 (repair the visible worst
smoothness breach before judging depth accuracy). The focused production-path and constraint regressions
are in `tests/channel_bed_test.cpp`.

**Measured result.** On the matched US5LMOEE 0.6/9 replay, the selected display-face gradient magnitude
fell from 0.7228 to 0.0363 m/m and the old seam's normal turn fell from 35.758 degrees to effectively
zero. The chosen spike disappears in the matched frame. Same-XY cross-section samples 20 m to either
side changed by +0.608 m and −0.257 m, respectively; those are substantive local effects, not a claim of
improved depth accuracy. Four off-channel control samples changed by 0 to 0.0011 m. Residual channel
facets remain. Reproducible geometry, hashes, parameters, controls and frame are recorded in
`data/demo259/luna_surface_diagnosis_v1/SURFACE_FIX_REPORT.md` and `replay_provenance_0p6_9.json`.

**Hold-out status.** No new frozen #161/#167 corpus result is claimed for this local repair. J5 says the
hold-out does not block a change that removes an established smoothness breach; this decision is not a
promotion of a new surface method or a depth-accuracy claim. A corpus hold-out is still required before
any broader promotion. The existing #262 gate and its earlier reports measure previous code and are not
presented as evidence for this revision.

**Rollback condition.** Revert the post-bed pass if a same-parameter replay restores the selected wedge,
if any original or hard-constrained vertex moves, or if C1/C2 invariants fail. Before promoting any
broader surface behavior, run the frozen #167 hold-out on the candidate and compare against the product
before this change under its published shape and guard rules.

**Public source.** ODT vertex smoothing uses the existing citation in the 2026-12-06 `tension_surface`
decision: Chen, L. & Xu, J. (2004), “Optimal Delaunay Triangulations,” *Journal of Computational
Mathematics*, 22(2):299–308. No new method or source is introduced.

## 2026-12-29 — #264: solve wet quay sides on the TIN

A typed quay remains an exact constrained line in the planar CDT. Cut the final mesh along it,
keeping one copy of a contact for each incident side, then apply the existing tension energy to
the wet faces. An inferred foot is a free vertex with a soft depth target. The signed area tests
and the ordinary even-odd polygon rule evaluate the chart area on the water side of the breakline.
Dredged minima are lower bounds only at the quay. Charted sounding and isobath contacts retain
their original depths. Unresolved water faces have no output depth. The GLB and service viewer
add the vertical faces after tessellation. Depth areas and dredged areas retain their respective
source types per the [IHO S-57 encoding guidance](https://iho.int/uploads/user/pubs/standards/s-57/S-57%20Appendix%20B.1%20Annex%20A_Ed%204.4.0_FINAL.pdf).
The product default method and parameters are unchanged. [Acceptance evidence](reports/264_VERTICAL_QUAYS.md).

## 2027-01-01 — #319: advisory S-101 contour-only base cell

Use S-101 2.0 Annex B and S-100 5.2 Part 10a for a standalone ISO 8211 base
cell. The derived cell has DataCoverage, WGS84 CRS and DepthContour features.
The curve's SpatialQuality uses qualityOfHorizontalMeasurement = 4
(approximate). The feature's information.text identifies the computed line and
carries the mean, minimum and evidence class of each edge in vertex order.
These model scores are dimensionless confidence, so they do not belong in
QualityOfBathymetricData, CATZOC or an uncertainty in metres. Information is
repeated in groups up to the catalogue's 300-character text limit.

The output is an unsigned standalone GIS overlay. The local test producer
string 0TST and FOID agency 0 make no claim to a registered IHO producer.
Base edition 1 and the fixed profile reference date 20270101 make exports
repeatable. DataCoverage uses nominal display denominators 12,000, 22,000
and 45,000. These describe display, with no survey compilation scale asserted.
The base cell embeds the advisory title. The sparse chart carries no buoyage
classification or chart/survey datum code, so the overlay leaves those claims
to the original chart. A full ENC also requires a skin of the earth, coverage
for its navigational system of marks and an exchange set. Inventing those
features would misrepresent this product and could obscure the original.

Each coordinate is rounded once at the required 10^7 factor. Check proper
crossings on the resulting integer segments with exact predicates. Stop at
junctions when assembling curves, retain every noncollapsed edge and share the
endpoint of each record split. Stretches that round to one point are counted
at export. This boundary has no input to surface construction or contouring.

Sources: [S-101 2.0, §§4–5, 10–11 and Annex B](https://metanorma.github.io/iho-s-101/documents/2.0.0/main/document.html),
[S-101 2.0 Feature Catalogue and DCEG](https://registry.iho.int/productspec/view.do?idx=214),
[S-100 5.2 Part 10a, §§4–7](https://iho.int/uploads/user/pubs/standards/s-100/S-100_5.2.0_Final_Clean.pdf),
and [IHO Producer Code Register](https://registry.iho.int/producercode/list2.do).
The IHO's [2.0 test cell DS0001](https://github.com/iho-ohi/S-101-Test-Datasets/tree/main/S-101_Test_DataSets/cells/101AA00DS0001/10)
was used to check that C2IL includes the coordinates of the nodes referenced by PTAS.

## 2027-01-01 — #320: native advisory S-57 cells and chart portrayal

The S-57 export reuses the S-101 transfer through GEOREF and the same ISO 8211
record framing. Edition 3.1 Part 3 defines the binary chain-node representation.
Encode DEPCNT with VALDCO in metres and QUAPOS = 4 on each edge. A repeated
endpoint is stored once as a connected node. Use INFORM to retain each edge's
mean and minimum confidence rounded to percentage points and its evidence
class. Split into stretches of at most 24 edges to keep INFORM within 300 bytes.
Refuse base cells exceeding 5 MB. M_COVR describes extent, M_QUAL carries
unassessed CATZOC, and M_NSYS explicitly leaves MARSYS unknown. Uniform areas
of authoritative depth or buoyage would misrepresent the data.

OpenCPN 5.12.4 selects a regular numbered-usage base cell in an overlapping
quilt. Its overlay path expects a third filename character of L or A, which
is outside the marine ENC filename rule. Its DEPCNT portrayal consumes
feature-level QUAPOS, while S-57 assigns that attribute to the vector edge.
Retain the marine name and spatial quality. For the S-101 proof, convert NOAA
to S-101 first so EncDotNet.S100 composites both through the same Part 9 path.

Sources: [S-57 3.1 Part 3](https://iho.int/uploads/user/pubs/standards/s-57/31Main.pdf),
[Appendix B.1](https://iho.int/uploads/user/pubs/standards/s-57/20ApB1.pdf),
[Use of the Object Catalogue, §5.2](https://iho.int/uploads/user/pubs/standards/s-57/S-57%20Appendix%20B.1%20Annex%20A_Ed%204.4.0_FINAL.pdf),
and [OpenCPN 5.12.4 overlay selection](https://github.com/OpenCPN/OpenCPN/blob/Release_5.12.4/gui/src/s57chart.cpp#L2496)
and [contour styling](https://github.com/OpenCPN/OpenCPN/blob/Release_5.12.4/libs/s52plib/src/s52cnsy.cpp#L809).

## 2026-12-31 — #322: standard Inland ENC overlay naming for S-57 export

Use the S-57-based Inland ENC 2.5 overlay profile by default for
`--format s57`. The third filename character changes from marine usage 5
to Inland overlay A. The five-character stem is alphanumeric, and the
eight-character identifier and extension match DSID.DSNM. DSID.INTU = 174
declares the range 4–6 for the nominal 1:12,000 detail cell. PRSP = 10 and
PRED = 2.5 identify Inland ENC. Use group 2, ATTF lexical level 1 and
`m_nsys` with unknown `marsys`. Keep the advisory test identity. The
historical Inland 2.1 overlay used L. Bathymetric Inland ENC has a separate
B filename profile and product code 200.

Stock OpenCPN 5.12.4 quilts the A cell together with NOAA, while the
numeric marine cell obscured its underlying chart in #320. GDAL verifies
all contour geometry at the transport precision and the spatial QUAPOS.
If the Inland profile regresses chart coverage or independent readback,
restore the #320 marine profile until the receiver issue is resolved.

Keep QUAPOS = 4 on the vector edge. S-52's contour procedure uses spatial
quality, and OpenCPN's SENC writer forwards it only for points. Its
contour rule checks object attributes and draws the exported curves solid.
The stock portrayal and the two controls are recorded in #322.

Sources: [Inland ENC 2.1 §5.6.3](https://www.danubecommission.org/uploads/doc/publication/STANDARD/Inland%20ECDIS%202008/Inland%20ECDIS%202008%20FR.pdf#page=100),
[ES-RIS Annex 1 §§2.1, 5.6.3, 6.3.2 and Annex 3](https://www.cesni.eu/wp-content/uploads/2024/12/ES_RIS_en_annexes_1_to_4.pdf),
[Inland ENC encoding guide §B and §C.1.3](https://ienccloud.us/ienc/products/files/documents/Inland%20ENC%20Encoding%20Guide%20-%20Edition%202.4.1.pdf),
and [IHO S-52 Presentation Library, contour procedure](https://docs.iho.int/iho_pubs/draft_pubs/PresLib_e4.0.0/Part_I/S-52_PresLib_e4.0.0_Part%20I_Redline.pdf#page=148).
