# 030 — Anisotropic interpolation along dominant slope/channel direction

- Stage: 4
- Module: GEOMORPH
- Complexity: hard
- Depends on: 024, 028
- Blocks: 033

## Goal
Replace isotropic blending (Stage 3) with directed interpolation where
structure tensor shows pronounced slope/channel direction: kernel/weights
stretched along contour (⊥ gradient), smoothly transitioning to isotropy in saddles and
flat zones. This is the layer for which Stage 4 was undertaken — it should
reduce error vs naive isotropy without breaking bracket invariant.

## What to do
Single responsibility: build direction field from TIN and apply
gradient-guided (steering) weights when evaluating new vertex. LVA kriging over TIN graph
(section 7.4 of notes) is **separate sub-task, not included here** (marked below).

- `src/geomorph/anisotropy.{h,cpp}` — new module:
  - Per-face P1 gradient: `Vec2 faceGradient(FaceId)` — `grad z = Σ_k z_k·grad N_k`,
    `grad N_k = (1/(2A))·[y_{k+1}-y_{k+2}; x_{k+2}-x_{k+1}]`, `2A = orient2d(...)`
    (exact integer-signed area; division only in double weights, not in
    predicates). Formula — Nentchev §4.1.3 (eq. 4.41).
  - Structure tensor at vertex via 1-ring half-edge traversal (DCEL from 024):
    `S(v) = (Σ_{f∈ring} A_f·g_f g_fᵀ)/(Σ A_f)` (area-weighted).
  - Closed 2×2 SVD/eigendecomposition S(v) → `θ(v)` (major axis = along contour),
    `λ1≥λ2`; coherence `c(v)=(λ1-λ2)/(λ1+λ2)∈[0,1]`.
  - Structure `DirectionField { θ, c }` per vertex; deterministic traversal
    (order by half-edge indices, fixed tie-break).
- `src/interpolate/`: extension point (Open/Closed) — add directed
  estimator in one file + one registration line, **not** touching core cdt/dcel:
  - `anisotropicWeight`: reduced distance `h'² = hᵀ M h`,
    `M = Rᵀ·diag(1,1/a²)·R`; `a(c)=1+(a_max-1)·c` (smooth iso↔aniso transition).
  - Steering Gaussian kernel (Takeda 2007), support limited by k-ring/radius.
  - Angle convention (azimuth vs math, major/minor) fixed in `DECISIONS.md`
    in one variant; limit `a_max` (tie to c) against artifact "stripes".
- Sliver faces (small `2A`, noisy `g_f`) damp/discard.
- Plotting — `tools/` (Python plots only exported θ/c and field,
  no geometry computation).

Size explicitly large → if doesn't fit commit limit (≤~50 rows, ≤2 files),
split to sub-commits: (a) per-face gradient + test; (b) structure tensor +
SVD + test; (c) directed estimator + transition + gate. LVA kriging (7.4) —
separate task.

## Acceptance (DoD)
- **Gate image:** direction field (strokes θ along contours, saturation = c)
  over TIN + synthetic isobaths, where along channel lines stretch along channel, and in
  flat zones/saddles pattern is isotropic (c→0). Visible that directedness
  activates only where it really exists.
- **Invariant tests:**
  - *Bracket:* on fixture "channel between 10 and 15 m" each synthetic 12-m
    vertex stays in [10,15]; violation count = 0 (directedness should not
    push value outside corridor more than isotropy).
  - *Consistency:* original nodes reproduced exactly (zero deviation).
  - *Determinism:* one input → byte-identical θ/c and evaluations (fixed traversal order,
    2×2 SVD closed).
  - *Directedness:* on analytical face with known constant ∇z
    `faceGradient` matches expected; in saddle fixture c≈0 → a≈1 (evaluation
    converges to isotropic).
- (project rule: stage does not exist without gate image AND invariant test)

