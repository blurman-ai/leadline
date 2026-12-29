# #264 — Vertical quay side in the product surface

## Pipeline and change

The planar CDT owns one XY index and uses the quay line as a constraint. Before #264 it also supplied
the negative depth of the quay top to each adjoining face. The old water reference borrowed a nearby
depth for starting values, but the solver excluded faces touching a quay. The isobath mask made the
same exclusion, the router took the least depth of a triangle and followed the face dual, and confidence
read the planar chart and product depths. Both the CLI GLB and the service viewer rendered the product
TIN. The lab `wall_zdouble` estimated two depths at sample time and did not change the solved topology.

The planar triangulation uses the exact chart grid. After refinement, each incident fan owns its
vertex at the same XY. A dry fan uses the top. For each wet fan the order is an exact charted contact,
DRGARE DRVAL1 on its side, adjacent source soundings, then DEPARE DRVAL1. The area side is determined
by an exact even-odd test beside the directed edge. Dredged and inferred feet enter the tension solve
as free nodes with depth targets. A dredged foot has the charted minimum as a lower bound. Charts
converted before #264 use `DEPARE` for both kinds of area; reconvert the public source to recover
DRGARE priority. This special use of DRGARE is scoped to the author's quay instruction of 28 December.

Contours slice the wet mesh up to the seam. Wall edges break the route graph. Inferred feet and their
incident water cells carry reduced confidence. A fan with no depth evidence is outside the solve and
sampling domain. GLB and web use the same vertical panels, emitted only for supported sides. The viewer
shows a separate line for an unavailable side, and the CLI GLB includes the number of unavailable sides
when present. The legacy Naive comparison retains its planar model.

## Before and after tests

| Rule | Check | Before | After |
|---|---|---|---|
| D1 | Charted sounding and isobath at a quay contact | The dry elevation won on coincidence | The original wet elevation is kept, with the top separate |
| D2 | Inferred quay nodes are in the solver's free range | No wet nodes | Relaxed feet with advisory provenance |
| D3, I3 | The bed and contours are made from the same depth field | The slope rose to the top | The vertical panel is a separate display surface; wet facets are sliced directly |
| I4 | Real-chart caps at 50 m, `dangling_interior_ends`, `isobath_on_land` | 0 and 0 | 0 and 0 in the paired capped runs |
| C1, M1, M3 | Two wet sides, route barrier, shore-strip and direct-edge controls | One shared depth at a quay | Independent 12 m and 7 m sides; route remains disconnected |
| J2, J3 | Between-sounding berth section, x = 150 m | 1.691 / 7.089 / 10.755 m | 12.000 / 12.001 / 12.001 m at 2 / 6 / 10 m |
| J4 | Advisory confidence around computed feet | Product read the old masked strip | Inferred vertices and adjoining water carry the computed class |
| J5 | Blind quay hold-out | See population below | See population below |

The red test was committed separately on the original implementation. A companion test visits both
wet sides of a zero-width, charted hard wall and attempts the route across it. The exact contact test
uses a 6 m sounding and a 5 m original contour at a 12 m dredged berth and separately probes the
unsupported side. The natural-shore tests continue to exercise mesh density and contour shape.

## Real charts

The before and after exports used the original grids and the default tension settings. At a 1 m
interval up to 50 m, there were **0 → 362** exported segment endpoints at the typed quays in RU5NTL01
and **0 → 441** in 8T62B201, measured within 1.5 cm to allow for the geographic export's decimal
precision. The benchmark with a cap of 18,000 initial free vertices and 500 PCG iterations also
returned zero interior breaks and zero isobaths on land for both comparisons.

The specified RU5NTL01 port crop now has contours reaching the quay and still has close parallel
lines and hooks. The strongest measured corner in the final 8T62B201 crop already exists before
the change. Other corners remain near the quay. A diagnostic that averaged adjacent sounding
targets by inverse distance displaced some hooks without removing them. The visual condition of
zero bundles and zigzags remains open. The diagnostic did not change the product.

- [RU5NTL01 before and after](../data/quay264/RU5NTL01-isobath-comparison.png)
- [8T62B201 before and after](../data/quay264/8T62B201-isobath-comparison.png)

RU5NTL01 initially asserted in both versions while proposing a circumcentre outside the integer
grid. The guard now refuses that proposal before quantisation. The original-grid candidate both
densified and exported without the assertion. An additional matched diagnostic divided each
coordinate and its axis scale by a common integer factor, preserving source positions.

The exact coordinate-and-depth check found no missing soundings, isobath vertices or
source spans on RU5NTL01 after the fixes. The first real run exposed 37 isobath contacts with bare
LAND/DEPARE borders whose depths had been overwritten in both products. The original depths now
take precedence. The final 47 incomplete source spans in the capped probe exposed a rounded
chart-line midpoint. Subdivision now uses an exact lattice point when the span has one, and the
check found zero missing spans. The index-based drift check on this chart has recorded a large
false drift since before #264 because restored isobaths reorder the source index.

## Hold-out

The #161 frozen corpus has twelve pairs and no coarse chart with a `WALL QUAY`. In the completed
pairs, the 3,632 matched soundings of JP34NC8G / JP54NC8J give identical records. JP44MONC /
JP54MOND has no overlapping soundings. The full corpus comparison did not finish in the available run. The dedicated quay results below use the final implementation.

The dedicated blind quay run on public cell 8T62BD06 withheld every fifth sounding in
lexicographic (x, y, depth) order. Before either solve, it selected the 149 withheld positions
in a training chart face incident to a typed quay vertex. Positions coincident with the source
were excluded. The default-budget comparison used the original grid and the same proposal guard
on both binaries. All 149 samples returned a depth from both variants.

| Depth guard, metres | Before | After |
|---|---:|---:|
| RMSE | 0.623 | 0.286 |
| Mean absolute error | 0.432 | 0.210 |
| Maximum absolute error | 2.499 | 0.892 |

Both builds reached the PCG cap, and both returned zero original drift, zero interior breaks and
zero isobaths on land. Individual errors can still grow. The largest absolute-error increase
was about 0.850 m at a 1.6 m hidden sounding. The independent smaller-mesh check with the limiter
enabled gave RMSE 0.637 → 0.289 m, with the same 149 matched soundings.

## Reproduce

The artifacts and commands are in the worktree's ignored `data/quay264/`, including the S-57 conversions,
the two film inputs and GLBs, `render_berth.py`, `plot_wall_isobaths.py`, and the hold-out driver
`holdout_probe.cpp.txt` and truth TSVs. The direct source audit is in `original_check.cpp.txt`. The baseline implementation is commit `28733414`. The
film exports use `leadline export <chart> <out_prefix> 1 50 --format glb`. The route CSV also
omits depth and clearance for unsupported quay faces. The missing-side check reported two sides
and six blank advisory face depths on the analytic input without a dry parcel.

## Film

The matched orthographic views and section at x = 150 m are drawn from the actual GLB triangles.
Both exports contain the same synthetic chart, with an explicit dry parcel and a +3 m quay top.
The old chart dialect encodes its 12 m dredged area as DEPARE 12–12. The new dialect uses DRGARE
12–12. The camera, vertical scale, profile and confidence scale match.

- [Before](../gates/259_film_handoff/264_quay_before.png)
- [After](../gates/259_film_handoff/264_quay_after.png)
