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

## Step 1 — cheap test inside one chart (no surface change)

Two charts of one area at different scales cannot judge this: each is generalized on its own, so their
isobaths differ by tens to hundreds of metres for reasons unrelated to the curve between vertices (author,
2026-12-18). Truth has to come from the same chart. **Vertex decimation:** keep every k-th vertex of a source
isobath, rebuild the span between kept vertices as a straight segment and as a curve, and measure the distance
to the dropped original vertices. Same chart, same cartographer, same generalization. Run it over all levels of
several corpus charts, k = 2..4, and report per chart, per level and at the worst sites.

Note: the hidden-isobath bench (`crossband_bench --holdout`) already compares against the coarse chart's own
hidden isobath: REF is byte-identical whether `--truth` is JP54MONC or JP44MONC itself. The truth chart there
feeds the other axes, not the hidden-isobath reference.

**Probe (2026-12-18, one window, JP44MONC 10 m, 2 lines, 251 vertices, median step 19.3 m, centripetal
Catmull–Rom):** distance to the dropped vertices, straight vs curve, mean / p90 / max in metres —
keep 1/2: 2.1 / 5.4 / 21.2 vs **0.9 / 2.6 / 11.6**; keep 1/3: 4.2 / 8.0 / 81.4 vs **2.5 / 4.1 / 65.8**;
keep 1/4: 6.2 / 15.2 / 71.1 vs **4.2 / 11.1 / 50.8**. The curve is about 1.5–2 times closer, but in absolute
terms the gain is metres, against 100–200 m hidden-isobath errors. So the case for curves is not the position of
the source isobath. It is the removal of corners at its vertices, which hurt the smooth surface (#229) and the
look of the isobath. Step 1 should therefore also measure the turn angles at source vertices, before and after.
The probe is too small to decide: one window, one level.

Curve family: interpolating, without cusps or self-intersections (e.g. centripetal Catmull–Rom; cite the
source in DECISIONS when used). Approximating schemes are out: they move original vertices (DECISIONS: the
Loop / Catmull–Clark rejection). Fall back to the polyline locally when the curve crosses anything.

Corners that stay: man-made objects visible in S-57 (piers, DRGARE, harbour basins, canals), chart edge and
clip cuts, and sharp turns at dense vertices, with the threshold derived from the local vertex spacing rather
than chosen per chart. Record how many corners each rule keeps.

**Useful answer:** is the curve closer to the dropped original vertices than the straight segment, by how
much, where it hurts (bulges, crossings), how much it reduces the turn angles at source vertices, and with which
corner rule. If it is not closer, close the ticket.

## Step 2 — only after step 1 is positive and the author decides on AGENTS.md §2

Behind a flag: densify the source isobath along the curve with constrained vertices at the exact level, then
measure the product x-ray (#207) and the hidden-isobath sites with the #151 invariants. With C1 (#229), set the
vertex gradient across the curve tangent and measure how much the crease across the isobath shrinks. Open
follow-up, not part of this ticket: holding the isobath within a tolerance, or contouring the curve directly,
which would remove the zero-gradient conflict entirely.

## Why it matters

It removes the cause of the terrace / crease trade-off in #229 and of the corner kinks at source vertices,
instead of patching them in the surface. Related: #227 (normals at source data), #228 (placement), #229 (C1).
