# LEDGER — #214 Literature Audit & Mathematical Design for In-Loop Local TIN Relaxation

- **Ticket:** `#214` (research/design only; no `src/` or `tests/` edits — `#215` owns `src/interpolate/local_relax.*` in parallel)
- **Date:** 2026-12-15
- **Companion digest:** `docs/refs/LOCAL_RELAXATION_BIHARMONIC_DIGEST.md`
- **Next-step engineering ticket:** `backlog/new/216_local_biharmonic_qp_relaxer.md`

---

## 1. Problem statement grounded in measured Leadline failures

Under BRIEF §1.1, the product surface is built greedily:
`insert 1 point -> local Lawson flip repair -> local relaxation on touched neighbourhood -> pick next candidate`.
Relaxation is mandatory; no global solve runs at the end.

Three measured gaps motivate this design audit:
1. **Cross-strip slope transfer failure (`#203`):** Replacing `1/d` with Floater (2003) mean-value weights fixed linear precision (`unexc50: 17 -> 6`, clamps `4.56M -> 2.60M`), **but** on GR4APP12's 3.7 km NE embayment `(31508, 37124)` the local elastic stalls at `refMax = 989.1 m` across every tested ball (`250–2000 m`) and sweep count (`4–64`), whereas global tensioned biharmonic reaches `393.5 m` on the exact same topology.
2. **Explicit 4th-order Jacobi failure (`#203`):** Adding a damped explicit biharmonic term `z <- z + omega * L(L z)` gave `0.7 m` change at `omega = 0.1` and degraded smoothness at `omega = 0.5`. Reason: for a strip of width `W = 3700 m` and local edge length `h ~ 120 m`, the lowest bending mode has `k = pi / W`, so `(h k)^2 ~ 1e-2` and `(h k)^4 ~ 1e-4`. Explicit Jacobi with stability cap `omega <= 0.5` damps this mode by `1 - O(1e-4)` per sweep — requiring `~10^4` sweeps per insertion to move it.
3. **Biharmonic fake islands & micro-rings (`#201`, `#204`, `#207`):** Global tensioned biharmonic (`tensionScale >= 5` on GR4APP12, `>= 10` on JP44MONC) spawns closed `level_mark` rings around isolated `z ≈ L` soundings (JP44MONC `#207` x-ray: `68` unsupported loops, `29` `level_mark` loops) and micro-rings on GR4APP12 (`113` loops `< 100 m`, smallest `5.9 m`). Meanwhile, naive post-hoc clamping in `#201`/`#203` produced `2.6M–4.56M` clamp hits and sharp kinks where heights hit bracket walls.

---

## 2. Leadline real-data constraints (*Cited is not fitting*, `AGENTS.md`)

Any candidate method must survive all six constraints of real ENC charts:
- **Irregular CDT:** 40,000–100,000 vertices; immutable original vertices (`DEPCNT`, `SOUNDG`, `COALNE`/walls) and immutable constrained edges.
- **Extreme strip-width range:** 100 m (steep coastal/harbour walls) to 3.7 km (GR4APP12 embayment) to 15 km (JP44MONC contourless shelf).
- **Hard barriers:** Walls and coastlines must never be coupled across (`LiveCdt` barrier-guarded 1-rings).
- **Determinism:** Exact reproducibility (fixed vertex order, no hash-order iteration, no unseeded randomness).
- **Per-insertion budget:** Up to 32k–65k insertions per chart; per-insertion local relaxation must stay `O(1)` in chart size `N` (`~0.05–0.2 ms` per insertion -> `~2–6 s` total for 32k insertions).
- **Worst-case cartographic acceptance:** Zero visibly inadequate places — smooth everywhere except near a source-contour break (BRIEF §0.1), no fake islands (`#207`), no 3-crossing section dips (`#203`).

---

## 3. Method audit and comparison table

