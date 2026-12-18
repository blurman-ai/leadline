# 025 — Curvature over TIN: profile/plan/tangential + ridge/bank detection

> **Closed 2026-12-18 as superseded: bank lifts write heights past the relaxation, which BRIEF §1.1 (2026-12-14) forbids; banks now enter through normals (#227) and the landform track (#217–#226).**

> ✂️ **Trimmed 2026-07-02 — detector shipped, scope narrowed to bank reconstruction.** Signed plan-curvature
> (`planCurvatureAt` in `src/geomorph/curvature.*`) is DONE (kc>0 = bank, confirmed +0.81). The original
> `ridge_valley.*` line-extraction was superseded by the coherent-components / #113 classifier — **drop it.**
> Remaining scope = the "Re-focus 053" section at the bottom: bank reconstruction (sign-confirm via dz/dn +
> gather bank soundings + bracket-clamp lift), mirroring completed #051 for channels.

- Stage: 4
- Module: GEOMORPH
- Complexity: hard
- Depends on: 024
- Blocks: 028, 030

## Goal
Compute seabed surface curvature **over TIN** (no raster): profile (along slope), plan/tangential (across) and optionally discrete mean/Gaussian/principal via cot-Laplacian and angle-deficit. By sign of plan curvature, extract ridge lines (banks/ridges, κc>0) and valley lines (channels/troughs, κc<0) — this is main across-slope morphology discriminator, which routing (028) and validate (030) rely on.

## What to do
- New module `src/geomorph/curvature.{h,cpp}` (one responsibility: curvature per-vertex). Relies on per-face gradient from 024 (`src/geomorph/gradient.*`) and DCEL 1-ring.
- Result structure (passive data carrier), per-vertex, in float AFTER CDT fixation:
  - `struct VertexCurvature { double profile; double plan; double tangential; double slope; double confidence; };`
  - vector field `std::vector<VertexCurvature>`, index = DCEL vertex index.
- Algorithm profile/plan/tangential (section 3.3 of docs), complexity O(V):
  1. vertex-gradient (p,q) — area-weighted average of per-face gradients over 1-ring in **deterministic half-edge order**;
  2. second derivatives (r=fxx, s=fxy, t=fyy) — local least-squares quadric `z=ax²+by²+cxy+dx+ey+g` over 1-ring (fallback to 2-ring on degeneracy), `r=2a, t=2b, s=c`;
  3. `S=sqrt(p²+q²)`; substitute into Peckham 2011 formulas:
     `κp = -S⁻²·(p²r + 2pq·s + q²t)`,
     `κc = -S⁻³·(q²r - 2pq·s + p²t)`,
     `κt = (q²r - 2pq·s + p²t)/(-S²·sqrt(1+S²))`;
  4. slope-floor: when `S<ε` don't compute κc/κt (S⁻³ blows up) — mark confidence≈0;
  5. confidence ↓ on thin/sharp faces, high least-squares residual, at constrained-edges (densified, not original data), and when S→0.
- Cross-check signs: separate function computing Kprofile/Kplan via ZT-stencil (section 3.2) **only in test** on analytic paraboloid/channel — NOT in pipeline (stencil is raster, not for chart).
- Line detection (section 3.5, geomorphometric path) — `src/geomorph/ridge_valley.{h,cpp}` (separate sub-task, see below): mark κc<0 valleys / κc>0 ridges with threshold on |κc| and slope, link neighboring marked vertices along half-edge into polylines, prune to width 1. Lines **don't** cross constrained-edge contrary to bracketed-depths.
- Export per-vertex curvature and ridge/valley polylines into simple text/CSV dump for Python-plotter (Python doesn't compute geometry).
- Directed/principal principal curvatures (Rusinkiewicz, section 3.4) and OBS-extremality (3.5 pt.3) — **move to separate sub-task** (large, separate commit): this task = profile/plan/tangential + geomorphometric lines. Commit limit small — cutting.

## Acceptance (DoD)
- **Contribution to Stage 4 gate:** Python-plotter (`tools/`) draws TIN, over it — plan curvature field (two-pole map: red ridges / blue valleys) and extracted ridge/bank and channel/valley polylines. Clear that valleys lie in troughs between isobaths, ridges — on banks/ridges; on flat zones curvature suppressed (slope-floor), lines not reported there.
- **Invariant-tests:**
  - on analytic paraboloid of known sign — `κp,κc,κt` match in sign and magnitude with closed form; cross-check via ZT-stencil gives consistent sign (validating sign convention before trusting valley/ridge labels);
  - on analytic channel (synthetic trough) across channel `κc<0` (valley), on synthetic bank `κc>0` (ridge);
  - determinism: one input → byte-identical dump of curvature and polylines (fixed half-edge order);
  - bracket-compatibility: extracted polylines don't cross constrained-edge.
- (project rule: stage doesn't exist without gate-picture AND invariant-test.)

## Public sources
- **Peckham, S.D. (2011).** Profile, Plan and Streamline Curvature: A Simple Derivation and Applications. *Geomorphometry 2011*, 27–30. rivix.com/download/Docs/Peckham_2011_Curvature_Final.pdf. (verified) — κp/κc/κt formulas.
- **Zevenbergen, L.W. & Thorne, C.R. (1987).** Quantitative analysis of land surface topography. *Earth Surface Processes and Landforms*. (verified) — ZT coefficients for sign cross-check in test.
- **Evans, I.S. (1980).** An integrated system of terrain analysis and slope mapping. *Z. für Geomorphologie*, Suppl.-Bd. 36, 274–295. (verified) — provenance of curvature definitions.
- **Krcho (1991) / Mitášová & Hofierka (1993).** Tangential/planform curvature — source for tangential, **don't** attribute to ZT 1987 (stop-flag in docs §3/§6, table section 12).
- **Meyer, M., Desbrun, M., Schröder, P. & Barr, A.H. (2003).** Discrete Differential-Geometry Operators for Triangulated 2-Manifolds. DOI:10.1007/978-3-662-05105-4_2. (verified) — A_Mixed, cot-normal (for subsequent principal/mean sub-task).
- **Peucker, T.K. & Douglas, D.H. (1975).** Detection of surface-specific points… *CGIP*, 4(4), 375–387. DOI:10.1016/0146-664X(75)90005-2. (verified) — sign logic on 1-ring (optional, for network ordering).
- Full context and formulas: **docs/GEOMORPHOLOGY_METHODS.md §3** (3.2 formulas, 3.3 TIN-algorithm, 3.5 line extraction, 3.8 pitfalls).
- Principal curvatures with directions (Rusinkiewicz 2004, DOI:10.1109/TDPVT.2004.1335277) and ridge/valley extremality (Ohtake–Belyaev–Seidel 2004, DOI:10.1145/1015706.1015768) — for separate sub-task, not this commit.

## Clean-room notes
- All methods public: curvature definitions — textbook differential geometry (Evans 1980 / ZT 1987 / Peckham 2011); per-face gradient — DDG, patent-free; ridge/valley by κc sign — geomorphometry Peucker–Douglas (1975). Don't introduce specific weights/heuristics without source — otherwise STOP.
- **TIN-only held:** curvature computed per-face / over 1-ring half-edge, raster ZT-stencil used ONLY as test cross-check of sign, not as pipeline structure.
- **Exact predicates untouched:** orient2d/inCircle remain integer; curvature — float AFTER CDT fixation (cot/angles/gradients don't enter predicates).
- Task does NOT create new vertices: works on already-fixed densified-TIN; ridge/valley polylines lie along existing edges and don't cross constrained-edge contrary to bracketed-depths.
- Stop-point needs-citation: if specific numeric heuristic without public source needed for polyline linking/pruning or slope-threshold — stop and ask, don't make up.

---

## Re-focus 053 (direction 3: "find banks and raise surface to them")

Part of umbrella [053](053_geomorph_surface_umbrella.md). Signed plan-curvature detector
**already done** (`planCurvatureAt` in [curvature.h](../../src/geomorph/curvature.h),
kc>0 = ridge/bank; numerically confirmed: bank +0.81). Detector says WHERE and WHAT, but
not HOW MUCH — amplitude of rise must be MEASURED. This re-focus: from line detection to
**bank reconstruction**, mirror to channel [051](../completed/051_signed_channel_reconstruction.md),
but on light closed object.

**Why bank easier than channel:** bank bounded by SHALLOW side, usually denser sounding coverage
(shallows critical for safety) → easier to take amplitude from them than in channel;
object compact and closed → easier to extract than long thalweg.

Re-focus pipeline (after line detector from main part ready):

- **Sign confirmation by pair of lines** (need dz/dn-service from [024]): bank only if on both sides
  normal depth derivative **outward-consistent** (both sides deepen outward = local shallow between them). 
  Divergent signs → slope, DON'T touch.
- **Bank sounding gathering** (reuse `sampleDepth`, `kRingNodes`): soundings INSIDE
  closed bank contour → measured shallow.
- **Raise surface to measured shallow** with **bracket-clamp** (not shallower than measured,
  don't exceed bounding contours; originals-exact). Mirror carve from 051.
- **Amplitude source hierarchy (not equivalent):** (1) bank soundings — main path;
  (2) geometry (width/slope of contour approach) — fallback, **low confidence**; no
  data → **exactly naive**. Always (1) first.

Re-focus gate: in viewer (050/052) — bank detection + bank soundings + toggle naive/raise + section through bank 
(naive vs raise vs truth by eye). Metric — **local shape at bank**, not area-wide RMSE across map. Invariants: 
originals-exact, bracket, "no soundings → == naive". Any outcome — result (no bank surveys → nothing to reconstruct, 
naive right by construction).

Channels / thalweg axis / profile along channel — NOT here, that's [051]. Here only banks.

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

VERDICT: current but REFRAME under the case contract (#117 part 2): bank TOP = flat inside the
shallowest closed contour = case-2 (ridge-stage territory, no spline correction, no points);
bank FLANKS = case-1. The remaining 'bank reconstruction' scope must say which case each step
serves. Known measured state: bank flanks get wrong-direction spline corrections 69% (117 part 3).
CHECK SOUNDING: `upscale_lab --spots` bank rows (closure median / wrongDir) + regionalSurfaceError Bank
region + /view toggle. Target direction: bank flank wrongDir down, Bank RMSE not worse.
