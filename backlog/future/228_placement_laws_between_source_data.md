# 228 — Laws for placing free points between the source data

> **Parked 2026-12-21 (product push): modes 0–13 measured (`backlog/glm/228/`) with no aggregate hold-out win; further placement R&D paused while shipping v1 product (#239 audits unused flags).**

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
7 024 → 7 099, JP44MONC 722 → 726), and half of the breaks move more than 200 m. As expected, a new vertex re-triangulates
the band up to the neighbouring isobaths. Experiment 1 should hold the constraint vertices fixed
across variants, or report this spread as its noise floor.

## First experiment and finding (2026-12-19)

Opt-in `--sched-placement-law` modes 1–5 implement the pre-registered arms and the #232 cavity-overlap
criterion (details, commands, full tables and worst-site coordinates in `backlog/glm/228/LEDGER.md`).
Measured on GR4APP12 product x-ray (4096 points), GR4APP12 hidden 100 m (32768) and JP44 hidden 10 m
(16384), equal point count per arm, constraint vertices and surface flags identical.

- Pure shape ranking (modes 1 isotropic, 2 anisotropic along isobaths with aspect 4, 3 cavity overlap)
  loses badly on hidden-isobath positions: GR4 hidden `unexc50` 2 → 11–19 and `ref→rec` mean 75.7 →
  91–128.7 m; JP44 hidden `unexc50` 1 → 4–10 and max turn 76.5 → 97.9–173.6°, worst at the pinned
  exact-level sounding `(9817,14057)` for anisotropic and at the #223 check corner for isotropic/cavity.
  On the product x-ray cavity overlap is the least bad (9 227 vs 9 498 unexcused, −15 loops), but it
  doubles near-degenerate level segments (857 → 2 484) and worsens triangle slivers; the win is small
  and inside/near the #231 vertex-count noise floor.
- **Broken stage found:** the loss is mainly the replaced ranking (height gain → shape violation), not
  the shape point itself. Hybrid modes 4/5 keep the #161/#204 height gate/order and only choose the
  interior point of the selected face by the law: x-ray 9 494/9 491 (unchanged), GR4 hidden `unexc50=2`
  for mode 5 (`recon_br` 96.6 vs 93.3 m), JP44 `recon_br` 143.6/537.6 (base 144.4/520.8). The remaining
  failure is moving points on exact-level sounding plateau faces (new 135° corners at
  `(10136,14784)` / `(10137,14783)`), which belongs to #232's forced-insertion trigger.
- **Candidate law:** height/strip-spanning priority chooses the face; a chart-derived graded shape law
  (small at isobath/sounding source spacing, growing by `placementGrade` to half strip width; isotropic
  or cavity-overlap point) chooses only the position inside that face; keep the centroid on exact-level
  plateau faces until #232. Nothing is promoted; default remains #161. C1 arm waits on #229.
- #151 invariants 0/0 on every law in the new unit test and on every product x-ray run; closed JP44
  10 m loops stayed 0.

## Final research status (2026-12-19)

All work remains opt-in (`--sched-placement-law`, default 0); the registered product default surface stays
`tension` (#170/#172) and was not changed. Full reports are in `backlog/glm/228/` (`LEDGER.md`, `MEASURE2.md`,
`MECHANISM_AUDIT.md`, `HYBRID_FIX.md`, `CRITERION_FIX.md`, `ADMISSIBILITY_PARITY.md`, `HEIGHT_OBJECTIVE.md`,
`STRIP_PLACEMENT.md`, `FORCED_232.md`, `FORCED_232_ITER.md`, `ORDER_QP.md`, `COMBINED_LAW.md`,
`BLIND_HOLDOUT_MODE12.md`, `SOURCE2_SKELETON.md`, `WRINKLE_SEPARATING.md`).

- Implementation/mechanism: P1 insertion with barycentric heights is locally surface-invariant; on the live
  curved TIN the effect comes through Lawson flips, future insertion history, non-barycentric profile heights,
  and local QP relaxation. Local QP relaxation is order-dependent; `--sched-post-loop-height` gives an
  order-independent global tensioned-biharmonic QP (max |Δz| = 0 across starts), after which mode-9's GR4
  hidden-100 loss remains intrinsic to its final vertex set/triangulation.
- Point laws: pure shape ranking (modes 1–3) loses hidden-isobath quality and breeds near-edge slivers.
  Cavity-overlap point choice is the best shape source but must stay behind height-ranked face ordering.
  Guarding the point against centroid child shape (mode 7) removes 87–93% of sliver growth; centroid
  admissibility parity (mode 8) changes almost nothing (0 insertions except 1 on JP44). A height-sampling
  guard (mode 9) restores GR4 hidden-100 full `unexc50` to 34 and nearly baseline slivers but remains mixed.
  Restricting moves to near source data / centroid mid-strip (mode 11) recovers most GR4 hidden-100
  `recon_br` (93.54 vs mode9 95.31 vs baseline 93.37) with parity on 30 m/JP44; skeleton source (mode 6) is
  neutral-to-mildly-negative; steepest-descent sampling was too sparse to implement.
- Combined and blind gate: mode 13 = near-source mode 11 + forced plateau mode 12 preserves both effects but
  gains nothing over their sum. Blind #167 hold-out gate on 12 frozen pairs: mode 0 and mode 12 both MET
  (`shape_geomean 0.9582/0.9583`, guard `0.9912`), paired mode12/mode0 `1.0002` CI `[0.99998, 1.00048]`
  includes 1.0, forced fires on 7/12 pairs; no aggregate win over mode 0. `mode 12` remains a narrow opt-in
  fix for exact-level plateau corners (JP44 hidden check true corner 74.68°→47.73°, CLI crop gate PASS).
- Answer: height/strip-spanning priority (#161/#204) chooses the face; a shape point (or none) may only be
  chosen inside it with chart-derived grading and guards. No placement-law promotion; keep experimental modes
  opt-in.
- C1 arm (`C1_ARM.md`, `backlog/glm/229/LEDGER.md`, opt-in `--surface clough-tocher`): the C1 prototype works
  (exact source contours, crease at source isobaths, range-restricted gradients, cubic contouring; #065 folds
  traced to the legacy wrapper and absent in the C1 path). The P1 answer does not simply carry over: JP44
  hidden P1 mode 12/13 gives crop PASS `0/42.05°`, while C1 mode 12/13 gives `unexc50=5`, max `166.87°` near
  the check sounding; GR4 hidden 30 m (forced 0) keeps the P1 order; C1 x-ray GR4 is +188 unexcused vs P1,
  JP44 is −219. Default remains `tension` (`--sched-placement-law 0`); C1 stays an opt-in prototype.
  Blind promotion of any candidate needs a new hold-out report + DECISIONS entry.
