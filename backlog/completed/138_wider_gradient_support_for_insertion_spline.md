# 138 — Reach the insertion spline's gradient past the edge zone: catch резаки/наклоны the 1-ring can't see

> **Closed 2026-12-18 as superseded: under BRIEF §1.1 an inserted point's height is what the relaxation settles, not an insertion spline; how far slope evidence reaches is now a question about normals at the source data (#227).**

- Complexity: medium — lab-only ρ integration-scale knob on the 1-ring gradient/steering builder (`vgrad`/`vertexDirections`) + existing eyes; literature-gated (isotropic widening predicted to lose, only anisotropic breakline-guarded reach has a basis, §7). No production touch.

**Status:** new · **Author idea:** 2026-07-18 · **Owner:** — (Opus-researcher class: build the instrument, drive the ladder, write the verdict)

> **Author, 2026-07-18 (verbatim):** *"при построении сплайна для вставки Штейнера использовать не
> только входящие в зону ребра градиенты — но и дальше, чтобы учитывать возможные резаки и наклоны.
> просто исследование на нашей синт поверхности."*
>
> **Sibling split (author, 2026-07-18):** the #131 earmark *"беру bridge-треугольники (данные
> указывают туда)"* became **#139** — the topology / **where-to-insert** task (which faces get a new
> Steiner point). **#138 is its z-mechanism sibling: how the insertion spline sets that point's
> height** — specifically, how far its gradient support reaches. Keep them separable; §0 explains why
> they are the same finding seen from two ends.

## 0. Why this task exists — the #131 scoreboard pointed away from estimators, at topology (#138 = the z-half of that, #139 = the where-half)

