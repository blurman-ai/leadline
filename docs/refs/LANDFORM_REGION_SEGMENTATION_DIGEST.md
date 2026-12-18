# Continuous chart-only landform regions on a P1 TIN — public-literature digest and method shortlist

Compiled 2026-12-15 for backlog `#219` (Stage 4 GEOMORPH research; no product code).
**REFERENCE ONLY — not ground truth.** Every external method/claim carries a provenance flag:
`[full text verified]` (public PDF/XML/standard text read in this pass), `[metadata verified]`
(Crossref/OpenAlex/proceedings/DOI record fetched in this pass, full text not read), or
`[from project docs]` (already verified in an existing `docs/refs` digest; not re-read here).
The machine-checkable citation log is `backlog/glm/219/CITATION_LOG.md` and
`backlog/glm/219/citation_check_output.txt`.

Inputs assumed everywhere below are **chart-only**: source `DEPCNT` contours and their levels,
`DEPARE` polygons, `SOUNDG` soundings, `WALL`/`LNDARE`/coast barriers and the chart boundary, plus
the product P1 constrained-Delaunay TIN built from them (`LiveCdt`). Depth `z` is positive downward,
so a deeper point has larger `z`. No held-out truth raster, no dense survey, no raster pipeline step.

---

## 1. Operational definition: "continuous stable region" on a P1 TIN

