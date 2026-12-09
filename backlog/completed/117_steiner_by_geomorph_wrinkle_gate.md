# 117 — Free-mode session: Steiner seeding by geomorph principles, wrinkle-aware, self-checked eyes

- Stage: 4 (geomorph surface) / validate
- Module: GEOMORPH / VALIDATE
- Complexity: research session (autonomous, author away)
- Status: completed (session complete; production line superseded, backlog hygiene close 2026-12-09)
- Related: 063 (geomorph worse than naive), 085 (probe), 096 (budgets baseline), 098 (upscale umbrella),
  103 (observability contract + upscale-audit), 108 (separatrix network / Channel-Ridge), 115 (provenance)

## Mission (author, 2026-07-06, verbatim intent)

Free creative mode: seed Steiner points into the surface (synthetic first, then chart) using every
geomorphology principle already laid down (108 network, budgets, corridors), CHECK RESULTS WITH MY OWN
EYES (upscale-audit, probe #103, faces_csv, render_probe) against the held-out DEM grid. If the
diagnostics can't show what I need — improve the diagnostics in base code and retry. Work autonomously,
progress to chat, checkpoints/findings/failures HERE, final summary to JOURNEY.

**Author's key physical insight to honor:** *the real seabed has NO wrinkles.* Sharp dihedral creases
exist only at quay walls (physical faults). Any high dihedral angle on a FREE edge of our surface is an
artifact of ours, not geomorphology. So the free-edge dihedral distribution is both a first-class EYE
(diagnostic) and a target (the geomorph layer must not add wrinkles the DEM doesn't have).

## Constraints in force (unchanged)

TIN-only, exact predicates, originals immutable, bracket invariant (0 violations), determinism,
no commits without explicit command, gates gitignored.

## Checkpoints (append-only log)

- [2026-07-06 cp0] Session start. Build Debug clean. Known state: #096 baseline says geomorph LOSES to
  naive everywhere except wall (channel −5.1%, bank −26.4%, slope −10.6%, wall +4.8%). #103 gave the
  instrumented `leadline upscale-audit` (counters/diff/artifacts) but Steiner z is exact-P1 (surface
  does not move — 063/085 gap). Plan: (1) baseline eyes incl. wrinkle stats, (2) make insertion carry
  geomorph z, (3) measure vs DEM + wrinkle distribution, iterate.

- [2026-07-06 cp1] **Lab built + first A/B done.** New eye `regionalSurfaceError` in
  `src/validate/error_metrics.{h,cpp}` (wall-aware Stage-4 read, shared dense-truth walk
  `forEachTruthNode` — dedups the walk that existed 3× in headline_gate/tests). New gate tool
  `tools/upscale_lab.cpp` (+CMake): variants base / p1(+600 Steiner, z=P1) / bake(z from ORIGINAL
  field) / clamp(bake clamped to face bracket) on the 401² headline scene. Sanity: [base] table
  reproduces tools/headline_gate byte-for-byte — the shared eye is honest.
  `runUpscaleAudit(mesh, params)` overload added (wall-depth fix stays in one place).

- [2026-07-06 cp2] **Release lab (18 s/run, reproduces Debug numbers exactly) + bake2 fixed and
  measured.** Eye upgrades: `SurfaceDiag.measuredEdges` (fold-eye SCOPE — base mesh: only 805/10308
  edges measurable, 92% blind from slivers); wall |posZ−negZ| amplitude in lab. bake2 first came out
  as garbage (global 3.25) — rebased=0 exposed a hidden `runUpscaleAudit` precondition (chart-pure
  mesh; gen1 mesh has more nodes than the chart rebuild → silent depth misalignment). Documented in
  upscale_audit.h; gen2 now calls refine() directly on gen1's own aligned CdtInput.

- [2026-07-06 cp3] **Budget sweep + Experiment B (network placement) + real-chart CV done.**
  Lab grew: `--real <chart> [budget]` mode (held-out CV via shared `splitSoundingsFold` — moved from
  tests to validate/error_metrics, tests now call the shared one), `net`/`net+p1`/`p1+net2` variants,
  `alignedChartInput` extracted to upscale_audit (3rd copy prevented). All numbers below.

## Findings

- **F1 (cp1, big): pure densification flips the geomorph sign.** +600 Steiner з=P1 (surface almost
  unmoved, maxZDelta=0-class) → geomorph read over the DENSIFIED mesh beats naive EVERYWHERE:
  global −8.64% → **+2.78%** (channel +1.39, bank +12.25, slope +2.98, wall +2.40). The aniso field
  over small faces stops misbehaving. The 063 "geomorph worse than naive" was substantially a
  MESH-RESOLUTION artifact, not a wrong idea. (Author's suspect-own-implementation-first: confirmed.)
- **F2 (cp1): wrinkles track error, exactly as the author said.** Free-edge dihedral mean of the
  geomorph field: base 9.82° → p1 4.01° (naive P1 stays 0.5–0.9°). The RMSE improvement and the
  wrinkle reduction move together; the wrinkle eye is a working proxy.
- **F3 (cp1, REVISED cp2): the wall fault is DOUBLY invisible on the base mesh, but not for the
  guessed reason.** Measured: all 16/16 wall nodes ARE resolved — hypothesis "unresolved z-double"
  wrong. Real mechanisms, both measured: (a) fold-eye scope collapse — C0 folds are only measured
  where BOTH faces are non-sliver (JOURNEY 35), and on base only 805/10308 edges qualify → wall
  edges unmeasured; (b) DEGENERATE amplitude — |posZ−negZ| mean 0.62 m for a 5 m wall (nearest
  non-wall neighbors on both sides carry similar depths on the sparse mesh) → the modeled fault is
  formally two-sided but nearly flat. bake (wall-aware z at near-wall Steiner points) lifts wall
  RMSE 3.79→3.46 (best wall number so far) and makes the 5.00 m jump measurable. Wall corridor
  needs SIDE-AWARE densification — its own micro-task, not solved by generic largest-face points
  (p1 amp mean is 0.24 — generic densification even dilutes side contrast).

- **F4 (cp3): densification has an OPTIMUM (~600 points on the 401² scene), not a monotone win.**
  p1 geo global: 600→1.3080, 1200→1.3259, 2400→1.3397; free-dihedral mean rises in lockstep
  4.01°→4.76°→5.77°. The wrinkle eye predicts the RMSE direction across the whole sweep — the
  author's "no wrinkles on the seabed" is a working objective, not just an aesthetic.
- **F5 (cp3): for the C0 TIN product, two-generation bake wins at higher budget.** bake2 naive
  read: 600→1.3481, 1200→**1.3350** (best conforming-TIN number of the session; beats p1-naive at
  both budgets), 2400→1.3513. When extra P1 points stop feeding the field (F4), gen2 baked points
  DO carry field information into the TIN itself.
- **F6 (cp3): real chart (US4AK3DA, held-out CV n=26, k=5).** base: naive 44.92 / geo 41.85
  (+6.84% — on real data the coarse-mesh field already wins). After densification both converge:
  p1(2000) naive 40.09 / geo 39.97 (+0.32%). Densification improved the NAIVE surface by ~11% —
  the field's base advantage was largely "smoothing over coarse-TIN artifacts", which densification
  fixes directly. Wrinkles on real data: geo dihedral mean 7.22°→3.75°, bad-fold RATE 1.03%→0.57%
  (measuredEdges made rates computable). n=26 is thin — multi-fold sweep before strong claims.
- **Eye caveat (cp3): at 2400 points the truth walk loses 1756/160801 nodes** (n=159045) —
  locateFace hint-walk presumably stuck in pockets near the severed wall adjacency on the dense
  mesh. Intra-budget comparisons unaffected (same n); cross-budget slightly clouded. Own micro-task
  if it grows.

## Failures / dead ends

- **X1 (cp1): baking z from the COARSE original field is a net loss.** bake global naive 1.4224 vs
  p1 1.3454 (even base was 1.3654): freezing the wrinkled field's values into the TIN preserves its
  errors. 70/600 points leave the face bracket, maxShift 6.06 m (dangerous for the chart bracket
  invariant). Clamp repairs slope (1.3999→1.3349) but stays behind p1. → bake only from an
  IMPROVED field (bake2, self-consistent) — next run.
- **X2 (cp2): "rebase existing Steiner points from their own rebuilt field" is an IDENTITY.**
  maxShift=0.000 — the aniso field reproduces nodal z at its own nodes (consistency property), so
  self-rebase does nothing. The improved field must be sampled at NOT-YET-NODE points → gen2.
- **X3 (cp2): bake2 (two-generation, equal total budget 300+300 vs 600) does NOT beat pure
  densification.** bake2 naive/geo 1.3481/1.3172 vs p1 1.3454/1.3080; only wall is slightly better
  (3.6568 vs 3.6832). Verdict for this scene: the Steiner z policy is nearly irrelevant — the WIN
  comes from lattice density for the estimator, not from moving z. Freezing the field into the TIN
  (any generation) stays behind the live field read. (REVISED at cp3 by F5: at budget 1200 bake2's
  C0 read takes the lead — the z policy starts mattering exactly where P1 densification saturates.)
- **X4 (cp3, see below): the #108 network as a Steiner SOURCE is starved on the sparse base mesh.** 7-10
  paths yield only 6 strictly-interior points at any persistence (0.25-1.0): on a coarse TIN the
  slope-line polylines hug mesh edges/vertices, so smoothNetwork points land ON edges and are
  filtered. Those 6 points are ~16x more effective per point than greedy centroids (geo
  1.4833→1.4550), but the yield can't scale. On the DENSIFIED mesh the network yields 50 interior
  points (structure appears!) — but by then the field is past the F4 optimum and they nudge quality
  DOWN (p1+net2 geo 1.3097 vs p1 1.3080). Placement is not the binding constraint — saturation is.
  Hybrid net→greedy fill (net+p1): 1.3075, a hair better than p1 — within noise.

## Code added this session (all uncommitted, per no-commit rule)

- `src/validate/error_metrics.{h,cpp}` — `regionalSurfaceError` (shared wall-aware headline eye,
  `forEachTruthNode` walk dedup), `splitSoundingsFold` (CV split moved from tests, shared with lab).
- `src/validate/surface_diag.{h,cpp}` — `SurfaceDiag.measuredEdges` (fold-eye scope counter).
- `src/validate/upscale_audit.{h,cpp}` — `runUpscaleAudit(mesh, params)` overload,
  `alignedChartInput` extracted, chart-pure PRECONDITION documented.
- `tools/upscale_lab.cpp` (+CMake Release tree configured) — the lab: variants
  base/p1/bake/clamp/bake2/net/net+p1/p1+net2, `--real <chart> [budget]` CV mode.
  NOTE if the lab graduates into src/: `buildNetworkInput` is ~35 NLOC (over the 30 threshold);
  `strictlyInsideFace` mirrors refine.cpp's file-local strictlyInside — export it from refine.h then.
- `tests/error_metrics_test.cpp` — uses the shared split (twin deleted).
- Suite green after all changes (2/2 ctest, 49 s Debug). clang-format-18 applied to touched files.

## Recommendation to the author (the one decision this session cannot make alone)

Close the 063/085 gap in production: make `refine()`'s 600 Steiner points feed the REAL displayed
mesh (rebuild TIN + aniso field over the densified input in the pipeline, not a throwaway CdtInput),
so the viewer's z_geomorph and the headline measurement both live on the densified mesh. Measured
value: global −8.64% → +2.78% (bank +12.3%) on synthetic; naive CV −11% on the real chart. It
changes production viewer output → needs your /view gate. Everything else (bake variants, network
placement) measured honestly worse or marginal — parked in Findings with numbers.

Also queued as candidate follow-ups (small, independent):
- wall-corridor side-aware densification (F3: |posZ−negZ| mean 0.62 m of a real 5 m fault);
- locateFace walk loses nodes near severed wall adjacency on dense meshes (eye caveat, 2400);
- multi-fold CV sweep on 2-3 real charts before quoting F6 externally.

## Part 2 (author steer, 2026-07-06): why does ONE geomorph point not land on the source relief?

Author's verbatim expectation: a geomorph-inserted point should close AT LEAST ~50% of the gap
between plain interpolation and the true seabed; the measured single-digit percentages are the core
defect of the current geomorph, and the unit of investigation is ONE POINT, not the resurfaced mesh.

Setup per probe point (channel center / bank top / pit / smooth slope / arbitrary):
1. z_p1    — plain P1 interpolation at the point (the no-geomorph baseline);
2. z_geo   — what the geomorph formula proposes (what insertion would actually use);
3. z_truth — the source DEM grid at the same coordinate (the chart was fabricated from it).
Question: why is z_geo not near z_truth? Report gap = z_truth − z_p1, closure = (z_geo − z_p1)/gap,
and a TRACE of the formula internals at that point: which k-ring nodes contributed with which
weights, the raw estimate BEFORE clamping, and what the clamp cut. No whole-surface re-scoring.

Prime suspect (to verify FIRST, from aniso_estimator.h's own doc): the estimate is HARD-CLAMPED to
[min,max] of the containing face's CORNER depths. At a channel center the true bottom is deeper
than every corner (corners sit on/near contours) → the formula is FORBIDDEN by construction from
reaching the truth. If traces confirm, the honest clamp is the DEPARE interval of the bracketing
source isobaths (10..15 m allows everything within 10..15), not the face-corner span.

Invariants watched during any actual insertion: originals exact, isobath bracket, wrinkles.
Findings reported to the author in plain language (no jargon/anglicisms in chat).

## Part 2 findings (2026-07-06, all measured via anisoEstimateTrace + upscale_lab --spots)

**THE ANSWER: the k-ring clamp is the reason a geomorph point cannot land on the source relief.**
- Channel spot y=200: plain 15.000, truth 16.399; ALL THREE corner fits want 15.79-15.82 (right
  direction, ~57% closure) — clamped to the ring's deepest node = 15.00 (the contour level) → the
  correction is EXACTLY zero. Channel y=800 (inside the deepest closed 20 m contour): plain 20.000,
  truth 23.325, fits want 21.5-21.9 (~50% closure) — clamped to 20.00 → zero. The quadratic fit
  itself delivers the author's expected "at least half"; the clamp erases it precisely where
  geomorphology matters (between sparse isobaths and inside the deepest closed one).
- At scale (every 2nd truth node, |gap|>0.3 m): channel median closure 0.0%, 37.7% of nodes have a
  corner fit cut by the clamp, 37.3% have truth OUTSIDE every corner's ring range (structurally
  unreachable). Slope: 39.8% clamp-cut.
- **The clamp is not stupid — it guards real blowups:** near shore the raw quadratic reaches −38.8 m
  (truth 0.0). No-clamp replay: slope max|err| explodes to 177.6 m. So: don't remove — RE-BASE it.
- **Fix candidate (counterfactual replay, same fits, chart-interval bracket):** clamp to the chart's
  own isobath interval — between levels [L_i, L_i+1]; inside the deepest closed contour depth <
  next standard level (a deeper isobath would have been drawn — chart semantics give a BOUNDED
  headroom). Results: channel median closure 0→17.4%, mean|err| −17%; slope 3.4→34.1%, −18%;
  max|err| BETTER than production (4.93 vs 6.67 on slope). Full RMSE on the base mesh: channel
  1.3694→**1.1773 (beats plain 1.3000 by +9.4%)**, slope 1.4830→1.3665. One clamp change flips the
  channel sign with NO insertion at all.
- **Second, separate defect — banks:** 70.5% of bank nodes get a WRONG-DIRECTION correction
  (median closure −13.1%); k-ring stencils of hundreds of nodes (658 at the bank top) average the
  bank into the surrounding slope. Not affected by any clamp choice (bank numbers identical across
  all three variants). Needs stencil selectivity (candidate: #108 Channel/Ridge labels as a mask).
- **Author's "next insertion step" (insert-fixed: production 600 points, z = chart-bracket-clamped
  estimate; wall-path points use the side-aware wall read):** best surface of the session — global
  geo 1.2987 (prev best 1.3080), channel 1.1846, wall 3.4557; best conforming C0 TIN 1.3274; wall
  fault 5.00 m preserved; no new free-edge folds; bracket invariant holds BY CONSTRUCTION.
  **Honest worst-case (per the author's rule):** bank REGRESSES vs plain densification (0.6406 vs
  p1's 0.5220) — the wrong-direction bank corrections get materialized. Bank stencil fix must land
  before this insertion policy ships.

**New base-code surface:** `anisoEstimateTrace` (aniso_estimator.{h,cpp}) — same code path as the
production estimate, optional per-corner introspection (coh, ring size, ring range, raw fit,
clamped, contribution); stale header doc ("clamped to corner depths") corrected to the real rule
(k-ring range). Lab: `--spots` mode (typed spots + closure stats + counterfactual replays +
insert-fixed).

**Production fix proposal (needs author + a citation in DECISIONS):** replace nodeRange clamp in
vertexCorrection with the chart-interval bracket (levels must reach the estimator — AnisoField or
a parameter); keep everything else. Citation basis: standard chart-reading semantics of closed
contours (depth inside a closed isobath is bounded by the next standard level, else that isobath
would exist) — IHO S-4 / cartographic convention; verify exact source before landing.

## Part 2 CORRECTION (author steer, 2026-07-06): two regimes, and the earlier attribution was confounded

Author's architecture, now enforced in the lab: **case 1 = slopes** (the spline/estimator's ONLY
territory), **case 2 = flats** (terraces inside/between isobaths, bank tops) — built by the SEPARATE
thalweg/channel stage; the spline stays SILENT there and NO points are inserted there (production
placement already skips flat faces since 040).

Regime-split measurements (upscale_lab --spots, isFlatFace = the 040 flat definition):
- **My earlier "channel +9.4% via chart bracket" was mostly CASE-2 LEAKAGE** — the win came from
  flat channel-bottom nodes (1446/3827) where the bracket let the SPLINE do the thalweg stage's
  job. Author forbade exactly that; claim retracted. On the channel's SLOPING flanks the clamp is
  irrelevant (clampCut 2.3%) and the spline is NET WRONG: median closure −9.6%, wrong direction
  56.2%.
- **Case-2 budget quantified (the thalweg stage's prize):** channel flats hold mean |gap| 1.94 m,
  max 5.13 m (n=1446); slope-region flats 1.39 m mean (n=4256). Today's spline is ~harmless on
  flats (mean harm −0.008..+0.010 m) → silencing it is free.
- **Case-1 verdict on true slopes:** smooth-slope region works (+21.9% median closure) and the
  chart bracket genuinely helps its tails (mean|err| 1.079→0.975, max 6.67→4.93, clampCut 21.4%);
  channel flanks / bank flanks / near-wall are systematically WRONG-DIRECTION (56/69/70%).
- **Case-1 root mechanism (flank traces, coh=1.00 — confidently wrong):** at FLANK-y200 the truth
  needs −0.12 m (shallower); all three corners push +0.35..+0.49 (deeper). The quadratic MLS
  window (19-32 nodes) spans both flank and trough; its fitted curvature is the WINDOW AVERAGE, so
  the trough's curvature gets painted onto the flank. Kernel bandwidth h = mean incident edge of
  the SPARSE mesh ≈ feature width (channel σ=38 m) → smearing is structural. **This unifies with
  Part 1/F1: densification helped the field precisely because it shrinks h.** Fix directions for
  case 1 (not implemented): bandwidth from feature scale rather than mesh density, or
  densify-then-read (Part 1), or profile-aware local fit.
- **insert-case1** (silence on flats, bracket on slopes, side-aware wall): global 1.3422 — worse
  than plain densification p1 (1.3080); channel improvement disappears with flat-silence, as
  expected once the flat deepening is recognized as the thalweg stage's job. Insertion gains must
  wait for (a) the case-1 flank fix and (b) the case-2 thalweg stage.

Bottom line of Part 2 after the correction: the "50%" the author expects lives in TWO places —
the flats (case 2: 1.9-5 m, thalweg stage, biggest prize) and the slope tails (case 1: chart
bracket + bandwidth fix). The single-point eyes (anisoEstimateTrace + --spots) are now permanent
instruments; the regime split is enforced in every stat they print.

## Part 3 (author: "get to 60%, understand the path to 80%") — bandwidth sweep, 2026-07-06

Instrumentation: `AnisoParams.hScale` (kernel bandwidth multiplier over mean incident edge;
default 1.0 = historical, production untouched) + `upscale_lab --tune` (kRing x hScale x aMax sweep
scored by slope-only closure with the chart bracket, case-1 contract: flats and wall excluded).

**Round 1 (coarse, base + densified mesh):**
- base k2 h0.35: channel flanks −9% → **49.5%** median closure (wrongDir 56→22%, mean|err|
  0.99→0.68); bank flanks −16% → 22.0%; smooth slope 21.9 → 27.3%. THE window was the flank killer,
  as the flank traces predicted.
- kRing=1 gives banks their best DIRECTION (wrongDir 18.5%) — small radial features want a small
  isotropic window; kRing=3 is toxic everywhere (slope −23.6%). Different features want different
  windows — a single global knob is a compromise.
- **DENSIFIED MESH POISONS THE FIT (major insight, revises Part 1's F1 mechanism):** on the p1 mesh
  every configuration collapses to ~0-9% closure — inserted nodes carry P1-interpolated z, so the
  quadratic fit through them REPRODUCES the P1 plane (self-referential stencil). Part 1's field
  improvement over p1 was a small broad smoothing effect, not real per-point recovery. Consequence:
  the estimator must fit over ORIGINAL (information-bearing) nodes only — this is the concrete,
  measured justification for vertex provenance (#115).

**Round 2 (fine, base only):** channel PLATEAUS at 49-50% for h in [0.30, 0.40]; stronger
along-structure stretch (aMax 8/12) does not help the channel and hurts banks. The window knob is
exhausted: the residual ~50% sits in the FIT MODEL (window-average quadratic vs the true cross
profile), not in the window size.

**Real-data check (the reason hScale must NOT ship as a constant):** US4AK3DA held-out CV:
production +6.84% vs h0.35 +1.98% — the synthetic optimum is WORSE on the fjord chart (features
huge relative to mesh there; broad smoothing helps). NY sub-chart flips positive with h0.35
(+1.91% vs −56.45%), n=2 though. The knob's optimum is a function of LOCAL feature scale vs mesh
density — per-place, not per-build.

**The path 50 → 60 → 80 (understanding, as asked):**
1. **Adaptive bandwidth from local feature scale** (distance between neighboring source isobaths /
   local contour spacing), not a global multiplier — gives channel ~50% and banks their k1-like
   optimum SIMULTANEOUSLY, and transfers to real charts by construction. Expected: channel
   solidly >50, banks 20+ with right direction.
2. **Cross-structure profile model instead of window-average quadratic** — the raw quadratic's own
   target at flank spots is only ~55-60% of the gap (model bias vs the Gaussian-like profile).
   The architecture already reserves this: #092 contour-correspondence + slope lines (profile
   reconstruction between corresponding isobaths), #091 Hormann C1. This is the designed case-1
   mechanism; the MLS window is its generic stand-in. Expected: flanks 60-80%.
3. **Stencil provenance (#115):** original chart nodes only in fits — prerequisite for ANY
   refinement to coexist with the estimator (measured: P1-z nodes zero the fit).
4. **Case-2 coupling:** after the thalweg stage deepens flat cores (1.9-5.1 m), flank stencils gain
   legitimate deep anchors and their raw targets rise beyond today's 55-60% ceiling. Order matters:
   carve flats first, then slope profiles read them.

Verdict vs the author's targets: 60% is NOT reachable by knob-tuning alone (honest plateau at ~50%
on channel flanks, real-chart transfer fails for a constant); it IS the expected outcome of
(1)+(2). 80% additionally needs (3)+(4). Numbers above; production untouched (hScale default 1.0,
suite green).

### Part 3 addendum: adaptive-v1 measured (negative), real-chart tally for the narrow window

- **Adaptive bandwidth v1 (hLocal = BFS distance to nearest node with |dz|>0.5 m) LOSES to the
  tuned global on the synthetic** (channel 33.8% vs 49.5% at the same 0.35 fraction): that proxy
  measures the inter-isobath BAND width, which is LARGER than the mean edge — it widened windows
  where narrow ones win. The right feature scale is the CROSS-STRUCTURE spacing (along the
  gradient / between corresponding isobaths) — which is exactly #092's contour-correspondence
  machinery, not a quick knob. `AnisoField.hLocal` (optional per-vertex bandwidth base) stays as
  the plumbing for v2.
- **Real-chart held-out tally for hScale 0.35 vs production 1.0** (same mesh, field refit only):
  US5CA13M n=608: **−15.25% → +4.45%** (sign flip, the strongest real evidence of the session);
  US5NY1CM n=693: +3.96% → +5.17% (and p1-densified +5.88%); NY-sub n=2: −56% → +1.9%;
  US4AK3DA n=26: +6.84% → +1.98% (the one loss — deep fjord, features huge vs mesh).
  Weight of evidence: 0.35 is a better DEFAULT than 1.0 on shelf-scale charts; the fjord keeps the
  scale-dependence caveat alive → adaptive-v2 (cross-structure spacing) remains the principled fix.
- Production still untouched (hScale default 1.0, hLocal empty). Changing the default = author
  decision + DECISIONS entry (bandwidth constant recalibrated by held-out CV on 2 large ENC).

## Backlog hygiene disposition (2026-12-09)

Closed in `completed/` under the agent-applied #168 triage delegated in DECISIONS 2026-12-09. Verdict: superseded — the time-boxed research session completed on 2026-07-06; its open production decision was overtaken by the strip-densify arc (#145–#150) and then by the canonical insertion scheduler (#153).
