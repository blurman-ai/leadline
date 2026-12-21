# 231 — Source isobaths as interpolating curves instead of polylines

> **Parked 2026-12-21 (product push): experimental `--curved-source-isobaths` R&D paused while shipping v1 product.**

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
except at man-made structures (piers, quays, dredged areas, basins), recognized even without a chart
attribute, and at sheet cuts?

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

Shapes that stay as they are (author, 2026-12-18): **man-made structures stay man-made** — piers, quays,
breakwaters, dredged berths, basins, canals — **even where the chart carries no attribute for them**. They must be
recognized from the geometry, and the coastline and the lines next to it probably need their own rules (e.g.
straight runs, right-angle turns, parallel offsets, rectangular protrusions, closeness to a quay or wall).
Chart edge and clip cuts also stay. A corner rule by turn angle alone was not the author's requirement (it was
added in the first draft of this ticket) and the measurement below refutes it.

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

## Step 1 result (2026-12-18)

Tool: `tools/isobath_curve_probe` (lab target; `isobath_curve_probe a.chart ...`). Corpus: the 24 charts of
`data-local/crossband_typed_194/` (legacy duplicate excluded), all positive contour levels, 654 063 source
vertices. Curve: centripetal Catmull–Rom (Barry & Goldman 1988; Yuksel, Schaefer & Keyser 2011, CAD 43(7)).
Raw output: `data-local/r231/probe_all.txt` (not committed). Floating geometry; lab measurement only.

**1. Vertex decimation (distance of the dropped original vertices, curve vs straight).**

| keep every | charts where curve mean is lower | p90 lower | max not worse | curve / straight mean, median (range) | dropped vertices where curve is worse |
|---|---:|---:|---:|---|---:|
| 2nd | 24 / 24 | 24 / 24 | 20 / 24 | 0.60 (0.38–0.79) | 23 % |
| 3rd | 24 / 24 | 24 / 24 | 22 / 24 | 0.64 (0.43–0.74) | 25 % |
| 4th | 24 / 24 | 24 / 24 | 19 / 24 | 0.68 (0.48–0.80) | 27 % |

Absolute gain follows the vertex step: on dense charts (step p50 4–10 m) tenths of a metre; on coarse ones
(GR3CFQQK, US3EC08M, NO3B1208, step p50 27–99 m) a gain of 2–6 m in mean at k = 2. Where the curve's single worst
sample is worse (GR4APP12, JP34NC8G, US3EC08M, GR3CFQQK), the straight error at that sample is already
100–400 m: decimation dropped the tip of a narrow hairpin, which neither form can recover.

**Corner rule by turn angle: not supported.** Binned by the turn at the span ends, the curve stays better at
sharp turns too: at k = 4 and turn ≥ 90° it has the lower mean on all 24 charts (e.g. NO3B1208 39.0 vs 57.5 m,
GR3CFQQK 14.1 vs 21.8 m, JP44MONC 8.3 vs 14.8 m), with the curve worse at only 0–23 % of the dropped vertices.
Natural sharp turns are better served by the curve, so the turn angle is not the criterion. What stays is
man-made shape, recognized from geometry where the chart has no attribute (see above), and the chart edge.
This run curved contour levels > 0 only; the coastline and the lines next to piers were not treated separately.

**2. Turns at the source vertices.**

| | turn > 30° | > 50° | > 90° |
|---|---:|---:|---:|
| polyline (today) | 38 316 | 6 444 | 460 |
| densified curve, at the vertex | 115 | 61 | 28 |
| densified curve, anywhere nearby | 122 | 61 | 28 |

Turn p99 per chart drops from 23–69° to 3–14°. The worst remaining curve turns sit where the source line itself
doubles back over a sub-metre step (shorter source segment 0.01–0.26 m on AU439145, AU5HIN01, JP54NC8J,
NO5E1209, US5BALAD): digitizing micro-zigzags that an interpolating curve must keep. They are invisible at chart
scale; a later step may treat them (not by moving original vertices).

**3. Crossings and bulge.** Spans whose curve crosses another chart line while the straight span does not:
37 of ≈ 660 000 spans (0.006 %): 24 another level, 4 the line itself, 9 land or wall, 0 the same level.
The straight source lines cross nothing. Fallback to the straight span at those 37 spans is enough. Bulge of
the curve off its chord: p50 0.01–2.5 m, p99 0.25–17.6 m, max 130 m (NO3B1208, step p50 99 m).

**Verdict for step 1: positive.** The curve is closer to the chart's own dropped vertices on every chart, removes
~99 % of the vertex corners above 50°, and crosses something in 0.006 % of spans. Not measured yet: soundings on
the wrong side of the level next to a bulge. Next: the author looks at the renders (below), then decides whether the rule is worth changing.

## Visual review (2026-12-18)

The rule in AGENTS.md §2 is **not** changed on `master`. The experiment lives on branch
`exp/231-curved-isobaths`, whose AGENTS.md carries a scoped exception for this experiment only (never to be
merged). There: `scripts/research_231_review.sh` renders ten windows (charted vs curve, plus a zoom at the
sharpest corner) into `gates/231/`, described in `gates/231/GALLERY.md`. The author looks at several charts
and then decides whether bending the rule is worth it.

## Experimental flag in master (2026-12-18, author)

The author liked the curved renders and asked for an opt-in flag in `master`: `--curved-source-isobaths`, off
by default, experimental. AGENTS.md §2 has the matching exception. Method, density guard, adaptive flattening
and the first five product runs are in DECISIONS 2026-12-18 (#231). The US3EC08M rise in unexcused breaks
was traced the same day to vertex count, not curve shape (chord control, DECISIONS 2026-12-18). Still open: the hidden-isobath sites with the flag, the confidence field near new vertices, and man-made
shapes recognized from geometry (piers stay piers even without a chart attribute) with their own rules at the
coastline.


## Measurement status (2026-12-19)

See DECISIONS 2026-12-19 (#231):
- Fixed:
  - the hidden-isobath bench now honours the flag;
  - the insertion and relaxation scale is frozen from the source chart before curving;
  - an opt-in local source spacing replaces the single median link (`--sched-local-scale`).
- Measured: the curve beats the chord at equal vertex count on p95 (12 of 13 sites).
- Not measured yet: a comparison against `off`. It waits on #228 and the relaxer.