Let `u_r : V -> [0,1]` be a per-vertex soft membership for regime `r`, extended over the mesh by P1
barycentric interpolation `u_r(x) = sum_{i in T} lambda_i(x) u_{r,i}`. On synthetic scenes the truth
`T_r subset Omega` is a measurable region on the same mesh (area-weighted). On real charts `T_r` is
absent; only source-visible control zones (#217) are used, never as truth. **Depth band (author rule
2026-12-15, AGENTS.md):** all synthetic scenes, control zones and gates in #220/#221 stay inside the
product cap `maxDepth = 50 m` (#082) — no 100 m hidden-isobath scenes/gates; legacy 100 m tables in
#203/#215/#216/#217 are history only. All candidates are scored
with **the same area measure and the same mesh**; comparisons across families use the same truth
`T_r` and the same level set.

**Definition.** `u_r` represents a *continuous stable region* at operating level `tau` (default
`tau = 0.5`; diagnostics also at `tau = 0.3, 0.7`) when:

1. **Identity / calibration.** Soft agreement with truth is high (soft IoU and Brier below), not just
   at one point.
2. **Coherence.** `S_tau = {x : u_r(x) >= tau}` has the same number of area-bearing components as
   truth (no triangle speckle, no false islands), and no component is a thin ladder of separate faces.
3. **Containment / leakage.** Little area of `S_tau` lies outside `T_r`, and penetration beyond
   `dT_r` (or across a charted contour/wall) is bounded in metres relative to the chart's own
   strip width `w_chart` (median distance between bracketing rungs, #217).
4. **Finite smooth transition.** The 0.1–0.9 transition band has a finite effective width comparable
   to a mesh edge and small compared with the landform width; there is no mesh-edge cliff (a
   per-face label does not count as continuous merely because it was stored at vertices).
5. **Stability.** The field survives sounding decimation, mesh refinement/coarsening and small
   parameter perturbation with little change in agreement/components.
6. **Directional nesting.** On nested scenes, child and parent memberships are distinguishable in a
   measured cross-talk matrix, with *different* penetration for `r` into `s` versus `s` into `r`.

### 1.1 Exact metrics (to be implemented identically for every candidate in #220/#221)

Write `|A| = integral_A dA` over P1 triangles, `A_T` triangle area, `h_med` median mesh edge length,
`w_chart` local chart strip width (#217, or the scene's declared feature width when truth is known).

- **Soft agreement**
  - `softIoU(r) = |min(u_r, 1_{T_r})| / |max(u_r, 1_{T_r})|` (Lebesgue integral over P1 mesh;
    equivalently `sum_T A_T * ...` with P1 min/max or subcell quadrature).
  - `Brier(r) = (1/|Omega|) * integral_Omega (u_r - 1_{T_r})^2 dA`.
  - thresholded precision/recall at `tau`: `P_tau = |S_tau cap T_r| / |S_tau|`,
    `R_tau = |S_tau cap T_r| / |T_r|`, `IoU_tau = |S_tau cap T_r| / |S_tau cup T_r|`.
  - **Worst-case rule:** per-scene, per-class numbers are reported; no average hides a failed scene.

- **Fragmentation / islands**
  - `C_tau` = number of connected components (edge adjacency through shared vertices/edges, barrier
    edges excluded) of `S_tau` with `|component| >= a_min`, `a_min = max(0.05 |T_r|, 4 A_face)`.
  - `islandArea = |{x : u_r(x) >= tau and x not in T_r}| / |Omega|` (false positive area fraction).
  - `largestShare = max_c |c| / |S_tau|`; `fragRatio = C_tau / max(1, C_tau^truth)`.
  - **False ring test** (flat-shelf / sparse-sounding scenes): component of `S_tau` enclosing a
    sounding pin or absent in truth, with area of that component `>= 2 A_face`; count it separately.

- **Leakage across truth boundary and chart contours**
  - `leakArea = |S_tau \ T_r| / |T_r|` (symmetric partner `missArea = |T_r \ S_tau|/|T_r|`).
  - `pen95` = 95th percentile of Euclidean distance from points `x in S_tau \ T_r` to `dT_r`,
    normalised by `w_chart`: `pen95/w_chart`. Also report on chart-driven boundaries: for every
    source contour segment `e = dT_r` with adjacent truth sides, the fraction of `e` length
    where the wrong side has `u_r >= tau` (`contourLeakRate`).

- **Transition width / continuity**
  - `w_eff = area({x : 0.1 < u_r(x) < 0.9}) / length(dT_r)` (metres; if `dT_r` longer
    at scene boundary, declare the boundary convention in #220).
  - `J95 = 95th percentile over mesh edges of |u_{r,i} - u_{r,j}|` and `Jmax`.
  - `smoothWidth = w_eff / h_med`, `chartWidth = w_eff / w_chart`.
  - A **binary indicator** (`1_{T_r}`) has `IoU=1` but `w_eff=0`, `Jmax>=0.5..1` and is a negative
    control for continuity; a per-face label interpolated to vertices has large `J95` and narrow
    `w_eff ~ h_med` even when it looks "smoothed".

- **Stability battery**
  - Drop 30 % of non-contour soundings (deterministic seed/stride declared in #220) and require
    `Delta IoU = |IoU - IoU'|`; drop/keep one mesh refinement ring (`h` halved or coarsened by one
    ring) and measure `Delta IoU`, `Delta C_tau`, `Delta w_eff / w_chart`.
  - Small parameter perturbation (each temperature/weight × (1 ± 20 %), deterministic grid) reports
    the metric envelope, not just the best cell.

- **Directional nested cross-talk** (nested scenes: bank inside channel)
  - For candidate class `r` and truth context `s`, define
    `Xt(r<->s) = |S_tau(r) cap T_s \ T_r| / |T_s|`: how much of truth context `s` is falsely claimed
    by `r`. Report the full matrix; the **directional asymmetry** is
    `A = Xt(bank in channel context)/|T_channel|` vs `Xt(channel in bank context)/|T_bank|`.
  - `childRecall` on the nested bank truth, `parentRecall` on the enclosing channel truth.

- **Runtime** per scene (median of 3 deterministic runs) and peak memory; report separately from
  accuracy so a slow-but-good method is not confused with a product candidate.

### 1.2 Falsifiable negative controls (mandatory in every sweep)

| Control | Should pass | Must fail (so a metric that passes it is wrong) |
|---|---|---|
| Binary truth indicator `1_{T_r}` | identity/IoU | continuity (`J95/Jmax`, `w_eff/h_med`), smoothness |
| Permuted/random field, same mean/variance | continuity | identity, leakage, components |
| Constant smooth field (e.g. `0.5`) | continuity, stability | identity, components, leakage |
| `#218` hand-ramp per-face formula | computable | coherence/fragmentation, islands, nested isolation (per #217) |

A candidate that "wins" while a negative control passes the same claimed advantage is reporting a
metric artefact. Any metric not separating truth-indicator from binary-per-face output, or random
from smooth output, is rejected before comparing candidates.

---

## 2. Chart-only feature fields on the P1 TIN (common input layer)

On the P1 mesh `M = (V, E, F)` with `z_i` in metres, `A_T` triangle area, vertex lumped mass
`M_i = (1/3) sum_{T ni i} A_T`, and barrier-guarded edges (edges crossing `WALL`, `LNDARE` or the
chart outer boundary are marked and never get conductance across them):

- **P1 surface primitives.** Face gradient `grad z|_T` is constant (linear triangle);
  `z(x) = sum_{j in T} lambda_j(x) z_j`. For interior unconstrained edge `(i,j)` with opposite angles
  `alpha_ij, beta_ij`, cotangent weight `w_ij = 1/2 (cot alpha_ij + cot beta_ij) >= 0` (Lawson CDT,
  #216). On one-sided boundary edges use `max(0, 1/2 cot alpha_ij)`. The symmetric cotangent
  Laplacian is `(L u)_i = sum_{j in N(i)} w_ij (u_i - u_j)`.
- **Signed local shape.** With depth positive down, `kappa_Delta(i) = (L z)_i / (2 M_i)` is positive
  at a local depth maximum (pit/channel bed) and negative at a local depth minimum (bank/crest).
  A local weighted quadratic fit over the k-ring, minimising
  `sum_j omega_ij (z_j - (z_i + g_i·d_ij + 1/2 d_ij^T H_i d_ij))^2` (solve 6×6 in metric coordinates),
  yields gradient `g_i`, Hessian `H_i`, signed second derivatives along/across the gradient
  (`n^T H n`, `t^T H t`) — Wood 1996 / Zevenbergen & Thorne 1987 lineage.
- **Multi-scale TPI/BPI.** For scale `s in {0.5, 1, 2} * w_strip` and normalised Gaussian/P1
  neighbourhood kernel `K_s(i,j)` (zero on barrier-crossing pairs),
  `TPI_s(i) = z_i - sum_j K_s(i,j) z_j / sum_j K_s(i,j)` (Weiss 2001; Guisan et al. 1999
  `[metadata verified]`; Lundblad et al. 2006 `[metadata verified]`);
  `BPI_s(i) = sum_{j in annulus(s,2s)} K z_j - sum_{j in inner(s)} K z_j` (outer-minus-inner local
  mean, normalized). Sign convention: deeper local feature = larger z; invert signs if using a
  shallower-positive score.
- **Soft geomorphon pattern.** From vertex `i`, cast 8 rays at 45° in the horizontal plane, sample P1
  heights along the ray up to search radius `L` (evaluating triangle crossings), and record
  `alpha_{i,d} = max_p atan2(z(p)-z_i, |p-p_i|)` and
  `beta_{i,d} = min_p atan2(z(p)-z_i, |p-p_i|)` (relative depth angles; no differential geometry).
  The published binary method assigns `{-1,0,+1}` per direction with thresholds `±d` and a line-of-
  sight rule, produces a ternary 8-tuple, 498 rotation/reflection classes and 10 common classes
  (flat FL, peak PK, ridge RI, shoulder SH, convex slope CV, slope SL, concave slope CN, footslope
  FS, valley VL, pit/depression PT) — Stepinski & Jasiewicz 2011 `[full text verified]`,
  Jasiewicz & Stepinski 2013 `[metadata verified]`. **Soft adaptation (ours, to be tested):** replace
  each ternary by continuous memberships `w^+ = S((alpha - d)/tau)`,
  `w^- = S((-beta - d)/tau)`, `w^0 = max(0, 1 - w^+ - w^-)` with smooth `S`, score each of the 10
  prototypes by product of direction memberships, normalize over prototypes; also retain continuous
  direct openness features `alpha, beta` as unary evidence. Search multiple `L` (e.g. `{0.5,1,2} w_chart`).
- **Contour geometry fields (#217 F1/F2).** Bracketing rungs `(lo,hi)`, gap `w(x)`, steepness
  `(hi-lo)/w`, contour-strike axis `t_c(x)` (doubled-angle Gaussian axial mean over segment
  directions), contour bend/parallel and `p1ChordDev`. Continuous across nearest-segment switches
  because weights are smooth Gaussians (no hard radius cutoff).
- **Sounding fields.** For each vertex: nearest `SOUNDG` distance `d_s`, count/density in a radius
  tied to `w_chart`, local plane-fit residual, and depth anomaly relative to P1; use a kernel width
  tied to nearest-neighbour sounding spacing so a single sounding does not create a closed ring
  (the #204/#207 failure mode). Chart-only; sounding amplitudes remain the hydrographic anchor for
  bank/pit magnitude (see `HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST.md`).
- **Walls/coast.** Signed/unsigned distance `d_bar(x)` to the nearest `WALL`/`LNDARE` segment and
  `q_bar(x) = exp(-(d_bar(x)/R_bar)^2)` with `R_bar = clamp(0.5 w_strip, 100, 1000 m)`; barrier
  edges carry zero conductance in every operator below.
- **Flow / accumulation (chart-only).** On each triangle, steepest-descent direction from the P1
  face gradient; accumulate area/volume weights upstream on the barrier-guarded mesh, with a
  deterministic flat-spill routing to the outer boundary (Priority-Flood lineage, already in
  `TERRAIN_MORPHOMETRY_FLOW_DIGEST.md`; TIN routing precedent Palacios-Vélez & Cuevas-Renaud 1986,
  Zhang et al. 2018 `[metadata verified]`). The channel axis `t_ch(x)` and thalweg witness from
  `#142/#143` are supporting evidence only: #217 measured chain coverage <1 % of faces and corridor
  firing 4–9 % on coarse charts.

---

## 3. Method shortlist (five families; trade-offs, no winner chosen)

Each family below states: what it computes, inputs (chart-only?), exact P1/TIN operator, soft
membership construction, nested/asymmetric representation, dispatcher into `#216` coefficients,
and failure mode on sparse/coarse charts. The common `#216` dispatcher is written once in §4; the
family sections name which field supplies `m_r` and which coupling operator it supports.

### Family A — Morphometric unary fields + screened-Poisson/harmonic regularization

**Public basis.** Grady 2006 random-walker/screened-Laplacian formulation
`[metadata verified]`; Kazhdan & Hoppe 2013 screened Poisson `[metadata verified]`; Levin,
Lischinski & Weiss 2008 Laplacian matting `[metadata verified]`; multi-scale TPI/BPI and fuzzy
landform membership from Weiss 2001, Lundblad et al. 2006, Wilson et al. 2007, Walbridge et al.
2018, Fisher, Wood & Cheng 2004, Burrough et al. 2000, MacMillan et al. 2000, marine geomorphometry
review Lecours et al. 2016 `[all metadata verified]`.

**What it computes.** A smooth, continuous per-regime probability field on the chart P1 mesh from
continuous chart-only unary scores `q_r(i)` built in §2 (e.g. signed TPI/curvature/geomorphon-soft/
strip fields, no hand thresholds yet). For every regime independently:

```
min_{u_r}  1/2 u_r^T (L + lambda_r M) u_r  -  lambda_r (M q_r)^T u_r
          = (L + lambda_r M) u_r = lambda_r M q_r      (screened Poisson / Laplacian)
```

with `L` cotangent Laplacian (barrier-guarded), `M = diag(M_i)`, `lambda_r > 0` a length scale
`lambda_r ~ (h_ref / L_0)^2` or a per-regime smooth field `lambda_r(x)` (no conditional branches;
weighted sum of constants). If a partition of unity is required, solve the bounded/simplex QP
`min_{u_r in [0,1], sum_r u_r = 1}` (projected convex QP); otherwise keep non-exclusive memberships
`u_r in [0,1]` (bounds enforced by projection/clipping smoothly). `u_r` is P1-continuous by
construction; soft membership is `m_r = u_r / (sum_s u_s + eps)` or the simplex field itself.

**Exact TIN properties.** SPD system; linear in `q_r`; no argmax, no per-face `if`. On affine `z`
and constant `q_r`, reproduces constant probabilities; solution is harmonic in regions with
`lambda_r = 0`. `u_r` is not guaranteed to preserve maximum principle across barrier-adjacent
one-sided edges unless `w_ij >= 0` (true on CDT interior) and barrier edges removed.

**Nested/asymmetry.** Independent solves for `u_r` allow overlapping/nested memberships
(non-exclusive), but the operator `L` is symmetric and cannot distinguish `r` leaking into `s` from
`s` leaking into `r`: a bank inside a channel and a channel inside a bank get the same diffusion
permeability. Its coupling matrix is `K_{r->s} = K_{s->r}` (identity/symmetric); use only as the
baseline showing what plain diffusion does and does not fix (#220 deliverable 4).

**Dispatcher into #216.** `m_r` from normalized `u_r`; then §4 weighted sums produce `T(x), S(x),
P(x)`, `L_t(x)`, `w_slope(x)`, `mu_i`, `gamma_r(x)`; all are P1-continuous fields. No regime branch.

**Failure mode on sparse/coarse charts.** Symmetric harmonic smoothing leaks a bank/corridor into a
neighbouring slope and closes narrow channel mouths (leakage up, channel merged with slope); a
point-like sounding source produces a closed smooth ring around the pin (`#204/#207` pathology);
`lambda_r` chosen globally either over-smooths broad shelves or leaves contour-aligned stripes;
no way to represent different directional penetration of nested regimes.

---

### Family B — Random walker / Laplacian label propagation with directed multi-species permeability

**Public basis.** Grady 2006 random walks on graphs `[metadata verified]`; Zhu & Ghahramani 2002
label propagation (CMU-CALD-02-107, OpenAlex W1630959083 `[metadata verified]`); Zhou, Bousquet,
Lal, Weston & Scholkopf 2004 LLGC (NeurIPS PDF read `[full text verified]`; also Zhou & Scholkopf
2004 `[metadata verified]`), Bengio, Delalleau & Le Roux 2006 `[metadata verified]`; diffusion
maps/spectral graph smoothing Coifman & Lafon 2006, Belkin & Niyogi 2003 `[metadata verified]`;
directed graph Laplacian Chung 2005 `[metadata verified]`.

**What it computes.** Multi-label random-walker / label-propagation fixed point on the P1 mesh
with **soft** seeds/priors `p_r(i) in [0,1]` derived from chart-only unary fields (§2). For one
label, `min_u 1/2 u^T L u + (lambda/2) sum_i M_i (u_i - p_i)^2` gives the same SPD system as A;
normalized label propagation writes `S = D^{-1/2} W D^{-1/2}` and
`F^{(t+1)} = alpha S F^{(t)} + (1-alpha) P`, with fixed point `F* = (1-alpha) (I - alpha S)^{-1} P`
and `m_r = F_r / sum_s F_s` (probabilities). The
fixed point is equivalent to the screened system; the family is the probabilistic/graph-diffusion
formulation, which generalizes to **directed, species-dependent conductance** below.

**Exact TIN operator (symmetric baseline and directed extension).** Let `w_ij` be cotangent
conductance (barrier-guarded). Let `K` be a `K x K` nonnegative permeability matrix, where
`K_{r->s}` = permeability for membership `r` to expand into a vertex whose current context is `s`.
`K_{bank->channel}` and `K_{channel->bank}` are separate entries; `K_{r->s}=K_{s->r}` recovers the
symmetric/single-species case. Given current soft contexts `m_s(j)` (normalized, nonnegative),
define directed edge conductance and out-degree:

```
a^{(r)}_{i->j} = w_ij * sum_s K_{r->s} * m_s(j)            (zero across barrier edges)
d^{(r)}_i     = sum_{j in N(i)} a^{(r)}_{i->j} + lambda_r M_i
(L_r u_r)_i   = d^{(r)}_i u_r,i - sum_j a^{(r)}_{i->j} u_r,j
```

Solve `(L_r + lambda_r M) u_r = lambda_r M p_r` (Picard/fixed-point in `m_s`, with damping
`m^{(t+1)} = (1-eta)m^{(t)} + eta * normalized(u)`, deterministic order and tolerance), or solve
the coupled block system with the current `m`. `L_r` is a row-directed M-matrix (positive diagonal,
nonnegative off-diagonals) after adding `lambda_r M`; a maximum principle holds when `p_r in [0,1]`
and `m` is normalized; no `if (regime==...)` appears anywhere — coupling is the matrix product
`K m`. `p_r` comes from smooth unary scores `p_r = 1/(1+exp(-q_r/tau_r))` or a soft score
normalization; temperatures are swept in #221, not fixed to truth silently.

**Soft memberships.** `m_r(x)` is P1 interpolation of `u_r` normalized per vertex, or non-exclusive
`u_r` in `[0,1]`; probabilities never pass through `argmax`. Nested forms: context `m_s` modulates
`K_{r->s}`, so a bank seed inside a channel sees `K_{bank->channel}`, while channel propagation
through a bank zone sees `K_{channel->bank}`; a two-level joint field (parent/context + child) can
be solved either as extra label rows or with a smooth two-level dispatcher `w_{child|parent}(x) =
sum_s K_{child|parent->s} m_s(x)` (weighted sum, no branch). **Directed asymmetry is explicit in
`K`**; symmetric `K` reproduces A's inability to distinguish nesting direction.

**Dispatcher into #216.** Normalized `m_r` enters §4 exactly as in A; `K` also supplies the
nested-context weighting `c_r(x) = sum_s (K_{r->s} m_s(x)) c_{r|s} / (sum_s K_{r->s} m_s(x) + eps)`
when a regime's #216 coefficient depends on the surrounding context (e.g. a bank inside a channel
gets a different `P`/`gamma` than a bank on a shelf). Axis `t_r(x)` from `t_c` or `t_ch`.

**Failure mode.** Too-large `K` or small `lambda` lets one mode flood another (channel fills the
whole slope; a single bank seed eats an entire channel); tiny `lambda` makes normalized diffusion
over-smooth across sounding gaps; fixed point can oscillate if damping is too high and `K` strongly
asymmetric; barrier-adjacent vertices need explicit zero conductance or fields leak through walls;
symmetric baseline still produces false rings around isolated point sources.

---

### Family C — Convex phase-field / Potts multilabel relaxation with directed interface weights

**Public basis.** Modica 1987 Γ-convergence of phase transitions `[metadata verified]`;
Mumford & Shah 1989 `[metadata verified]`; Ambrosio & Tortorelli 1990 elliptic approximation of
jump functionals `[metadata verified]`; multi-phase order-parameter surface tensions Garcke,
Nestler & Stoth 1998/1999 `[metadata verified]`; multiphase level sets Vese & Chan 2002
`[metadata verified]`; convex multilabel/TV formulations Lellmann & Schnorr 2011, Chambolle,
Cremers & Pock 2012 `[metadata verified]`; primal-dual solver Chambolle & Pock 2011, Chambolle
2004 `[metadata verified]`; graph cuts/Potts and convex priors Boykov, Veksler & Zabih 2001,
Boykov & Kolmogorov 2004, Ishikawa 2003, Kolmogorov & Zabih 2004 `[all metadata verified]`.

**What it computes.** A continuous labelling field `phi_r(x) in [0,1]` (P1, simplex or box), with
an explicit interface-energy penalty and data fidelity to chart-only unary priors. On the P1 TIN,
for simplex `sum_r phi_r(i) = 1`, `phi_r(i) >= 0`:

```
E(phi) = sum_i M_i * sum_r [ lambda_r(i) * D_r(phi_r(i), p_r(i)) ]
       + sum_{i<j} w_ij * sum_r [ a^{(r)}_{ij} * (phi_{r,i} - phi_{r,j})_+
                                 + a^{(r)}_{ji} * (phi_{r,j} - phi_{r,i})_+ ]
       + (1/eps) sum_i M_i * W(phi(i))
```

where `W(phi) = sum_r phi_r^2 (1 - phi_r)^2` (double-obstacle multi-well; `eps` tied to mesh edge or
chart strip, `eps ~ c * h` or `c * w_chart`), `D_r` is quadratic or robust data fidelity, and
`(x)_+ = max(0,x)`. The symmetric case `a^{(r)}_{ij}=a^{(r)}_{ji}=w_ij sigma_{rs}(m)` reduces to
anisotropic total variation / Potts relaxation (for vector `phi` the coupled surface-tension matrix
`sigma_{rs}` follows Garcke et al. 1999); the one-sided/weighted asymmetric form uses the same
permeability matrix `K` as Family B: `a^{(r)}_{i->j} = w_ij sum_s K_{r->s} m_s(j)` (then the
gradient term is `a_{ij}(phi_i-phi_j)_+ + a_{ji}(phi_j-phi_i)_+`). The functional is convex in
`phi` on the simplex (for fixed `m`), solved by Chambolle–Pock primal-dual with simplex projection;
for binary/ordered labels, Ishikawa graph-cut exact or Boykov–Veksler–Zabih alpha-expansion is the
combinatorial counterpart. `phi` itself is the soft membership (no argmax); apply Chambolle–Pock
until primal-dual gap falls below a declared tolerance; deterministic initialisation from unary
priors.

**Nested/asymmetry.** Two-level field: level-1 `phi^{(1)}` partitions parent regimes
(shelf/slope/channel/basin); level-2 `phi^{(2)}` partitions child regimes (bank/pit/wall/plain)
with fidelity weight `lambda_{2}(x) = sum_s lambda_{2|s} phi^{(1)}_s(x)` and interface weights
`a^{(2)}_{i->j}` multiplied by `sum_s K_{2->s} m_s`; weighted sums, no branches. A bank inside a
channel is a level-2 bank with parent channel; a channel inside a bank requires either the reversed
parent/child field or non-exclusive double-well channels (separate `phi` fields with a coupling
matrix `K`), which the directed one-sided variation supports. Symmetric surface tensions give
`K_{r->s}=K_{s->r}`; directed penetration is the asymmetric one-sided term.

**Dispatcher into #216.** `m_r(x) = phi_r(x)` on a simplex or `phi_r / (sum phi + eps)`;
§4 weighted sums; `eps`/`lambda` are smooth fields so coefficients vary smoothly across the mesh.
Anisotropic interface can align along `t_c` through edge weights `w_ij t_e^T D t_e`.

**Failure mode.** Without a scale-tied data weight, perimeter minimization shrinks small regions
(nested bank disappears; whole chart collapses to one phase); `eps` too large merges channel with
slope, too small makes facet-scale boundaries on P1 triangles; nonconvex double-well has local
minima/phase ordering if not convexified; alpha-expansion is only approximate for non-metric
Potts; asymmetric one-sided TV is convex but can bias boundary location if `K` is ill-conditioned;
barrier edges must be excluded from `w_ij`.

---

### Family D — Morse–Smale / persistence hierarchy, watershed and region growing

**Public basis.** Edelsbrunner, Letscher & Zomorodian 2002 persistence `[metadata verified]`;
Edelsbrunner, Harer & Zomorodian 2003 PL Morse–Smale `[metadata verified]`; Carr, Snoeyink & Axen
2003 contour tree `[metadata verified]`; Bremer et al. 2004 topological hierarchy `[metadata
verified]`; Cohen-Steiner, Edelsbrunner & Harer 2007 stability `[metadata verified]`; Bauer, Lange
& Wardetzky 2012 optimal simplification `[metadata verified]`; watershed Vincent & Soille 1991,
Najman & Schmitt 1996, Cousty et al. 2009 `[metadata verified]`; seeded region growing Adams &
Bischof 1994, mesh region growing/segmentation Lavoue et al. 2005, Shamir 2008 `[metadata
verified]`.

**What it computes.** Topological basin/crest decomposition of a chart-only scalar field on the P1
TIN (`z` and/or a multi-scale morphometric score such as smoothed TPI/curvature/geomorphon score).
Build the contour/merge tree by a deterministic union-find sweep over vertices/faces (Carr et al.
2003), pair critical points (birth `b`, death `d`) with persistence `p = d - b`, simplify by
persistence (optimal L-inf simplification, Bauer et al. 2012), and extract ascending/descending
manifolds (Morse–Smale separatrices, Edelsbrunner et al. 2003 / Bremer et al. 2004) and watershed
catchments (flooding or minimum spanning forest cuts, Cousty et al. 2009). Use **two filtrations**:
lower-star on depth `z` for banks/crests (shallow extrema as sublevel minima), upper-star/superlevel
on `z` for pits/channels (deep maxima as superlevel components). Region growing on faces/vertices
is the graph flood with a priority criterion; the topological tree supplies component count and
nesting.

**Soft membership construction.** `u_r` must not be the hard basin label. Two concrete continuous
constructions (choose one in #221; both use persistence weights rather than a hard threshold):
1. **Persistence-weighted geodesic softmax.** For each extremum `e` of class `r` with persistence
   `p_e > 0`, barrier-guarded geodesic distance `d_e(x)` on the P1 mesh (Dijkstra/fast-marching on
   edges, metric lengths), and smooth width `sigma > 0`:
   `u_e(x) = p_e * exp(-d_e(x)/(sigma * (p_e + eps))) / (sum_f p_f exp(-d_f(x)/(sigma*(p_f+eps))) + eps)`.
   Then `u_r(x) = sum_{e in class r} u_e(x)` (non-exclusive) or normalize over classes; this is
   continuous, never argmax, and low-persistence noise extrema get small weight automatically. Then
   apply one screened-Poisson solve (§Family A) if the P1 field needs C1-like smoothing.
2. **Basin-indicator diffusion.** `s_e = 1` on basin `e`'s vertices (hard seed only), solve
   `(L + lambda M) v_e = lambda M s_e` per significant basin, weight by `p_e` and normalize; this
   removes the hard basin boundary while keeping persistence hierarchy.

**Nested/asymmetry.** Merge trees are inherently nested: each extremum has a parent at its death
merge level; persistence ratio `p_child/(p_child + p_parent)` grades child prominence. Opposite
regimes live in the two filtrations (lower-star bank tree inside upper-star channel tree) and are
related by a **directed containment/incidence matrix** `C_{r->s}`: area fraction / ancestor
relation of an `r` basin contained in an `s` basin of the other tree (`bank inside channel` is a
non-zero entry `C_{bank->channel}`, `channel inside bank` is a different entry `C_{channel->bank}`).
That directed matrix can feed the same `K` coupling as Family B/C; topology alone gives nested
structure but not diffusion smoothing, so pair it with a local operator for the continuous fields.

**Dispatcher into #216.** `m_r` from persistence-weighted `u_r` normalized; `t_r(x)` contour strike
or thalweg axis from the significant depression tree; §4 weighted sums; barrier distance attenuation
`q_bar`.

**Failure mode on sparse/coarse charts.** P1 facet noise and sparse integer contours create many
spurious critical points/saddles; one global persistence threshold either erases a real narrow
channel/small nested bank or keeps noise islands; flat triangles (Ware 1998 gradient collapse)
produce giant plateaus and unstable steepest-descent tie-breaking; persistence is a global scalar
and does not know chart strip width; the raw basin partition is binary/discontinuous at separatrices
until softened, and the soft geodesic construction adds `O(#extrema * N log N)` cost if not pruned;
walls/coast must clip geodesic paths and trees or basins leak across barriers.

---

### Family E — Anisotropic / coherence-enhancing diffusion and channel-aligned flow accumulation

**Public basis.** Structure tensor/orientation Bigun, Granlund & Wiklund 1991 `[metadata
verified]`; Perona & Malik 1990 `[metadata verified]`; Weickert 1998 book (OpenAlex W1480546554)
and 1999 coherence-enhancing diffusion `[metadata verified]`; TIN flow routing Palacios-Velez &
Cuevas-Renaud 1986, Tarboton et al. 1991, Zhang et al. 2018 `[metadata verified]`; channel/thalweg
networks Fagherazzi et al. 1999 (tidal network extraction from DTMs), Orlandini et al. 2003,
Passalacqua et al. 2010, Moretti & Orlandini 2023 `[metadata verified]`.

**What it computes.** Two coupled directional ingredients on the P1 TIN:
1. **Structure tensor / coherence diffusion.** On each face `f` compute `g_f = grad_T z` (constant
   on triangle); at vertex/face `x` average with metric Gaussian `G_rho` of radius `rho ~ w_chart`:
   `J(x) = sum_f G_rho(x-c_f) A_f g_f g_f^T / sum_f G_rho A_f`. Eigenpairs `lambda_1 >= lambda_2`
   with `e_1` across contours (gradient direction) and `e_2` along contour strike; coherence
   `c(x) = ((lambda_1 - lambda_2)/(lambda_1 + lambda_2 + eps))^2`. Diffusion tensor (project choice,
   smooth, SPD, following Weickert's structure-tensor CED construction):
   `D_r(x) = d_parallel e_2 e_2^T + d_perp e_1 e_1^T`, with `d_parallel = 1` and
   `d_perp = alpha + (1-alpha) * (1 - c(x))` (or `exp(-beta c)`), `0<alpha<=1`. On an edge
   `e=(i,j)` with unit direction `t_e`, anisotropic conductance is
   `a^{(r)}_{ij} = w_ij * t_e^T D_r(x_e) t_e` (positive); solve
   `(L_{D_r} + lambda_r M) u_r = lambda_r M p_r` with `(L_D u)_i = sum_j a_{ij}(u_i-u_j)`. This
   smooths along contour strike and inhibits across contour lines, while the screening/data term
   keeps membership tied to chart unary evidence. For species-dependent direction, multiply by the
   same smooth permeability `sum_s K_{r->s} m_s(j)` as Family B (directed edge weights).
2. **Channel-aligned flow accumulation / transport.** On each triangle, steepest-descent flow
   direction comes from the P1 plane gradient; route flux to downstream edges/vertices in a
   topological order (barrier edges zero; flat faces resolved by Priority-Flood-style spill path).
   Accumulation `A_i` gives a continuous channel prior `q_ch(i) = log(1 + A_i / A_scale)` (plus
   signed curvature/TPI), and an advection-diffusion field
   `partial_t u_ch + div(v u_ch) = div(D_parallel_tch grad u_ch) + lambda(p_ch - u_ch)` with
   `v = -κ grad z` projected on the channel axis `t_ch`; discretized with upwind directed edge
   weights `a^{adv}_{i->j} = max(0, v_{i->j} · n_{ij}) w_ij` (non-symmetric), so channel influence
   propagates downstream and not upstream. `t_ch` can be taken from the flow accumulation / #142
   thalweg axis; thalweg/witness evidence is a weak unary/axis input, not a hard seed (#217 coverage
   <1 % chain, corridor 4–9 % false floor on coarse charts).

**Soft memberships.** `u_r` from the anisotropic screened system (P1-continuous), normalized or
simplex-projected as in A/B; channel flow field from logistic/smooth normalization of `q_ch` or
screened transport; bank/pit unary fields diffuse with contour-tangent-dominant `D`; no argmax.
Nested/asymmetry: flow accumulation is inherently directed (upstream/downstream) and barrier
blocking; bank inside a channel is a separate signed-TPI/curvature unary diffused with the
contour-aligned tensor and gated by the directed permeability matrix `K` (bank->channel vs
channel->bank). Channel inside bank is represented by reversed `K`/advection context; explicit
matrix `K` as in B, plus transport operator for downstream-only channel propagation.

**Dispatcher into #216.** `m_r` normalized; channel axis `t_ch` for channel anisotropy and contour
strike `t_c` for shelf/slope/bank; §4 weighted sums; barrier attenuation `q_bar`; anisotropic edge
conductance can also supply `w_slope` alignment.

**Failure mode on sparse/coarse charts.** CED closes narrow gaps and merges a channel with its
parallel slope contour if coherence is high (bad looks smooth); strong along-contour diffusion
smears isolated nested bank/pit across a channel; sparse contours give large flat triangles where
`grad z = 0`, so tensor/flow direction is undefined and grid-like tie-breaking creates false
thalwegs; flow accumulation depends on boundary outlets and flat routing, producing long false
channels from contour slivers; walls/coast must zero flux/conductance; tidal/estuary interpretation
needs water-level boundaries not present in a static chart (Fagherazzi et al. 1999).

---

## 4. Dispatcher and cross-regime penetration (shared formulation, no conditional branches)

For every candidate, after its field is computed, convert soft memberships `m_r(x)` (nonnegative,
P1-continuous, normalized so `sum_r m_r = 1` with `eps` guard `m_r = u_r / (sum_s u_s + eps)`;
non-exclusive memberships stay in `[0,1]`) into `#216`'s relaxation coefficients by weighted sums:

```
T(x) = sum_r m_r(x) t_r                L_t(x) = L_t^base(x) * T(x) * (1 - 0.5 q_bar(x))
S(x) = sum_r m_r(x) s_r                w_slope(x_c) = w_slope_0 * S(x_c)
P(x) = sum_r m_r(x) p_r                mu_i = lambda_P1 * diagL_i * P(x_i) * (1 + q_bar(x_i))
gamma(x) = sum_r m_r(x) gamma_r        E_aniso = 1/2 sum_i (1/M_ii) sum_r m_r(x_i) gamma_r (L_t(x_i)^2 D^2_{t_r} z_i)^2
```

All terms are weighted sums/products of continuous fields; there is no `if (regime == ...)`.
`t_r` are the start coefficients from #218's table (values are placeholders for #221 sweep:
`shelf 1.60/0.35/0.85/0.25`, `slope_linear 0.50/1.00/0.90/0.30`, `basin_curved 1.00/1.00/0.25/0.35`,
`channel 0.75/0.50/0.50/1.00` for `(t_r,s_r,p_r,gamma_r)`); the class list may be extended to
`bank`, `pit`, `wall` with the same weighted-sum contract.

**Directional nested dispatcher.** To encode `what penetrates what`, each family exposes a
`K_{r->s} >= 0` matrix (F2/F3/F5 directly; F4 via directed containment matrix; F1 has symmetric
`K`). Contextual coefficient of regime `r`:

```
ctxWeight_r(x; c) = (sum_s K_{r->s} m_s(x) c_{r|s}) / (sum_s K_{r->s} m_s(x) + eps)
```

with `c_{r|s}` the coefficient value when `r` sits in context `s` (e.g. bank on shelf vs bank in
channel). `ctxWeight` is a smooth rational weighted sum of `m_s`, no branch. `K` is not
necessarily symmetric; **the entries `K_{bank->channel}` and `K_{channel->bank}` are independent
parameters** (and may themselves be smooth fields of geometry, e.g. alignment with `t_ch`), which
is the concrete operator representing the author's "a bank inside a channel is not a channel inside
a bank". Symmetric `K` is the control; directed `K` is tested in #221 by comparing nested cross-talk
and recall. No conditional operators are required anywhere.

**Candidate module names (design only; not created in #219).**

- `src/geomorph/region_field.{h,cpp}` — chart-only unary/morphometric fields:
  `computeRegionUnary(const TinField&, const Dcel&, const SparseChart&, const RegionFieldParams&)`,
  `multiScaleTpi(...)`, `softGeomorphon(...)`, `structureTensor(...)`.
- `src/geomorph/region_diffusion.{h,cpp}` — cotangent/directed operators:
  `buildCotangentLaplacian(...)`, `buildDirectedRegimeOperator(...)`,
  `solveScreenedField(...)` (Jacobi-PCG, deterministic), `buildFlowAccumulation(...)`.
- `src/geomorph/region_topology.{h,cpp}` — merge tree/persistence:
  `persistenceBasins(...)`, `persistenceWeightedMembership(...)`, `directedContainmentMatrix(...)`.
- `src/geomorph/region_phasefield.{h,cpp}` — convex multilabel/phase-field:
  `phaseFieldPrimalDual(...)` (Chambolle-Pock on simplex).
- `src/geomorph/region_dispatch.{h,cpp}` — membership-to-#216 dispatcher:
  `regimeCoefficients(const RegionMemberships&, const CouplingMatrix&, const RegimeCoeffParams&)`
  returning `T,S,P,mu,gamma,t_r` fields; no branches.
- `src/geomorph/region_field_test.cpp` (tests added by implementation ticket, not here).

---

## 5. Hydrographic vocabulary and class naming

The landform class list is leadline's inference vocabulary, not a IHO-defined algorithm. Use
verified terms where they exist and state the mapping:

- **IHO S-44 Ed. 6.1.0** `[full text verified]`: *Feature* = "any object, whether natural or
  manmade, which is distinct from the surrounding area"; *Significant Feature* = potential danger
  to navigation; *least depth over all significant features* and feature search are shoal-biased.
  Use for bank/shoal amplitude and confidence doctrine, not for drawing synthetic regions.
- **IHO S-4 Ed. 4.9.0** `[from project docs: HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST.md]`: least
  depths over shoals and banks and over sills in navigable channels must be shown; shoal-biased
  sounding selection; pits/deeps secondary in chart generalization. Do not treat bank/pit as
  symmetric evidence.
- **IHO S-101 Feature Catalogue v1.1.0** (2023-02-02, public XML `[full text verified]`): feature
  classes/attributes usable as vocabulary: `Depth Area` ("water area whose depth is within a
  defined range"), `Depth Contour`, `Sounding`, `Dredged Area`, `Seabed Area`, `Sea Area/Named
  Water Area`, `Slope Topline`, `Category of Slope`. These are chart-object vocabulary, not a
  region segmentation method.
- **Harris, Macmillan-Lawler, Rupp & Baker 2014**, "Geomorphology of the oceans", *Marine Geology*
  352:4–24, DOI:10.1016/j.margeo.2014.01.011 `[metadata verified]`: public seafloor geomorphic
  feature nomenclature (shelf/slope/basin/canyon/channel/bank/ridge etc.). Cite for naming and
  hydrographic plausibility; do not claim its global feature thresholds transfer to a sparse ENC.
- **Leadline internal class names** for this programme: `flat_shelf` (shelf/plain), `slope_linear`,
  `channel_trough`, `depression_pit`, `bank_shoal`, `basin_bay` (enclosed/curved broad deepening),
  `wall_quay` (hard boundary/barrier). Map to S-101 terms above in comments/docs; keep `wall`
  geometric (barrier), not depth region.

Class-definition sources used by the 2026-12-18 definitions (also cited from
[GEOMORPH_PRINCIPLES.md](../GEOMORPH_PRINCIPLES.md)):

- IHO S-32 Hydrographic Dictionary online: <https://portal.iho.int/iho-ohi/S32/engView.php?page=36>
  (channel id 713, sea channel id 715, deep, basin id 409, bank id 357)
- IHO/IOC B-6 *Standardization of Undersea Feature Names*: <https://www.gebco.net/data-products/undersea-feature-names>
- SCUFN Cookbook v1.2 (2022): <https://iho.int> (publications / SCUFN)
- IHO S-57 Object Catalogue and ENC Product Specification App. B.1 Annex A, ed. 4.4.0:
  <https://iho.int> (S-57/S-101 publications); Depth Area, `COALNE`, `SLCONS`, `LNDARE`
- NOAA nautical chart glossary: <https://www.nauticalcharts.noaa.gov>
- IALA dictionary, *Channel*: <https://www.iala.int/wiki/dictionary/index.php/Channel>
- IHO S-101 Feature Catalogue draft (CATSEA: gat/bank/basin/trench/shoal):
  <https://iho.int/uploads/user/Services%20and%20Standards/DQWG/Referrence%20Documents/S-101AppC_EN_FeatureCatalogue_Ed.1.0.0_draftedByDQWG.pdf>

---

## 6. "Bad result looks good" — artifacts the metric must catch

| Artifact (looks good if you only watch one number) | Why it fools a naive metric | Public methods that suffer | Metric that catches it |
|---|---|---|---|
| Triangle speckle / isolated faces | high face-wise accuracy or mean soft score; visually "regions" | `#218` smoothstep per face, pointwise geomorphons, thresholded curvature, raw watershed | `C_tau`, `fragRatio`, `islandArea`, `J95`; negative control `#218` |
| Closed ring around an isolated sounding / point seed | small circular IoU can look like a tidy bank/pit; smooth boundary | TPI/BPI at point scale, screened Poisson with small `lambda`, random walker with a lone hard seed | sounding-drop stability `Delta IoU`, false-ring count, `leakArea`; flat-shelf control |
| Channel merged with neighbouring slope / basin too wide | high recall, low fragmentation, very smooth | symmetric harmonic/screened-Poisson (A), strong CED (E), phase-field small `lambda`/large `eps` (C) | `leakArea`, `pen95/w_chart`, `w_eff/w_chart`, `contourLeakRate` |
| Gap closure / bridge between two truth regions | component count drops to 1 (looks cleaner), smoothness rises | CED (E), biharmonic/harmonic smoothing (A/B), persistence cancellation (D) | component count vs truth, truth multi-component check, `missArea` + island count |
| Wall/coast leak | interior field looks right; boundary anomalies ignored in metrics | any Laplacian/diffusion/phase-field without barrier-zero conductance; flow routing over walls | `Xt` on `bay_wall_channel`, wrong-side area across wall/contour, `pen95` across barrier |
| Persistence over-simplification (nested bank erased) | clean single channel, no islands, nice smoothness | Morse–Smale/watershed persistence thresholding (D), phase-field perimeter collapse (C) | nested `childRecall`, `Xt(bank in channel)`, persistence-perturbation envelope |
| Phase collapse / permutation / flat field | perfectly continuous, low `J95`, stable, zero speckle | phase-field with tiny data weight (C), harmonic with huge `lambda` (A) | `softIoU`, `Brier`, `largestShare`; constant control |
| Scale drift fitted to one scene | great on one scene, fails on another with different `w_chart` | single-scale TPI/geomorphons, fixed absolute Gaussian radius, fixed `eps` | per-scene worst-case table, scenes with different `w_chart`/`h_med`, parameter ±20 % envelope |
| Vertex-smoothed per-face hard label claimed "continuous" | P1 interpolation hides discontinuity; width ~ one edge | any per-face label + one Jacobi sweep (#218-style) | `w_eff/h_med`, `J95`, `Jmax`; binary truth control shows expected discontinuity |
| Asymmetry claimed by a symmetric operator | both nested directions have same leakage; one may look adequate | A (symmetric Laplacian), symmetric `K` in B/C/E | nested cross-talk matrix, compare `K_{r->s}` vs `K_{s->r}`; require improvement in child recall/precision without parent loss |

---

## 7. Trade-off summary (shortlist, not a verdict)

| Family | Soft field | Nested/asymmetry operator | Dispatcher hookup | Main strength | Main risk / sparse-chart failure | Truth-dependent knobs for #221 |
|---|---|---|---|---|---|---|
| **A** Morphometric + screened Poisson | P1 `u_r` from `(L+lambda M)^{-1} q` | symmetric `L`; non-exclusive channels via independent solves; no directed `K` | normalized `m_r` -> §4 | cheapest, deterministic SPD, isolates diffusion effect; clean negative baseline | leaks/merges across banks/walls; false rings around point soundings; cannot encode asymmetric nesting | `lambda_r`, unary temperatures/scales `s` |
| **B** Random walker/label propagation + directed `K` | normalized probabilities/soft fields; fixed-point | explicit `K_{r->s}` in directed edge conductance `a^{(r)}_{i->j}`; supports bank-in-channel vs channel-in-bank | normalized `m_r`; `ctxWeight_r` from `K m` | direct graph diffusion, probabilistic, barrier-aware; directed permeability is a single matrix; maps cleanly to #216 | flooding if `K`/`lambda` wrong; over-smoothing across gaps; fixed-point damping; sparse unary evidence | `lambda_r`, `K` entries (symmetric vs directed), `tau_r` |
| **C** Convex phase-field/Potts | simplex/box `phi_r` (continuous interface) | two-level field + one-sided TV with `K`, or multi-phase surface tensions `sigma_{rs}`; directed `K` | `m_r=phi/Σphi` -> §4 | explicit transition width/interface energy; convex primal-dual; graph-cut exact for convex priors; good at continuous boundaries | perimeter collapse of small nested bank; `eps` vs mesh/chart scale; nonconvex local minima if not convexified; slow if many labels | `eps/h` or `eps/w_chart`, `lambda_r`, `K`, oracle-sweep for `D_r` |
| **D** Morse–Smale/persistence/watershed | persistence-weighted continuous `u_r` (geodesic softmax / basin diffusion) | merge-tree containment matrix `C_{r->s}` (two filtrations: bank vs channel), hierarchical persistence ratios | normalized `m_r` -> §4 | natural component count and nesting; scale-independent persistence weights; no raster | spurious critical points on P1 noise/flat faces; global persistence threshold; binary separatrices; nested small bank cancelled | persistence cutoff/soft width `sigma`, smoothing of scalar field before tree |
| **E** Anisotropic CED + flow accumulation | anisotropic screened/directed fields; flow-based `q_ch` | contour/flow-aligned tensor `D_r`; directed advection/flow plus `K` for opposite regimes | normalized `m_r`; axes `t_c,t_ch` -> §4 | contour-aligned continuity; downstream-only channel propagation; physically motivated for channels/walls | closes gaps/merges channel with slope; flat triangles break gradient/flow; false channels from boundary/sliver routing; tidal boundary absent | anisotropy strength `alpha/beta`, tensor radius `rho`, flow scale `A_scale`, `K`/advection strength |

No family is selected here. #221 runs all five (with symmetric vs directed `K` variants) on #220's
synthetic testbed against the same metrics and negative controls; the author receives the
per-scene trade-off table, not a pre-chosen winner. Product default remains frozen per `#161`.

---

## 8. Where this feeds the project

`backlog/new/221_landform_region_experiment_plan.md` (sweep design on #220), future GEOMORPH
implementation tickets (`src/geomorph/region_*` design names in §4), `#216`/`#218` coefficient
dispatcher (weighted sums only), and `#217` real-chart control-zone audit. `docs/refs/README.md`
index row added. This digest does not modify `src/` or product default.
