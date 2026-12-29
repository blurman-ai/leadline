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

The default chart exports and the capped probes retain source geography. The capped probe used at
most 18,000 initial free vertices, 500 PCG iterations, 1 m isobaths and a 50 m ceiling. RU5NTL01
initially hit the working grid assertion in both product versions while constructing a circumcentre
outside the grid. The matched diagnostic divided each integer coordinate and its axis scale by their
common integer factor, preserving every source position. The wet contour invariants both read zero
on RU5NTL01 and 8T62B201 in the paired capped runs. The plots also show residual sharp turns near
wall corners, so the visual criterion requires further checking.

## Hold-out

The #161 frozen corpus has twelve pairs and no coarse chart with a `WALL QUAY`. A dedicated blind
quay check with public cell 8T62BD06 withheld every fifth sounding in lexicographic (x, y, depth)
order. Before either solve, it selected the 149 withheld positions in a training chart face
incident to a typed quay vertex. Positions coincident with the source were excluded. Both variants
were scored at the same positions. An initial diagnostic with the same reduced mesh budget and the
extremum limiter disabled measured RMSE 0.708 → 0.293 m, with 149/149 depths available in both
variants. The full runs are recorded separately.

## Film

The matched orthographic views and section at x = 150 m are drawn from the actual GLB triangles.
Both exports contain the same synthetic chart, with an explicit dry parcel and a +3 m quay top.
The old chart dialect encodes its 12 m dredged area as DEPARE 12–12. The new dialect uses DRGARE
12–12. The camera, vertical scale, profile and confidence scale match.

- [Before](../gates/259_film_handoff/264_quay_before.png)
- [After](../gates/259_film_handoff/264_quay_after.png)
