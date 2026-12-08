# 156 — Lines-first hidden-isobath construction: correspondence morph + sounding constraints, insertion as servant

- Audience: the executor agent who builds the morphological core.
- Stage: 4 (the product core — what insertion is FOR)
- Module: GEOMORPH / INTERPOLATE
- Complexity: hard — the project's central research task
- Depends on: #155 (oracle ceiling — read its REPORT first and adjust expectations), #092 steps 1–3
  (committed: correspondence anchors + slope-line tracing, `201d47a`), #154 (the shape axis gate)
- Blocks: Stage 5
- Status: completed 2026-12-08 — honest negative for the phase-2 fused construction; do not hand out as active P0

## Why this task exists (the inversion of control)

Every insertion mechanism so far (#146/#150/#152/#153) scatters points by triangle-defect criteria
(ear apexes, big flat faces) and assigns each a height — hoping the intermediate isobath line then
emerges as a side effect. It does not: the #154 measurement shows zero shape gain over the P1+flip
control. The hydrographer works the other way around: **the intermediate contour line is decided
first** — as a morph between the bracketing charted contours, corrected by the soundings inside the
strip — and point insertion then serves the line. That inversion is the core of synthetic
bathymetry and it is absent from the product. The product's own goal (BRIEF §0) is denser isobaths
that read like a hydrographer drew them: lines are the object, points are scaffolding.

## What #155 settled (read its REPORT.md first — backlog/glm/oracle_155/REPORT.md)

1. **World: density-limited.** The oracle (points ON the true hidden rung at exact depth) reduces
   reconstruction deviation by 40% at budget 1024, 61% at 4096, 72% at 16384 — so the instrument is
   live, but only when insertion spacing along the corridor is small against the strip width.
   Consequence: insertion budget must CONCENTRATE along the constructed line, not spread over the
   chart. Budgets of 1024 total are far too small for long rungs; expect to need thousands of points
   in dense corridors, and design the scheduler budget accordingly (per-strip, not per-chart).
2. **Per-chart oracle ceilings at 16384** — the yardstick for phase 3: GR4APP12 0.029, US3EC08M
   0.279, NO3B1208 0.301, JP34NC8G 0.481, AU439145 0.545, GR3CFQQK 0.687 (ratio to naive; lower =
   closer to perfect). Note GR3CFQQK and AU439145 keep a high floor even for the oracle — part of
   their gap may be intrinsic ambiguity, not method. Compare like-for-like: fraction of the
   oracle-gap closed, not absolute deviation.
3. **Exact-level extraction dropout — the first design problem of this task.** A vertex pinned at
   exactly the extracted level classifies with the deep side (strict `z < level`), so a chain of
   exact-depth points with deeper neighbours has no straddling edges and the extracted contour
   cannot thread through it — measured on GR4APP12 (triangular bypass around the true line) and on a
   minimal 1-triangle probe. No constant epsilon sign fixes it. Since this task inserts points AT the
   constructed line depth z*, extraction of z* degenerates exactly where the work matters. Decide in
   phase 0 and document: either (a) fix extraction topology for exact-level vertices (marching
   through vertices is published — cite it), or (b) the constructed line IS the output isobath
   geometry and surface consistency is asserted by sandwiching extraction at z*±ε converging to the
   line, or (c) insert along a micro-ramp so vertices straddle z* in a controlled way. The choice is
   a measurement question, not a taste question: prototype the cheapest option on the GR4APP12
   oracle cell where the ceiling is 4 m and the dropout is visible.

## Maintainer addendum after phase 1 (2026-12-05) — read before phase 2

Phases 0–1 done and merged (`3203df2`). Findings: nearest-morph beats the dumb midline by only
12–30%, absolute deviation ~424 m, normal-ray visually rejected, mutual too sparse. The maintainer's
own reading of the gates (`gates/156_lines_first_nearest_overview.png` + east/west zooms in the
worktree) adds three facts the phase-2 design must be built around:

1. **The true hidden line HUGS the shallow rung.** On GR4APP12 the real 100 m line runs nearly
   overlapping the 50 m line for kilometres — the slope profile is strongly concave (steep near 50,
   gentle below). A fixed-t geometric morph at t=1/3 sits systematically too far into the strip and
   CANNOT reproduce this no matter how good the correspondence is: cross-strip position is not
   determined by bracket geometry. It is determined by the depth-profile shape — whose evidence in
   the chart is the SOUNDINGS. Phase 2 is therefore not "deform the morph slightly": soundings are
   the primary cross-strip position source, the morph supplies the smooth shape backbone where
   soundings are absent.
2. **Coverage failure dominates the bad numbers.** Long reaches (the north–south corridor) have no
   constructed line at all — ref→line 534 m is mostly absence, not misplacement. A method that
   constructs nothing cannot win. Component emergence (75 shallow / 19 true / 9 deep components)
   needs an explicit answer, and coverage is a first-class metric in every phase-2 table.
3. **The real competitor is the naive surface, not the midline.** Naive P1 reconstruction is
   sounding-informed by construction (soundings are pinned nodes) — GR4APP12 bracketed 141 m in
   #154. All phase-2/3 measurements must therefore be reported on the #145 bracketed population
   (same filtering as the corpus cells) so numbers compare like-for-like with #154/#155, AND
   against the naive-surface reconstruction as the control. Raw full-line deviations may be
   reported additionally but are not the decision metric.

## The architecture to build

For one strip between bracketing rungs l1 (shallow) and l2 (deep), constructing an intermediate
isobath at depth z* (l1 < z* < l2):

1. **Contour correspondence** (#092 layer, steps 1–3 exist in `src/geomorph/`): for points on the
   l1 line, the morphological neighbour on the l2 line. Methods to compare: nearest-point /
   normal-ray / mutual-nearest anchors (citations already in #092: Christiansen-Sederberg 1978,
   Fuchs-Kedem-Uselton 1977, Gale-Shapley 1962, Dakowicz-Gold 2003 — all public, clean-room safe).
   Where correspondence branches or is ambiguous (medial axis), that is the channel/ridge signal —
   mark it, do not fabricate.
2. **The morph line**: the intermediate contour at interpolation fraction t = (z*-l1)/(l2-l1) along
   the correspondence — a weighted morph of the two bracketing shapes. Channels continue: a bend
   present in both neighbours appears in the constructed line at the corresponding place.
3. **Sounding constraints**: a sounding inside the strip of depth zs constrains which side of it
   the z* line must pass — deeper than z* means the line passes on the sounding's shallow side,
   shallower means the deep side. The morph line is deformed minimally to satisfy every consistent
   sounding in the strip (and a sounding inconsistent with both neighbours is evidence, not noise —
   it is how channels shorter than the contour spacing survive). This is the mechanism that beats
   naive's only real strength.
4. **Insertion serves the line**: Steiner points along the constructed line at depth z* (per the
   canonical scheduler #153 — this becomes a new candidate generator, not a bypass), plus corridor
   coverage as the #155 density verdict requires. Heights off the line follow the strip profile
   (Hormann prior exists in `src/interpolate/hormann_profile.cpp`).

## Execution shape (phases, each with a kill criterion — commit after each phase)

- **Phase 0 — read-in.** Read the #155 oracle REPORT first: the ceiling numbers per chart and the
  density verdict define what success means here. Read #092's parked verdict and its committed
  steps; read the retracted-normals note in DECISIONS/JOURNEY (the mirror-measurement trap).
  Write a one-page plan addendum into the task file naming: which correspondence method you start
  with, which chart you develop on (suggest GR4APP12 — best oracle contrast), what the kill
  criteria are.
- **Phase 1 — morph line on real charts, visual gate.** Correspondence + morph line construction
  for a chosen strip on 2–3 real coarse charts; render constructed line vs bracketing rungs vs true
  hidden rung (the #145 hold-out machinery gives you the truth line to compare against — use it for
  LOOKING, not for fitting). Gate: the image where the constructed line visibly parallels its
  neighbours through bends/channels. Kill criterion: if the morph line does not visually track the
  true hidden rung better than the strip midline on the development chart, the correspondence
  method is wrong — iterate methods before any insertion work.
- **Phase 2 — sounding constraints.** Minimal deformation to satisfy strip soundings; visual gate
  on a chart with dense interior soundings; invariant test: the constructed line never contradicts
  a sounding (correct-side test per point).
- **Phase 3 — insertion + measurement.** Wire as a candidate generator into the canonical
  scheduler; measure on the #154 shape axis across the six coarse charts against BOTH controls:
  the #155 oracle ceiling (how much of the gap we close) and `coarseonly` (the flip control —
  must beat it, not naive). Corpus + REPORT in the #154 layout. Promotion per the EXECUTION_QUEUE
  rule: shape_geomean < 1.0, no chart worse by +5%, guard tripwire intact.

## Honesty requirements (hard rules)

- The true hidden rung is exam data: it may validate, never fit. Any parameter tuned by looking at
  hold-out deviation numbers more than a handful of times is overfitting — say so in the report if
  it happened.
- A negative result (morph closes little of the oracle gap) must end in the measured reason:
  which population (parallel-slope strips vs channel strips vs sounding-dense strips) gains and
  which does not. "Morphology doesn't work" is as forbidden a bare verdict as "don't insert" —
  per CLAUDE.md the report must say what was learned about where the information is.
- No production default change: this is bench + opt-in flag until the author decides on the corpus.

## Boundaries

- Clean-room: methods only from the public citations above (already recorded in #092/DECISIONS);
  if you need a method you cannot cite, STOP and ask.
- TIN-only, exact predicates, deterministic — the project non-negotiables apply in full.
- No push, no merge — clean commits per phase on the worktree branch.

## Phase-0 addendum — implementation decisions (2026-12-04)

Development case: **GR4APP12, hidden 100 m rung between the charted 50 m and 200 m rungs**, so the
morph fraction is fixed at `t = 1/3`. The hidden 100 m geometry is validation data only.

**Starting correspondence: nearest-point (Christiansen-Sederberg), with normal-ray and mutual kept
behind `CorrMethod`.** This is not because nearest is presumed correct; it is the only one of the
three existing methods that produced a connected, locally readable morph line in the phase-1 gate.
Normal-ray is sensitive to chart polyline winding: shooting both normals is an unbounded intersection
search, and even after orienting the ray toward the nearest deep-rung point and capping the hit at
four local strip widths it produced crossing/chorded artefacts on GR4APP12. Mutual nearest supplies
only sparse anchors (150 direct anchors over 5,940 shallow vertices in the development strip); most of
its line is therefore interpolation, not independent evidence. Nearest is the starting control, not a
promotion decision.

**Exact-level extraction: choose option (b) for this task — the constructed line is the output
geometry, with z*-sandwich extraction used as a consistency check when insertion is built.** The
cheapest exact-topology prototype was implemented as opt-in `contourLevelExactEdges`: ordinary strict
extraction plus each mesh edge whose two endpoints are exactly z*. On GR4APP12 oracle budget 4096 at
exact depth 100.000 m, strict extraction gave bracketed reconstruction/reference deviation
**6.750/11.652 m** and 31 reconstruction components. Emitting exact-exact edges improved coverage to
**2.857 m reference-to-reconstruction**, but degraded reconstruction placement to **15.019 m** and
fragmented/noised the output to **390 components**. That is the same failure shape as the #155
alternating-epsilon probe: coverage is bought by drawing triangulation edges, not by recovering a clean
one-manifold contour. A real marching-through-exact-vertices implementation needs edge-incidence
topology and a cited public method; it is not the cheapest safe prerequisite for phases 1–3. Constant
epsilon was already measured in #155 to be sign-sensitive, and a micro-ramp is an insertion-profile
decision, so neither is selected as the extraction answer here. The probe remains opt-in
(`--exact-level-edges`) and is not a production default.

**Phase-1 kill criterion used here:** compare the nearest morph and the deliberately dumb nearest
strip midline (`t=0.5`) against the held-out true 100 m line in both directions at 10 m sampling, and
inspect the rendered line against the bracketing rungs. If neither direction nor the visual gate is
better than midline, stop before insertion work. The comparison is a line-only measurement; the
#155 oracle ceiling of 4.10 m is a bracketed surface-extraction measurement at budget 16384 and is a
yardstick, not a like-for-like line population.

---

## Completion verdict — honest negative (2026-12-08)

Phases 0–2 are complete and merged (`f7a228c`); phase 3 was correctly **not** entered. Sounding fusion
is real, but the implemented construction is not competitive with the surface control and must not be
promoted to insertion. This is a negative verdict about this mechanism's line construction and fallback,
not a verdict that line-first insertion is impossible.

GR4APP12, hidden 100 m rung, bracketed samples at 10 m:

| arm | line→ref mean / p95 | ref→line mean / p95 | coverage at 250 m |
|---|---:|---:|---:|
| naive surface control | **141.4 / 374.3 m** | **130.4 / 318.5 m** | **85.2%** |
| nearest morph, fixed `t=1/3` | 275.3 / 939.9 m | 251.4 / 794.9 m | 43.6% |
| sounding-fused probe | 282.5 / 1013.6 m | 174.0 / 492.3 m | 58.3% |

Fusion improves coverage and reverse placement over the pure morph backbone, but forward placement does
not improve and naive remains much better in both directions. Uniform-density iso-eye comparison explains
why the look does not rescue it: fused texture is close to truth (197 vs 191 deg/km; naive 132), but the
line work fragments into 124 components against 19 truth and 13 naive. The next research unit is
support-gated fallback plus component-aware construction, not scheduler wiring.

## How it works

- `src/geomorph/contour_morph.*` constructs intermediate polylines from adjacent charted rungs through
  the public correspondence methods already introduced in #092. Unsupported open tails are dropped and
  target-component jumps are broken rather than bridged.
- `src/geomorph/sounding_constraint.*` builds a world-metre normalized strip frame, converts strip
  soundings into side constraints at the target depth, and relaxes only the cross-strip displacement.
  A normalized-distance isoline fallback fills absent reaches; in the measured implementation that
  fallback is also the source of the unsupported artifacts.
- `tools/lines_first_lab.cpp` emits the measurement and plotting rows; `tools/plot_lines_first.py` only
  renders them. `src/validate/strip_bench.*` measures arbitrary constructed lines on the same bracketed
  population as the hidden-isobath corpus.

## What controls it

Nothing here is a production default or a `densify` input. The lab entry point is
`lines_first_lab <chart> --level <hidden> [--l1 L1 --l2 L2 --step M --out FILE]`; the exact-level probe
remains opt-in as `--exact-level-edges` in `crossband_bench`. Correspondence method, morph fraction,
sounding band, smoothing, and fallback radius are lab parameters, not product settings.

## What it connects to

The task consumes the #092 correspondence layer, the #145 bracketed hold-out measurement, and the #155
oracle ceiling. It does not connect to the #153 insertion scheduler: that connection was conditional on
beating both naive and the `coarseonly` control, and the phase-2 result did not satisfy the prerequisite.

## Diagnostics

Primary evidence: `backlog/glm/lines_first/NOTES.md`. Gates inspected but intentionally gitignored:
`gates/156_lines_first_nearest_{overview,zoom_west,zoom_east}.png` and
`gates/156_phase2_iter2_{fused_overview,fused_zoom_west,fused_zoom_east,fallback_zoom_west}.png`.
Invariant/unit coverage: `contour_morph_test`, `sounding_constraint_test`, and
`strip_bench_arbitrary_line_bracket_population` / `strip_bench_component_coverage_arc_fraction` in
`tests/strip_bench_test.cpp`. Reproduction commands are in the NOTES file; do not treat raw full-line
deviations as comparable to the #154/#155 bracketed surface axis.
