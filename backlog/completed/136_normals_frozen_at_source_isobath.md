# 136 — Inserted points on elastic: do they inherit a frozen "downhill" normal, and should heights relax?

- Complexity: hard — research: a NEW relaxation mechanism (inserted-point z as an elastic DOF that settles under the surface), not a knob on existing code; the frozen-normal over-deepening at v2 (198,200) is the first probe of the general principle. Investigation + design before any production touch.

**Status:** new · **Author idea:** 2026-07-17 (in /view on the #125 defect @ v2 (198,200)) · **Owner:** —

> **Author, 2026-07-17 — the bigger frame this sits inside (stated long before, restated here):**
> inserted points should be held **loose, "as if on elastic"** — originals are pinned exactly (the
> consistency invariant), but an inserted point's z is a DEGREE OF FREEDOM that can move if the
> surface around it pulls on it. *"Самое главное для построения каналов и тальвегов — это должно
> работать."* The frozen-normal question below is one instance of a general principle: the surface
> settles, and inserted heights relax under it. See §7 — that principle, not just the normal, is the
> real subject; the normal is where it first became visible.

## 1. The observation that started it

Looking at the one-insertion scene (`viewer-export-insert v2 198 200`, the `why/*` layers): geo puts the
point at **4.39 m**, DEEPER than both truth (3.85) and naive (3.72). The author's read of the picture:

> "гео уходит глубоко, потому что у нас направление идёт ВНИЗ, а не вдоль как на самом деле. И это
> потому что у нас от верхней изобаты идёт вниз отрезок; а если бы там вставили точку сначала — то
> нормаль уже была бы другая."

In our words: the estimator's steering direction at a source-isobath vertex is built from the faces
incident to that vertex, and on a between-contour strip those faces all **descend** from the upper
isobath toward the lower one. So the "structure direction" the fit stretches along points **down the
slope, not along the isobath**. The fit then leans downhill and over-deepens. Had a point been inserted
in the strip FIRST, the incident faces (and hence the normal/direction) at the neighbourhood would
already be different — flatter, more along-contour — and the next fit would lean less.

**This is a hypothesis about a feedback the pipeline does NOT currently have**, and it may be right or
wrong. The task is to find out, not to assume.

## 2. Where this actually lives in the code (grounding, not a guess)

- **Steering direction** per vertex: `vertexDirections` in
  [geomorph/anisotropy.cpp](../../src/geomorph/anisotropy.cpp) — accumulates a structure tensor
  `S = Σ_f area(f) · ∇z_f ∇z_fᵀ` over the faces `f` incident to vertex `v`, then `solve2x2` returns
  `theta` (dominant eigenvector) + coherence. **The per-face gradient `∇z_f` is the input**, and on a
  between-contour face it points across the strip (upper rung → lower rung).
- **Consumed by** `vertexSteer` ([interpolate/aniso_estimator.cpp](../../src/interpolate/aniso_estimator.cpp)):
  `theta` sets the anisotropy axis, coherence scales the whole MLS correction (`coh→0 ⇒ exactly naive`).
  The kernel stretches ALONG `theta` — so if `theta` is "downhill" rather than "along-isobath", the fit
  gathers support down the slope and pulls the estimate deeper.
- **Static by construction:** `af.dirs` is computed once on the BEFORE mesh (`buildLabScene` /
  `buildStage4Mesh`). Inserting a point does NOT recompute the directions of the source vertices whose
  incident-face set just changed. That is exactly the "frozen normal" the author suspects.

NB the specific #125/(198,200) node is ALSO contaminated by the coastline-crossing stencil (#130) — keep
these separate. #130 is "the fit eats land"; #136 is "the fit leans downhill because the direction is
cross-strip". A node far from any coast (e.g. an interior bank/escarpment strip) isolates #136 alone.

## 3. The dilemma to resolve (the author named it)

> "нужно ли модифицировать нормали на изобаре при вставке гео точек?"

Two horns, and the task must produce EVIDENCE for one, not pick by taste:

- **A — leave directions frozen (status quo).** Simpler, deterministic, no feedback loop. If the
  over-deepening is small or not actually caused by `theta`, do nothing.
- **B — recompute the local direction field after (or as part of) insertion**, so a freshly inserted
  strip point flattens the steering of its neighbours before the next fit. Risks: a feedback loop
  (order-dependence, non-determinism if not carefully staged), cost, and it edifies a moving target.
  A cheaper variant of B: don't recompute — CORRECT the direction at build time so between-contour
  vertices steer along-isobath (the contour tangent) instead of down-gradient, independent of insertion.

The cheap-B variant is worth stating because it may capture the same win without any insertion-time
feedback — if the real bug is just "structure tensor of a monotone slope has no along-contour signal, so
theta defaults to cross-strip", then the fix is a better direction prior, not a recompute loop.

## 4. Промер (this task is a research question — it needs an instrument before an answer)

The eye already exists: `point_lab --at WX WY` prints `grad=(gx,gy)` and the geo value; the one-insertion
`/view` scene shows the `why/geo` marker vs truth. Add what is missing to MEASURE the hypothesis, do not
reason about it in the abstract (memory instrument-to-see-mismatch):

1. **Direction readout.** Have `point_lab` (or the insert probe) print, at the pick's face corners, the
   steering `theta` and coherence and the angle between `theta` and the **local isobath tangent**. The
   hypothesis predicts: at an over-deepening node, `theta` is ~perpendicular to the isobath (points
   cross-strip), not along it. Falsifiable: if `theta` is already along-contour there, the author's
   mechanism is wrong and B buys nothing.
2. **Counterfactual insert.** Insert a strip point, RECOMPUTE `af.dirs` on the after-mesh, and re-read
   geo at a nearby second point. Hypothesis predicts the second read leans downhill LESS after the first
   insertion. This is variant B measured on ONE step — no loop, no production change — the minimum test
   of "would updating normals help."
3. **Direction-prior counterfactual.** Override `theta` at the strip vertices to the isobath tangent
   (cheap-B), re-read geo, compare |geo−truth| to the frozen-direction baseline. If this alone recovers
   most of the over-deepening, the recompute loop (B) is not needed.
4. **Worst-case, not the one node.** Run over a set of over-deepening strip nodes (the `worst_cell`
   argmax nodes are a ready list) — report where each variant helps AND where it regresses. One node
   proving the mechanism is not the same as a fix that is safe everywhere
   (memory worst-case-not-average).

## 5. Guardrails

- **Isolate from #130.** Pick at least one test node with NO coastline in its k-ring, so a win/loss is
  attributable to direction and not to land-in-stencil.
- **Do NOT touch production in this task.** All of §4 is measurement (point_lab / insert probe / a lab
  override), exactly like #125/#122. A production change to `vertexDirections` or an insertion-time
  recompute is a SEPARATE task that this one's evidence would justify — or not.
- **Determinism is the thing at risk in variant B.** If any measurement recomputes directions, it must
  be a clean staged rebuild (like `insertProbe`'s `buildMeshFromCdtInput`), never an in-place mutation
  mid-fit — same-input-same-output is a stated project invariant.
- **Report values, form the verdict yourself** (canon #100): the instrument prints theta/angle/geo; the
  agent decides A vs B vs cheap-B from the numbers.

## 7. The general principle behind it — inserted points on elastic (the author's real subject)

The frozen normal (§1–§5) is the narrow, testable entry point. The author's wider idea: **the inserted
points form a relaxable layer over a pinned skeleton.**

- **Pinned:** every original sounding / contour / coastline / wall vertex — z fixed exactly (the
  consistency invariant, CLAUDE.md §"What verified means"). These are the elastic's anchors.
- **Free:** each inserted point's z is a degree of freedom. After insertion, the surface is allowed to
  **settle** — an inserted height moves under the pull of its neighbourhood (curvature / gradient /
  along-feature continuity) until it stops, subject to staying inside its chart-interval bracket
  (the HANDOFF §2 contract — relaxation may not push a point out of [l1,l2]).
- **Why it matters most for channels/thalwegs:** a thalweg is BUILT on the strip
  ([[thalweg-on-flat-no-crossing]]) and a channel bed wants a *continuous downhill* long-profile. Points
  placed independently (each fit in isolation, frozen normal and all) give a lumpy bed; a relaxation that
  lets inserted heights equilibrate along the feature is what makes the channel read as a channel. This
  is the author's "это должно работать" — the elastic is not cosmetic, it is what makes the routing
  layer coherent.

**Relation to the normal question:** a static downhill-leaning direction (§2) is one *force* in this
elastic — it biases where each point wants to sit. Recomputing directions after insertion (variant B) is
a crude, single-shot version of letting the system relax. The full principle is: don't freeze OR
one-shot-recompute — let the free heights find equilibrium. §4's counterfactuals (2 = recompute-once,
3 = better prior) are the first two rungs toward measuring whether a full relaxation earns its cost.

**Scope discipline (unchanged):** this is still a RESEARCH task. A relaxation solver is a large,
determinism-sensitive addition (iteration order, convergence, bracket clamping every step) — it is NOT
built here. What §4 delivers is the evidence that the elastic is needed and roughly what force dominates
(direction bias vs neighbour curvature), which is the prerequisite for scoping a real relaxation task.
Prior art to cite before any solver: Laplacian/fairing smoothing with hard constraints, elastic-membrane
/ thin-plate energy minimisation over a TIN with fixed boundary nodes — search the KB first
([[check-kb-before-searching]]), digest, then ALGO_WIKI verdict, per the research loop.

## 6. Why this is worth a task, not a quick patch

It sits on a real fork with a determinism cost on one side, and the mechanism (structure tensor of a
monotone between-contour slope) is plausible enough to test but not obvious enough to assume. The output
is a decision — freeze / recompute / better prior — backed by a промер, and (if B or cheap-B wins) a
justified production task. Ties into the standing estimator finding
([[case1-estimator-status]]: "geo smooths features"): a downhill-leaning direction is one concrete
reason it does.


## Verdict (2026-11-30 — FOLDED into #147)

CLOSED (folded). The "inserted points on elastic" principle (`Original` chart nodes pinned exact,
`Inserted` heights relaxing deterministically within their `[L1, L2]` chart bracket) is materialized
as a synchronous order-independent solver in **#147**
(`backlog/new/147_sounding_aware_elastic_strip_relaxation.md`), superseding sequential insertion-time
normal recomputation. Moved to `backlog/completed/` as the conceptual reference.