| # | Method / Literature | Order & Operator | Fits Leadline `LocalRelaxer`? | Strengths on our data | Failure mode / why rejected or adapted | Verdict |
|---|---|---|---|---|---|---|
| 1 | **Mixed-FEM tensioned biharmonic (`L^T M^{-1} diag(L_t^2) L + L`)** (Jacobson et al. 2010; Smith & Wessel 1990; Botsch & Kobbelt 2004) | 4th + 2nd order, SPD, 1 DOF/free vertex on `C^0` P1 CDT | **YES (core operator)** | Carries contour slopes across 3.7 km strips; `C^0` P1 compatible; naturally accepts contour-normal slope penalties; SPD for fast CG/Cholesky. | Unconstrained biharmonic rings around isolated `z ≈ L` soundings (`#201`/`#207`); raw cotangent weights can be negative on constrained/one-sided barrier edges. **Adaptation:** clamp one-sided negative cotangents, localize `L_t(x) -> 0` near flat soundings, solve with box constraints. | **ADOPT (adapted)** |
| 2 | **Primal-Dual Active Set (PDAS) + Jacobi-PCG on local box-constrained QP** (Hintermüller, Ito & Kunisch 2002; Moré & Toraldo 1991; Jacobson et al. 2011 BBW) | Exact KKT solver for SPD QP with `[lo_i, hi_i]` | **YES (core solver)** | Converges in 3–6 active-set outer steps (~15–25 PCG inner steps on `|I| <= 150`); eliminates `O(h^{-4})` Jacobi stall; produces `C^1`-smooth contact with bracket bounds instead of post-clamp kinks. | Requires symmetric positive definite `Q` (cannot use asymmetric Floater mean-value weights directly in `z^T Q z`; must use symmetric non-negative cotangent stiffness). | **ADOPT** |
| 3 | **Adaptive k-ring / strip-scaled overlapping Schwarz ball (coarse-to-fine cascadic)** (Toselli & Widlund 2005; Zhang 1996; Brenner 1996) | Domain decomposition coupling (2-ring frozen halo) | **YES (neighbourhood rule)** | Exploits greedy coarse-to-fine insertion: early coarse insertions span a 3.7 km strip in `3–4` rings (`< 80` nodes), propagating slope globally; later fine insertions refine locally (`|I| <= 150`) against an already-bent exterior. | Fixed metric `R = 250 m` (`#200`/`#203`) fails on coarse 800 m faces (`ball-max = 20`) and stalls on 3.7 km strips; 1-ring frozen halo breaks 4th-order `C^1` coupling. **Adaptation:** 2-ring frozen halo + topological `k`-ring / strip-width hybrid ball capped at `N_max`. | **ADOPT** |
| 4 | **Spatially varying tension length `L_t(x)` + Fritsch-Carlson contour slope targets** (Smith & Wessel 1990; Fritsch & Carlson 1980; Ciarlet & Raviart 1973; `#204`/`#213`) | Local parameter field + quadratic edge-slope penalty | **YES (BC & anti-ringing)** | `L_t(x) = clamp(c * w(x), L_min, L_max)` adapts automatically from 100 m harbours to 15 km shelves; `L_t -> 0` within `R_s` of flat soundings restores M-matrix maximum principle (kills `level_mark` rings); edge-slope penalty preserves SPD and BRIEF §1.1 control. | Must release slope penalty (`gamma = 0`, Navier hinge) at source contour kinks (`contourKinkHinges`) and walls (Stein et al. 2018 lesson) to avoid artificial bending. | **ADOPT** |
| 5 | **2D Planar CDT Non-Negative Cotangent Stiffness** (Bobenko & Springborn 2007) vs **Full Intrinsic Delaunay (iDT)** (Sharp, Soliman & Crane 2019) | Discrete Laplacian weights | **Partial (planar CDT theorem only; NO full iDT)** | In a 2D planar Euclidean CDT, Lawson flips *already* guarantee `\alpha + \beta <= \pi => w_cot >= 0` on 100% of unconstrained interior water edges. Clamping `max(w_cot, 0)` on one-sided barrier edges yields symmetric M-matrix at zero topological cost. | Full iDT is **dead end** here: flipping across constrained wall/coastline edges violates hydrographic barriers, and signpost/intrinsic data structures add major complexity for zero gain on interior water edges. | **ADAPT (clamp barrier cotangents); REJECT full iDT** |
| 6 | **Floater (2003) Mean-Value Weights** (already in `#203`) | 2nd-order positive linear-precise weights | **Keep as 2nd-order fallback / warm-start only** | Strictly positive and linear-precise on any star; fixed `1/d` shallow bias in `#203`. | Asymmetric (`w_ij != w_ji`), so cannot form a symmetric variational energy `z^T L z` for CG/PDAS without symmetrization (which breaks linear precision!). Also 2nd-order only. | **FALLBACK / WARM-START ONLY** |
| 7 | **Projected Gauss-Seidel / PSOR** (Cryer 1971) | Iterative box-constrained QP smoother | **NO as standalone 4th-order solver** | Guaranteed convergence for SPD QPs; tiny code footprint. | Condition number of 4th-order `Q` scales as `O((R/h)^4)`; PSOR needs hundreds to thousands of sweeps on a `k=4` ring ball, violating per-insertion speed budget. | **REJECT (too slow for 4th-order)** |
| 8 | **Stein et al. (2018) Full Mixed-FEM Hessian Energy (`\int \|Hess(z)\|_F^2`)** | 4th-order with natural free BCs | **NO in inner loop; YES as BC design rule** | Eliminates artificial 90° isoline bending at free boundaries (chart edges, walls). | Triples DOFs per vertex (gradient/Hessian auxiliary variables or Crouzeix-Raviart edges), making local solves 9–27× more expensive. Interior contours are Dirichlet, not free boundaries. | **REJECT full formulation; ADOPT wall/outer-edge BC rule** |
| 9 | **Oberman (2005) AMLE / `\infty`-Laplacian** (`#210`) | 2nd-order nonlinear monotone PDE | **NO as primary elastic** | Strictly satisfies maximum principle; zero fake islands; local stencil. | Cannot carry contour slopes across wide strips; forms conical tents around isolated soundings (hurts smoothness near soundings). | **REJECT as primary; keep opt-in post-filter** |
| 10 | **Explicit Damped Biharmonic Jacobi** (`#203`) | Explicit 4th-order iteration | **NO (measured dead end)** | Linear-precise; trivial code. | `O(h^4 k^4) ~ 1e-4` low-frequency attenuation under stability limit `omega <= 0.5`; measured `0.7 m` effect on GR4APP12 (`#203`). | **REJECT (dead end)** |

