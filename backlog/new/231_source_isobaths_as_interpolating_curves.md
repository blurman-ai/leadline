# 231 — Source isobaths as interpolating curves instead of polylines

- Stage: 4 product surface (research, then an author decision)
- Module: INGEST / chart model; affects INTERPOLATE (#229) and contouring
- Depends on: an author decision on AGENTS.md §2 ("never resample or smooth real charts") before step 2
- Complexity: medium (step 1), hard (step 2)

## Question (author, 2026-12-18)

A source isobath is stored as a polyline, but the cartographer drew a smooth line. The polyline is the encoding:
the vertices are data, while the straight segments between them are an assumption, just as a curve would be.
Keeping these polylines as exact constraints works against every smooth method we use. A biharmonic (thin-plate)
solve has a corner singularity at each bend of its Dirichlet data. A C1 patch that must hold a bent polyline
exactly is forced to zero gradient at the vertex (a terrace), which is why DECISIONS 2026-12-18 allowed a crease
across the source isobath. Should source isobaths become interpolating curves through their original vertices,
except at real corners (piers, dredged areas, basins, sheet cuts)?

## Step 1 — cheap test on independent truth (no surface change)

Use chart pairs of one area at two scales (JP44MONC coarse vs JP54MONC fine, and at least one more pair from the
corpus). For each level the two charts share, replace the coarse isobath by an interpolating curve through its
vertices and compare both forms against the fine-chart isobath of the same level:
- distance to the fine isobath, polyline vs curve (mean / p95 / max, per level and per worst site);
- where the curve bulges past the polyline and whether the fine chart supports or refutes the bulge;
- crossings with another isobath, the coastline or a sounding on the wrong side of the level.

Curve family: interpolating, without cusps or self-intersections (e.g. centripetal Catmull–Rom; cite the
source in DECISIONS when used). Approximating schemes are out: they move original vertices (DECISIONS: the
Loop / Catmull–Clark rejection). Fall back to the polyline locally when the curve crosses anything.

Corners that stay: man-made objects visible in S-57 (piers, DRGARE, harbour basins, canals), chart edge and
clip cuts, and sharp turns at dense vertices, with the threshold derived from the local vertex spacing rather
than chosen per chart. Record how many corners each rule keeps.

**Useful answer:** is the curve closer to the fine-chart isobath than the polyline, by how much, where it hurts,
and with which corner rule. If it is not closer, close the ticket.

## Step 2 — only after step 1 is positive and the author decides on AGENTS.md §2

Behind a flag: densify the source isobath along the curve with constrained vertices at the exact level, then
measure the product x-ray (#207) and the hidden-isobath sites with the #151 invariants. With C1 (#229), set the
vertex gradient across the curve tangent and measure how much the crease across the isobath shrinks. Open
follow-up, not part of this ticket: holding the isobath within a tolerance, or contouring the curve directly,
which would remove the zero-gradient conflict entirely.

## Why it matters

It removes the cause of the terrace / crease trade-off in #229 and of the corner kinks at source vertices,
instead of patching them in the surface. Related: #227 (normals at source data), #228 (placement), #229 (C1).