`geo_scoreboard` (#131) settled the estimator zoo on v2: naive is the floor almost everywhere; ct
wins only where curvature is *anchored*, loses where it must be *invented*; a PERFECT category-gated
ct improves the whole field by **1.25 %**. The estimator lane is nearly mined out on this fixture.
What the table pointed at instead: **flat+channel hold 14.7 % of the total error on 4.7 % of nodes,
and no depth rule moves them.** The profile eye showed why — at the channel entrance the chart *has*
the information (2/5/10 m isobaths crowd around the mouth, axis soundings pin the 12 m bed), but the
coarse TIN has no bed node until 120 m in; faces **bridge rim→rim and rim→shore**, and naive reads
4.8 m where truth is 12. JOURNEY's own words: *"A z-rule on a face whose corners never sampled the
bed cannot recover it — the error is topology, and the cure is the product thesis itself: insert
points between the contours."*

**This is the frame today's message sits in.** "Использовать градиенты дальше" and "данные указывают
туда" are the same sentence: the **local edge zone does not carry the incision signal; the data
further out does** — the axis sounding that pins 12 m, the crowding isobaths at the mouth. The
insertion spline should *reach* for that data so the inserted point can descend into the резак (the
channel incision / escarpment) instead of floating on the rim-to-rim bridge. **#139 asks which faces
get the point; #138 (this task) asks how far the spline reaches to set its z** — research on v2 only.

## 1. Where this lives in the code (grounding, not a guess — anchors verified 2026-07-18)

The gradient/normal that shapes the inserted-vertex z is per-vertex and, today, accumulated over the
**immediate 1-ring only** — two distinct quantities:

- **Steering direction** — `vertexDirections` [geomorph/anisotropy.cpp:35-60](../../src/geomorph/anisotropy.cpp#L35-L60):
  structure tensor `S(v) = Σ_f A_f g_f g_fᵀ`. Each half-edge adds its face gradient to its **origin
  vertex only** → the sum is the fan of faces directly incident to `v`; header contract
  [anisotropy.h:26-27](../../src/geomorph/anisotropy.h#L26-L27) says *"…over 1-ring."* `solve2x2` →
  `theta` + `coherence`. Consumed by `vertexSteer` [aniso_estimator.cpp:55](../../src/interpolate/aniso_estimator.cpp#L55).
- **Endpoint gradient `vgrad`** — `ringNormalEqs`/`mnkGrad` [aniso_estimator.cpp:208-268](../../src/interpolate/aniso_estimator.cpp#L208-L268):
  least-squares plane over the incident half-edges (walls skipped), fallback = avg incident face
  gradient. **Also 1-ring only.** This is the endpoint slope for every C1 spline — CT `tang()`
  [clough_tocher.cpp:26](../../src/interpolate/clough_tocher.cpp#L26), Nielson side-vertex
  [nielson.cpp](../../src/interpolate/nielson.cpp), Coons `edgeCurve`
  [coons.cpp:16](../../src/interpolate/coons.cpp#L16), Powell-Sabin, TangentBlend.
- **The only reach that already exists** is the MLS *value*-fit support — a k-ring BFS, default
  **k=2** (`kRingNodes` [aniso_estimator.cpp:379](../../src/interpolate/aniso_estimator.cpp#L379),
  `AnisoParams::kRing=2`). **That widens the VALUE stencil, not the direction/normal that shapes the
  curve** — a separate knob. HSS is gradient-free (distance-to-contour), outside this task.

In structure-tensor language (digest §J) both quantities use **integration scale ρ = 1-ring**. #138
is about ρ, and only ρ, for the direction and the spline endpoint gradient.

## 2. The hypothesis, the honest tension, and why the naive form is predicted to lose

**H:** a wider derivative support lets the spline see a резак/наклон beyond the 1-ring and place the
inserted point better. **Three prior measurements bound this — do not re-measure them:**

- **#117:** isotropic bandwidth ≈ feature width **smears** the feature (~50 % closure ceiling).
- **#127b:** *perfect* normals buy ≈½ digit on the mean but **worsen MAX error** — 1-ring derivative
  quality is already near-ceiling; the problem is not derivative noise.
- **#123:** the HSS distance-diagonal is already the correct between-contour conditional mean;
  curvature not locally sampled cannot be recovered from cross-contour position.

**The sharp tension with §0 that #138 must resolve, not paper over:** JOURNEY says the bridge-triangle
bed is a *topology* miss that **no z-rule recovers**, because the face's corners never sampled the
bed. A wider gradient support changes that **only if the widening reaches a node that DID sample the
bed** (the axis sounding). So the real, falsifiable fork is:

- **(i) reach-includes-the-bed:** the widened support pulls in the bed-sampling sounding / a
  descending isobath, and the inserted point descends toward truth. Then "reach further" is the fix
  and it is literally "данные указывают туда." **OR**
- **(ii) reach-still-blind:** even the widened ring holds no bed node, so — exactly as JOURNEY warns —
  the height cannot be recovered by any z-rule; the cure is to **insert a bed node first** (change
  topology, the product thesis N→N+1, [[geo-chooses-z-not-a-surface]]) — that is **#139**'s job — and
  #138's reach then only sets *that* node's z. The wider spline is a consequence of insertion, not a
  substitute for it.

And the literature-honest widening (digest §J: Weickert integration scale ρ; Jones-Durand-Desbrun
feature-preserving bilateral) is **anisotropic + breakline-guarded** — reach **along** the coherence
direction / isobath tangent, and let a dihedral breakline (#055 crease detector) **stop** the reach so
a резак is not averaged *across*. Isotropic widening is predicted to smear (⇒ #117); it is the control
arm, not the hypothesis. #138 is the sibling of **#136** on the same endpoint derivative — #136 fixes
the *direction* of the 1-ring tensor, #138 its *reach*.

## 3. Промер (a research question needs an instrument first — memory instrument-to-see-mismatch)

Eyes exist; the missing piece is a **lab-only integration-scale knob** on the gradient/direction
builder (NOT production):

1. **The knob.** A lab parameter — integration scale / gradient-ring `ρ ∈ {1(=today), 2, 3}` × mode
   `{isotropic, along-coherence, breakline-guarded}` — recomputing `vertexDirections`/`vgrad` over a
   wider (guarded) neighborhood. Exercise via `point_probe`/`point_lab` only, through a clean staged
   rebuild (like `insertProbe`), never in-place — determinism is the invariant at risk.
2. **The bridge-triangle case first (§0's node).** At the v2 channel entrance, print for the bridging
   face: does any ρ pull the axis sounding / a descending isobath into the support (fork i vs ii)?
   Report inserted-z vs truth (12 m) at ρ=1..3 per mode. This is the task's headline промер.
3. **Direction/normal readout on a cut.** `case1_profile v2` already prints a **NORMALS block** (the
   endpoint tangents the splines read). Run across the dredged-channel wall (резак) and the tanh
   escarpment / Dean slope (наклон) at ρ=1 vs ρ>1: does the wider support turn the endpoint slope
   toward the incision, or flatten everything?
4. **Point microscope on beyond-ring features.** `point_lab v2 --at X Y --z geo` at points whose
   1-ring is smooth but whose *next* ring holds the channel wall / escarpment.
5. **Worst-case, not the one node.** `worst_cell v2` argmax-nodes + `case1_field v2` whole-field —
   every mode scored where it HELPS **and** where it REGRESSES (memory worst-case-not-average).

## 4. DoD (the intent's quantifier — no pre-authored escape hatch)

A verdict, backed by the промер, that (a) decides fork **(i) reach-includes-the-bed** vs **(ii)
reach-still-blind ⇒ needs an inserted node** at the bridge-triangle, and (b) chooses among **A**
(1-ring suffices), **B** (isotropic wider — control), **C** (anisotropic breakline-guarded wider).
A widening is **accepted only if**, on v2:

- it moves the **bridge-triangle / beyond-1-ring feature** (channel bed, escarpment, bank-into-slope)
  strictly closer to truth than the ρ=1 baseline at §3.2–3.4, **and**
- it shows **zero regression** on every smooth stratum (Dean strip, plateau, mid-slope) — the
  whole-field `case1_field` worst-cell not worse than baseline.

Otherwise the honest verdict is **A / reject the widening** (or **fork ii** — the win needs topology,
not a wider z-rule), recorded with numbers in ALGO_WIKI (the #138 row is PLANNED) + JOURNEY, task →
completed as a measured negative (a recorded negative is a step, not a fork to the author —
[[iterate-hypotheses-no-forks]]).

## 5. Kill criteria

- Isotropic widening (B) only reproduces the #117 smearing on v2 → drop B.
- Guarded widening (C) does not beat ρ=1 on the beyond-ring feature, **or** regresses any smooth
  stratum → reject for v2, record why, stop. Do not chase onto real charts (author scoped this to
  synthetic; #127b/#123 already put the real-chart ceiling low).
- If the bridge-triangle turns out to be **fork ii** (no ρ reaches a bed node), #138's z-reach is not
  the cure — hand **#139** (the topology / where-to-insert task) the evidence; do not force the z-rule
  to do a job the data forbids.

## 6. Guardrails / scope discipline

- **No production change.** All of §3 is a lab knob + existing eyes (the #136/#125/#122 pattern). A
  production reach change is a SEPARATE task this evidence would justify — or not.
- **Determinism.** Any wider-neighborhood recompute is a staged rebuild, never in-place mid-fit.
- **Isolate from #136 and #130.** Pick beyond-ring test points where the 1-ring *direction* is not the
  confound (#136) and no coastline sits in the widened stencil (#130), so a win/loss is attributable
  to *reach*.
- **Report values, form the verdict yourself** (canon #100).

## 7. Literature (done first, per the research loop — read before coding)

Full digest: `docs/refs/TIN_INTERPOLATION_SMOOTHNESS_DIGEST.md` **§J** (integration scale ρ; bias–
variance of the derivative stencil; feature-preserving anisotropic widening). Verdict + candidate
entry: `docs/ALGO_WIKI.md` ("Wider derivative support for the insertion spline"). Cites: Weickert
1999 (structure-tensor integration scale); Jones-Durand-Desbrun 2003 + Fleishman 2003 (feature-
preserving bilateral, reach-along-not-across); Stead 1984 (gradient-from-scattered-data, already KB);
Wood 1996 (multiscale morphometry window). Relates: [[case1-estimator-status]], #131 (the scoreboard
that earmarked this), **#139 (bridge-triangle where-to-insert sibling — fork ii hands off to it)**,
#136 (sibling — direction), #117 (measured smearing cost), #123 (HSS conditional mean), #127b (normal
ceiling), #122 (the microscope ladder / eyes), [[geo-chooses-z-not-a-surface]] (the product thesis).