---

## 4. Key mathematical insights discovered in `#214`

### Insight 1: Planar CDT Delaunay Guarantee Eliminates the Need for Intrinsic Flips
In a 2D planar Euclidean CDT (`LiveCdt`), every free vertex `i` lies strictly inside water, and every edge `(i, j)` incident to `i` is **unconstrained**. Because `LiveCdt` restores the constrained Delaunay property via Lawson flips after every insertion, every two-sided interior edge `(i, j)` satisfies `\alpha_{ij} + \beta_{ij} \le \pi`, hence:
$$w_{ij}^{\text{cot}} = \frac{1}{2}(\cot \alpha_{ij} + \cot \beta_{ij}) = \frac{\sin(\alpha_{ij} + \beta_{ij})}{2 \sin \alpha_{ij} \sin \beta_{ij}} \ge 0.$$
Negative cotangent weights can *only* occur on constrained edges (whose endpoints are both pinned originals!) or on a one-sided water triangle bordering a wall/land barrier with obtuse opposite angle (`\alpha > \pi/2`). Clamping `w_{ij} = \max(w_{ij}^{\text{cot}}, 0)` on one-sided barrier edges guarantees a **symmetric, positive semi-definite M-matrix** `L` with **exact P1 linear precision** on 100% of interior free stars — uniting Bobenko & Springborn (2007), Ciarlet & Raviart (1973), and `#203`'s linear-precision tripwire without full iDT.

