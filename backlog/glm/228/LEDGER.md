# LEDGER — #228 placement laws between the source data

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Frozen inputs: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw runs: `tmp/228_baseline/` in the worktree (not committed).
> Product default unchanged (#161): all laws are behind `--sched-placement-law` and off by default.

## What was built (opt-in, experimental)

`SchedulerParams` gained four off-by-default fields (`--sched-placement-law`,
`--sched-placement-angle`, `--sched-placement-aspect`, `--sched-placement-grade`). The canonical surface
param hash moved only because the declared parameter set grew:
`canonicalHash f8b333b93f92c587 -> d28a17f12a4048f5`; tension hash `1ca5e29abb91d0cf` unchanged.

Target-size law read from chart quantities (`insert_generators.cpp`, `lawScaleAt`):
`h_base = min(local contour link or #231 local source spacing, median cartographic sounding spacing)`;
`h(d) = min(0.5 * local strip width, h_base + placementGrade * d)`, where `d` is the world distance to the
nearest chart isobath segment or sounding. `placementGrade = 0.5`, `placementAngleDeg = 140`,
`placementAspect = 4`, matching the pre-registered Experiment 1 values.

Modes:
- **0** reference: frozen centroid scheduler, height-gain ordering (#161/#204).
- **1** graded angle-bounded near-isotropic (Ruppert-type): metric aspect 1; face eligible when metric
  max edge > 1 or metric max angle > 140° or min angle < 20°; rank = worst metric size/angle violation;
  interior grid candidate chosen to minimise the worst child max angle, then maximise min angle.
- **2** anisotropic along the nearest isobath: same law with metric `h_tangent = 4 * h_normal`; small
  physical angles across the strip allowed, large angles bounded in the metric; same ordering.
- **3** cavity-overlap (#232 author criterion): same shape eligibility/ranking; the chosen interior point
  maximises the weighted number of bad-face circumcircles containing it (exact `inCircle` over the
  2-ring neighbourhood; badness = obtuse excess above 90° + sharpness below 60°; ties broken by child
  angles). This is the Bowyer–Watson cavity criterion the author asked to test.
- **4 / 5** diagnostic hybrids: the legacy height-evidence gate and ranking remain exactly the #161/#204
  ones; only the point inside a selected coarse face is chosen by the law (4 = Ruppert angle point,
  5 = cavity-overlap point). They isolate the broken stage between the idea and the metric: whether the
  loss came from the shape-based ranking or from the point position inside a selected face.

All modes keep exact predicates, strictly interior insertion, brackets, constrained edges unchanged, and
pass `dangling_interior_ends == 0`, `isobath_on_land == 0` in the new unit test
`insert_scheduler_placement_laws_deterministic_and_invariant` (modes 1–5, fixture, two runs each).

## Commands

Product x-ray (GR4APP12):
```
leadline densify GR4APP12.chart out.iso 1.0 50 --surface canonical --sched-budget 4096 \
  --sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp [--sched-placement-law N]
iso_quality --iso out.iso --chart GR4APP12.chart --worst 0
```
GR4APP12 hidden 100 m (`tmp/228_baseline/gr4h_*.{plot,rec}`):
```
crossband_bench --coarse GR4APP12.chart --truth GR4APP12.chart --holdout 100 --sample-step 25 \
  --densify-max-depth 0 --variant canonical --sched-budget 32768 --sched-width 0.025 \
  --sched-spacing-width 0.02 --no-sched-profile --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp \
  --plot-center 30807.4357 36365.4212 --holdout-plot plot --records rec [--sched-placement-law N]
iso_quality --chart GR4APP12.chart --holdout 100 --bbox 26807.44,32365.42,34807.44,40365.42 plot
```
JP44MONC hidden 10 m (`tmp/228_baseline/jp44_*.{plot,rec}`), exact #216/#223 command plus law flag:
```
crossband_bench --coarse JP44MONC.chart --truth JP54MONC.chart --holdout 10 --sample-step 25 \
  --densify-max-depth 0 --plot-center 11136.15 11839.27 --sched-budget 16384 --sched-need-gain 10 \
  --variant canonical --sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp \
  --holdout-plot plot --records rec [--sched-placement-law N]
iso_quality --chart JP44MONC.chart --holdout 10 --bbox 7136.15,7839.27,15136.15,15839.27 plot
```

Every arm inserted exactly its budget: 4 096 / 16 384 / 32 768 points. Constraint vertices were held
fixed (same chart for all arms), so the #231 collinear-vertex band (unexcused break spread −55 … +75 per
chart) is the noise floor for the x-ray count; the hidden-isobath changes below are larger than that on
the pure shape laws.

Worst triangle angle and sliver count were measured with a temporary C++ census over the final surface
(`buildSurface(... canonical ...)` with the same flags; geometry is the scheduler mesh): `worstMax` and
`worstMin` are the worst triangle interior angles in the whole surface, `slivers<30` counts faces with
minimum angle below 30°.

## GR4APP12 product #207 x-ray (`--sched-budget 4096`, one budget unit each)

| law | inserted | unexcused | closed loops | unsupported | max unexc turn | deg. segs | worstMax / worstMin | slivers<30 | wall (s) |
|---|---:|---:|---:|---:|---:|---:|---|---:|---:|
| 0 centroid ref | 4096 | 9 498 | 774 | 2 | 173.4° | 857 | 179.82° / 0.03° | 72 308 | 10.7 |
| 1 isotropic | 4096 | 9 294 | 780 | 8 | 178.8° | 2 220 | 180.00° / 0.00° | 76 845 | 25.9 |
| 2 anisotropic | 4096 | 9 599 | 744 | 10 | 178.8° | 827 | 180.00° / 0.00° | 73 673 | 21.1 |
| 3 cavity overlap | 4096 | 9 227 | 759 | 8 | 177.9° | 2 484 | 180.00° / 0.00° | 76 266 | 38.2 |
| 4 hybrid Ruppert point | 4096 | 9 494 | 774 | 2 | 173.4° | 857 | 179.84° / 0.01° | 72 757 | — |
| 5 hybrid cavity point | 4096 | 9 491 | 774 | 2 | 173.4° | 857 | 180.00° / 0.00° | 72 744 | — |

All product runs reported `dangling_interior_ends=0 isobath_on_land=0`. The pure shape laws move the
x-ray by −271 … +101 breaks (law 3 best at 9 227, −271), inside a few percent and close to the #231
vertex-perturbation spread; they do not fix the product's bad-turn problem. They also worsen triangle
quality and near-degenerate level segments (law 1/3: deg. segs 857 → 2 220/2 484, slivers<30 up ~7–9 %).
Hybrids 4/5 leave the x-ray essentially unchanged (−4 / −7) and restore the baseline triangle counts:
keeping the height-informed face order is the stage that matters on the x-ray.

## GR4APP12 hidden 100 m (`--sched-budget 32768`, same surface and flags)

`ref→rec` is the local sampler used in #223: every 25 m along REF segments in the crop, distance to
nearest RECON segment (n=2309 samples for all arms). `recon_br` is the bench's own bracketed deviation.

| law | inserted | unexc50 | maxUnexc10 | spikes50 | `recon_br` mean / p95 (m) | local `ref→rec` mean / p95 / max (m) | worstMax / worstMin | slivers<30 |
|---|---:|---:|---:|---:|---|---|---|---:|
| 0 centroid ref | 32768 | 2 | 62.35° | 4 | 93.3 / 242.3 | 75.7 / 204.1 / 285.5 | 180.00° / 0.00° | 72 331 |
| 1 isotropic | 32768 | 19 | 152.99° | 26 | 129.2 / 352.2 | 128.7 / 361.7 / 968.3 | 180.00° / 0.00° | 123 800 |
| 2 anisotropic | 32768 | 11 | 97.28° | 18 | 130.6 / 371.5 | 109.0 / 307.9 / 412.5 | 180.00° / 0.00° | 115 769 |
| 3 cavity overlap | 32768 | 17 | 153.58° | 26 | 109.6 / 309.5 | 91.0 / 241.6 / 322.4 | 180.00° / 0.00° | 119 314 |
| 4 hybrid Ruppert point | 32768 | 8 | 113.99° | 18 | 97.1 / 243.9 | 75.5 / 189.4 / 250.9 | 180.00° / 0.00° | 90 099 |
| 5 hybrid cavity point | 32768 | 2 | 66.25° | 5 | 96.6 / 247.7 | 81.9 / 211.1 / 330.2 | 180.00° / 0.00° | 96 303 |

Worst GR4 hidden sites (crop `--worst`): base `71.1°` at `(31654.9,36270.2)`, `62.4°` at
`(28765.4,35853.9)`; law 1 `153.0°` at `(28373.6,35222.8)`; law 2 `131.9°` at
`(30777.0,36280.5)`; law 3 `153.6°` at `(32709.9,34899.6)`; law 4 `118.0°` at
`(33517.9,37425.7)`; law 5 `94.0°` at `(31459.9,35625.0)`, `66.3°` at `(27635.7,34867.4)`.

Pure shape laws spend the equal budget near chart contours and fail the hidden 100 m level in the middle
of the strip: `unexc50` 2 → 11–19, `recon_br` mean +17 %, slivers<30 +60 %. Law 5 (cavity point inside
height-ranked faces) recovers the baseline's `unexc50=2` and `recon_br` (96.6 versus 93.3) but still has a
worse max turn `94°` at a new site.

## JP44MONC hidden 10 m (`--sched-budget 16384`, need-gain 10, same surface and flags)

| law | inserted | RECON segs | spikes50 | unexc50 | maxUnexc10 | closed loops | `recon_br` mean / p95 (m) | local `ref→rec` mean / p95 / max (m) | slivers<30 |
|---|---:|---:|---:|---:|---:|---:|---|---|---:|
| 0 centroid ref | 16384 | 13 | 1 | 1 | 76.54° | 0 | 144.4 / 520.8 | 201.5 / 417.0 / 513.3 | 27 893 |
| 1 isotropic | 16384 | 97 | 10 | 10 | 139.44° | 0 | 194.2 / 663.7 | 243.2 / 502.9 / 593.8 | 39 425 |
| 2 anisotropic | 16384 | 28 | 4 | 4 | 173.56° | 0 | 122.4 / 471.5 | 311.3 / 722.3 / 934.4 | 44 767 |
| 3 cavity overlap | 16384 | 99 | 5 | 5 | 97.93° | 0 | 192.8 / 561.4 | 243.9 / 530.4 / 579.5 | 36 667 |
| 4 hybrid Ruppert point | 16384 | 20 | 5 | 5 | 135.88° | 0 | 152.6 / 568.3 | 209.0 / 417.3 / 514.0 | 31 515 |
| 5 hybrid cavity point | 16384 | 19 | 4 | 4 | 134.95° | 0 | 143.6 / 537.6 | 273.0 / 870.7 / 1067.3 | 31 622 |

Closed 10 m loops stayed 0 in every arm. Worst JP44 turns: base `76.5°` at `(9023.0,10066.7)` (bbox crop;
the #223 check corner is `46.6°` at `(11132.6,11837.6)` in this plot); law 1 `139.4°` at
`(10547.7,12429.4)` and `114.7°` at `(11133.3,11842.0)`; law 2 `173.6°` at
`(9817.1,14056.7)` (a pinned exact-level sounding); law 3 `97.9°` at `(11135.6,11842.4)` (the #223 check
site) and `91.8°` at `(9285.5,14472.8)`; law 4 `135.9°` at `(10136.3,14784.0)`; law 5 `135.0°` at
`(10137.2,14783.0)`.

Mechanism on JP44: the pure laws 1–3 replace height/need ranking and refine around chart isobaths; the
pinned exact-level sounding plateau is not an isobath constraint, so the budget leaves it with larger
faces and the reconstructed 10 m line folds at the sounding (`173.6°` at `(9817,14057)` for law 2).
Keeping the height gate (hybrids 4/5) removes that failure mode but the moved point still changes the
triangulation around exact-level soundings: new 135° corners at `(10136,14784)` (law 4) and
`(10137,14783)` (law 5). The baseline's centroid point is more stable at this plateau; the check-site
corner `(11136,11839)` is not rounded by any of the laws tested.

## Verdict of Experiment 1 (P1 surface; C1 path #229 not implemented yet)

- **Near-isotropic vs anisotropic:** neither shape-only law wins at equal budget on the measured sites.
  Anisotropic (aspect 4) is worst on hidden 100 m (`unexc50 11`, max turn `97°`) and on the pinned
  JP44 plateau (`173.6°`); its lower `recon_br` mean on JP44 (122 m vs 144 m) is misleading because
  the 10 m line breaks into fewer, worse-turning segments (`max 173.6°`). Isotropic is worse still on
  GR4 hidden (`unexc50 19`) and increases triangle slivers more than anisotropic.
- **Cavity overlap (#232):** best of the pure shape laws on the product x-ray (`9 227`, −271 breaks,
  −15 loops), but still loses on hidden-isobath shape (`unexc50 17` on GR4, `5` on JP44). Its point
  criterion is sound in principle, but used as a full ranking it consumes the budget near source
  contours and starves the strip interior where the hidden level lives; it also increases near-degenerate
  level segments (857 → 2 484 on GR4 x-ray).
- **Broken stage found:** the loss is mainly in the *ranking*, not in the shape point itself. Hybrids
  4/5 (height gate and ordering unchanged, law point inside the selected face) recover the baseline
  x-ray (9 494/9 491 vs 9 498), GR4 hidden `unexc50=2` (law 5, `recon_br` 96.6 vs 93.3), and JP44
  `recon_br` 143.6/537.6. The remaining failure on JP44 is the exact-level sounding plateau: any
  point other than the centroid near those faces creates a worse corner. That plateau is a #232
  forced-insertion trigger, not a reason to move every coarse-face point.
- **Useful answer for the placement law:** free points should be placed by a *combination*: the
  height/strip-spanning priority of #161/#204 decides which face needs a point, and a chart-derived
  shape law (graded isotropic or cavity-overlap) chooses the position only inside that face, with grader
  size `min(local link, sounding spacing) -> half strip width` away from source data. Pure shape
  refinement and pure anisotropy are not promoted. For exact-level sounding plateau faces, keep the
  centroid or require a local plateau rule (#232); do not let a shape law move the centroid there.
- **C1 (#229):** not run; #229's C1 Clough–Tocher path is still `backlog/new/229_...` and the scheduler
  height path remains P1/local-relax. Re-run laws 1/5 on C1 once #229 lands, at the same budgets.

## Noise floor / caveats

- #231 chord control moved product x-ray unexcused by −55 … +75 per chart; the law-3 x-ray win (−271)
  is larger than that spread but still small relative to the 9.5 k baseline; do not promote from it.
- Point count is equal (budget fully used) in every arm; the constraint vertices are identical across
  arms, so the #231 vertex-count effect is not a confound.
- Wall time in the angle census is dominated by the QP relaxer; law 1/3 candidate search adds
  2–4× scheduler-side cost on GR4 x-ray (22–38 s vs 10 s in release), which is acceptable only as an
  opt-in experiment.
