# 156 — Lines-first hidden-isobath construction: correspondence morph + sounding constraints, insertion as servant

- Audience: the executor agent who builds the morphological core.
- Stage: 4 (the product core — what insertion is FOR)
- Module: GEOMORPH / INTERPOLATE
- Complexity: hard — the project's central research task
- Depends on: #155 (oracle ceiling — read its REPORT first and adjust expectations), #092 steps 1–3
  (committed: correspondence anchors + slope-line tracing, `201d47a`), #154 (the shape axis gate)
- Blocks: Stage 5
- Status: new — blocked by #155; the brief is the research frame, the #155 verdict refines the target

## Why this task exists (the inversion of control)

Every insertion mechanism so far (#146/#150/#152/#153) scatters points by triangle-defect criteria
(ear apexes, big flat faces) and assigns each a height — hoping the intermediate isobath line then
emerges as a side effect. It does not: the #154 measurement shows zero shape gain over the P1+flip
control. The hydrographer works the other way around: **the intermediate contour line is decided
first** — as a morph between the bracketing charted contours, corrected by the soundings inside the
strip — and point insertion then serves the line. That inversion is the core of synthetic
bathymetry and it is absent from the product. The product's own goal (BRIEF §0) is denser isobaths
that read like a hydrographer drew them: lines are the object, points are scaffolding.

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
