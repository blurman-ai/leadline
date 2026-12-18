# 228 — Laws for placing free points between the source data

- Stage: 4 product surface (research)
- Module: INTERPOLATE (scheduler)
- Depends on: DECISIONS 2026-12-18 (free points between chart data by spacing laws)
- Complexity: hard

## Question

Where between contour vertices, constrained contour edges and soundings should free points go, and at what
distance from them, so that the triangulation carries smooth isobaths? The laws must be derived from the
chart (strip width, contour link, sounding spacing), not chosen per chart. Compare at equal budget.

Sources the author put in scope (2026-12-18), none established:
- splitting fans of long thin triangles at a source isobath (Ruppert 1995; Shewchuk; this project's
  off-centre sliver insertion of 2026-06-22);
- medial-axis (skeleton) points between neighbouring isobaths (Thibault & Gold 2000; Dakowicz & Gold 2001);
- points on lines of steepest descent between isobaths (Gousie 1998);
- the residual sharp turn of an isobath after relaxation as the next candidate.

Merged into this ticket on 2026-12-18 (read them as evidence, not orders): #059 (catalog of fixes for
invalid flat triangles), #090 (error-driven placement: argmax departure from P1), #139 (bed nodes between
the chart data; its L0 instrument falsified the "bridge faces" premise), #223 (exact-level soundings with no
free node near — a placement defect). Parked and related: #118 (bed lines in channels).

## Why it matters

The scheduler ranks candidates by height gain only; triangle shape is not a criterion (#223 shows a defect
no height relaxation can reach). The regular `tension` seeding is not the placement model (DECISIONS
2026-12-18).

## Useful answer

For each source: where it helps or hurts the worst sites of the #207 x-ray and the hidden-isobath sites,
at equal budget, with the mechanism. A proposed placement law with its derivation from chart quantities.

## Check site from #223 (2026-12-18)

JP44MONC hidden 10 m, frozen #216 command: after the #223 contour tie fix the line still turns 76.5° at the
`z = 10.0` sounding `(11136.15,11839.27)` (target `< 50°`). The corner is in the piecewise-linear level set:
the sounding sits between two long edges and no free vertex is near it. A placement law that puts free points
near exact-level soundings should round it. Numbers: `backlog/glm/223/LEDGER.md`.


## Working hypothesis and first experiment (author discussion, 2026-12-18)

**Hypothesis.** Free points are not inserted to make the surface smooth: on a C1 surface (#229) a point whose
height comes from the spline adds nothing. They are inserted for two reasons:
1. **Shape.** Every triangle should have bounded angles, without near-180° angles, flat triangles on one
   isobath, or edges across a ridge or a valley. Size grows smoothly away from the source data. The gap
   between isobaths (hundreds of metres) being much wider than the vertex step along an isobath (20–50 m)
   is closed by graded insertion: small triangles at the isobath that grow towards the middle of the strip.
   Quality refinement with an angle bound gives such grading at a point count of the order of the boundary
   vertex count, not area / step² (Ruppert 1995). A dense uniform fill is excluded (DECISIONS 2026-12-18).
2. **Information.** In the middle of a strip a free point carries a height the vertices do not contain
   (thalweg, slope, flat floor), set by relaxation under the geomorphological rules (#227).
The heights of all free points come from relaxation, never from the spline. Points near an isobath mostly
serve the patch geometry; points mid-strip carry the shape of the terrain.

**Open question — isotropic or elongated along the isobaths.** For a smooth surface at equal point count,
triangles elongated along the direction of low curvature (along the isobath) usually interpolate more
accurately than isotropic ones (D'Azevedo & Simpson 1989; Shewchuk 2002, *What is a good linear finite
element?*: small angles are harmless to the gradient, large angles harm it). On C1 patches with estimated
gradients, isotropic triangles may be more robust against overshoot. Do not pick in advance.

**Experiment 1.** On 2–3 sites (include the JP44 hidden 10 m check site above and one GR4APP12 strip),
**at equal point count and on the same surface**, compare:
- (a) graded, angle-bounded, near-isotropic insertion (Ruppert-type quality refinement, size growing away
  from the source data);
- (b) anisotropic insertion elongated along the isobaths (no large angles, small angles allowed);
- reference: the current scheduler at the same budget.
Run each on P1 and, once #229 has a working C1 path, on C1. Measure against independent truth: depth error
and hidden-isobath position (`ref→rec`), plus isobath shape (`unexc50`, `maxUnexc10`, closed loops) and
the #151 invariants. Record per arm the point count, worst angle and the mechanism at the worst sites.
Expected outcome: which triangle shape to target in the placement law, and whether the answer differs
between P1 and C1.

## Evidence from #231: the surface depends on collinear constraint vertices (2026-12-18)

Adding vertices on the straight chords of the source isobaths (geometry unchanged; the #231 chord control) moves
unexcused product breaks by −55 … +75 per chart (US3EC08M 609 → 664, NO5E1209 1 427 → 1 372, GR4APP12
7 024 → 7 099, JP44MONC 722 → 726), and half of the breaks move more than 200 m. The same chart geometry gives a
different surface when it is triangulated differently. Experiment 1 should hold the constraint vertices fixed
across variants, or report this spread as its noise floor.