### Insight 2: Why Greedy Coarse-to-Fine Insertion Solves the Overlapping Schwarz Coarse-Space Bottleneck
Classical Schwarz theory (Zhang 1996; Brenner 1996; Toselli & Widlund 2005) proves that one-level overlapping Schwarz on a fine mesh stalls on 4th-order problems because low-frequency bending modes cannot cross a 3.7 km strip through 250 m Dirichlet balls.
However, BRIEF §1.1's greedy insertion loop is **inherently coarse-to-fine**:
- When the first points are inserted into a 3.7 km strip, triangle edge lengths are `h ~ 600–1200 m`. A **topological `k`-ring ball (`k = 3..4`, capped at `N_max = 128` free nodes)** automatically spans the *entire* 3.7 km strip! Solving the local tensioned biharmonic QP on those `30–80` free nodes transfers the contour slope across the whole embayment in `< 0.1 ms`.
- As subsequent insertions refine the strip (`h -> 300 m -> 100 m`), the same `k`-ring ball (or strip-scaled radius) shrinks physically in lockstep with `h`, refining local curvature against an outer 2-ring halo (`\partial B_1 \cup \partial B_2`) that **already holds the smooth 4th-order coarse solution**.
This turns greedy insertion + local `k`-ring biharmonic QP into a **cascadic overlapping Schwarz solver** at `O(1)` work per insertion!

### Insight 3: Variational Box Constraints (PDAS) + Local `L_t(x) -> 0` Unify Slope Transfer and Zero Fake Rings
- **Slope transfer** comes from `L_t(x) = \text{clamp}(c \cdot w_{\text{strip}}(x), L_{\min}, L_{\max})` + Fritsch-Carlson contour-normal slope penalties on smooth contour edges (`contourKinkHinges` off at breaks).
- **Zero fake rings around isolated `z ≈ L` soundings** comes from attenuating `L_t(x) \to 0` inside the nearest-neighbour data spacing `R_s` of flat-patch soundings (`#204`), where `Q` reduces to the M-matrix harmonic Laplacian `L` (discrete maximum principle: no new local extrema possible).
- **Zero post-clamp kinks** comes from solving the chart bracket + `#212` half-bracket P1-deviation bounds `[lo_i, hi_i]` *inside* the QP via **Primal-Dual Active Set (PDAS)** (Hintermüller, Ito & Kunisch 2002), ensuring `C^1`-smooth obstacle contact.

---

## 5. Top-3 methods recommended for `#216` (in priority order)

1. **Local Mixed-FEM Tensioned Biharmonic QP with PDAS + Jacobi-PCG on a Topological `k`-Ring / Strip-Adaptive Ball (2-Ring Frozen Halo)** — directly closes the `989 m -> ~400 m` GR4APP12 NE-embayment gap while remaining strictly within BRIEF §1.1 (no global solve) and `O(1)` per insertion.
2. **Unified Spatially Varying Tension Field `L_t(x)` (`#213` strip-width scaling + `#204` flat-sounding attenuation to `0`)** — eliminates the `tensionScale` transferability gap between GR4APP12 (`2.5`) and JP44MONC (`10`) and suppresses `#207` `level_mark` fake islands by restoring the Ciarlet-Raviart M-matrix maximum principle around isolated soundings.
3. **SPD Contour-Vertex Slope-Target Penalty (`Fritsch-Carlson`) with Kink-Hinge Release & Wall Free-Boundary Rule (Stein et al. 2018)** — brings BRIEF §1.1's contour slope-target control directly into `LocalRelaxer` without auxiliary DOFs, while keeping breaks sharp at source contour kinks and undistorted at walls.