## Public sources
- docs/GEOMORPHOLOGY_METHODS.md §7 (Anisotropic / directed interpolation) —
  formulas 7.2, algorithm 7.3, clean-room 7.6, pitfalls 7.7.
- **Isaaks, E.H. & Srivastava, R.M. (1989).** An Introduction to Applied
  Geostatistics. Oxford Univ. Press. ISBN 0-19-505012-6. (verified)
- **Goovaerts, P. (1997).** Geostatistics for Natural Resources Evaluation.
  Oxford Univ. Press. ISBN 0-19-511538-4. (verified)
- **Takeda, H., Farsiu, S. & Milanfar, P. (2007).** Kernel Regression for Image
  Processing and Reconstruction. *IEEE TIP* 16(2):349–366.
  DOI:10.1109/TIP.2006.888330. (verified) — structure tensor + steering kernel.
- **Nentchev, A.** PhD thesis (TU Wien), *Numerical Analysis and Simulation in
  Microelectronics by Vector Finite Elements*, §4.1.3, eq. 4.41. (verified) —
  constant P1 gradient per face.
- **SAS/STAT** PROC KRIGE2D: Geometric Anisotropy. (verified) — rotation/scale
  matrices, reduced distance.
- LVA kriging over TIN graph (§7.4: Boisvert–Deutsch 2011 DOI:10.1016/j.cageo.2010.03.021;
  Boisvert–Manchuk–Deutsch 2009 DOI:10.1007/s11004-009-9229-1) — deferred to
  separate sub-task, not implemented here.

## Clean-room notes
- All four method families are long-published classics; basic math
  (rotation/scale, structure tensor, steering kernel, P1 gradient) public-domain.
- **STOP/needs-citation:** specific transition function `a(c)=1+(a_max-1)·c` without
  public source do not consider ready — either rely on steering literature
  (transition via tensor coherence is public technique), or calibrate and
  record in DECISIONS.md as conscious choice.
- **Steering patents (US 7,889,950; 8,264,614; 8,755,636):** patents on
  systems/devices, not on math published in IEEE TIP. **Do NOT copy**
  code/pipelines of Milanfar/Takeda — implement formula independently over TIN.
- TIN-only maintained: all computed over faces/half-edge (per-face gradient, 1-ring
  tensor), no raster as primary structure.
- New vertices strictly inside face (steering kernel evaluation over neighbors);
  original nodes/edges unchanged.
- Anisotropic metric M for **weights only**, not predicates: orient2d /
  inCircle remain exact integer.

## Plan (2026-06-23, agent 030 — anisotropic interpolation along slope)
First ASSESS: what already exists in src/interpolate/aniso_estimator.{h,cpp} and src/geomorph/anisotropy.{h,cpp}
(structure tensor). Possibly partially ready — honestly say what exists. OPEN (if): interpolation,
stretched ALONG slope/contours (anisotropic), not isotropic — neighbor weights depend on
structure tensor direction. Implement/complete, with public source (Mitasova-Hofierka 1993 RST anisotropy / notes).
Test: on sloped analytical bottom anisotropic interpolation more accurate than isotropic along slope (RMSE);
originals exact; determinism. Gate tools/aniso_gate.cpp (stub ready, in CMake) + plot: isotropic vs anisotropic.
OK TO EDIT: src/interpolate/aniso_estimator.{h,cpp}, src/geomorph/anisotropy.{h,cpp}, tests/aniso_estimator_test.cpp,
tests/anisotropy_test.cpp, tools/aniso_gate.cpp, tools/plot_aniso.py, gates/. CANNOT: CMake/JOURNEY/DECISIONS/
core(cdt/dcel/predicates), commit. If already fully ready — say so and just build gate.


## ✅ Completed (2026-06-23)
Commit f513f7b. anisotropy(structure tensor)+aniso_estimator(steered MLS) existed; added gate+test for gain. HONEST NEGATIVE: 
directedness does not improve RMSE on analytics (P1 optimal, channel undersampled). Mechanism correct (kernel along contours). 
LVA kriging — separate sub-task.
