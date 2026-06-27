# 027 — Flow accumulation and channel initiation threshold over TIN

- Stage: 4
- Module: GEOMORPH
- Complexity: hard
- Depends on: 026
- Blocks: 028

## Goal
Compute flow accumulation (upslope contributing area) and specific catchment area (SCA) over triangulated network, by traversing TIN faces in topological order (top to bottom), and by slope-area threshold (Montgomery–Dietrich) identify face candidates for "channels". This feeds thalweg/tracing (028) and is the geomorphology layer that should "earn" its keep by reducing error vs naive interpolation (Stage 3).

## What to do
- Rely on flow direction from 026 (per-face steepest-descent / D-infinity weights via shared half-edge); accumulation does NOT recompute directions, consumes flow weights `P_ki`.
- `src/geomorph/flow_accum.{h,cpp}` — separate responsibility "accumulation over DAG":
  - Build flow-DAG over existing DCEL: nodes = TIN faces, directed edge `k→i` with weight `P_ki` when spilling via shared half-edge (DCEL `twin`/`next` → O(1) adjacency). Do not introduce third-party graph type — adjacency = DCEL itself + index-handles (`vector`).
  - Face Δ-contribution: `Δ_i` = triangle area via exact `orient2d` (`2A_T = orient2d`), load weight `r_i=1` (contributing area).
  - Master recursion (Tarboton & Baker 2008, eq.3): `A_i = r_i·Δ_i + Σ_{k:P_ki>0} P_ki·A_k`.
  - Topological traversal Kahn (peeling by indegree-0): confluence face emitted ONLY after all contributors. Deterministic queue order (sort by face-index, not hash-order) → byte-identical output.
  - Acyclicity: back-edge = closed depression (scour pit/basin) → mark `sink` + low confidence, **not** raster fill.
  - Flat/near-zero-gradient faces: tie-break deterministic by index, via EXACT `orient2d`, no epsilon.
  - SCA `a_i = A_i / b_i`, where `b_i` is out-flow shared-edge length (Moore et al. 1991, a=A/b); define `b` consistently for TIN and fix choice in comment/DECISIONS.
- `src/geomorph/channel_init.{h,cpp}` — separate responsibility "channel threshold":
  - Slope-area form Montgomery–Dietrich 1992 verbatim: `(A/b)·S² = C`, band `25 m < (A/b)S² < 200 m`; `S_i` is magnitude of per-face gradient from 026 (depth instead of elevation, downslope = deeper).
  - Face marked `channel` when `(A/b)S² ≥ C` (C is parameter, default from band; fix value deterministically).
- Export per-face `A_i`, `a_i`, `S_i`, flags `channel`/`sink` to data for Python plotter (logic in C++; Python only draws).
- If multi-downslope-edge split needed beyond D-infinity weights from 026 — that is **sub-task**: exact split weights in FFN were behind paywall, see stop-flag below; do not embed here.

## Acceptance (DoD)
- Contribution to Stage 4 gate: over TIN draw faces colored by `log(A)`/SCA, with highlighted `channel` faces (where `(A/b)S²` exceeds threshold) and marked `sink` faces. Visible that accumulation concentrates in thalwegs/channels, not dispersed, and channels lie in relief depressions, not on banks.
- Invariant tests (stage does not exist without gate AND test):
  - **Conservation:** on acyclic fixture sum over "leaf-outlets" = total area of all faces (`Σ A_outlet = Σ Δ`), mass contribution not lost or duplicated; `Σ_j P_ij = 1`, `0 ≤ P_ij ≤ 1`.
  - **Topo-order:** on synthetic slope (channel+bank+slope) face downstream has `A` strictly ≥ sum of `A` of its contributors + own Δ; manual check 2–3 specific confluences (input → expected A).
  - **Determinism:** two runs on same fixture → byte-identical export `A/a/S/flags`.
  - **Threshold:** on fixture with given `A,b,S` face marked `channel` exactly when `(A/b)S² ≥ C` (boundary cases on both sides).
  - **Sink:** artificially introduced closed depression yields `sink` flag, not cycling/hanging traversal.

## Public sources
- Tarboton, D.G. & Baker, M.E. (2008). Towards an Algebra for Terrain-Based Flow Analysis. Innovations in GIS 13, CRC Press. DOI:10.1201/9781420055504; full text hydrology.usu.edu/dtarb/TarbotonBakerFinal.pdf. (verified — master recursion eq.3, conservation eq.1, applicability to grid/TIN/contour verbatim.)
- Rheinwalt, A., Goswami, B. & Bookhagen, B. (2019). A Network-Based Flow Accumulation Algorithm for Point Clouds: Facet-Flow Networks (FFNs). JGR: Earth Surface, 124, 2013–2033. DOI:10.1029/2018JF004827. (verified — TIN-native per-facet gradient + shared-edge SCA + topological accumulation; confluence waits for all contributions.)
- Moore, I.D., Grayson, R.B. & Ladson, A.R. (1991). Digital terrain modelling. Hydrological Processes, 5(1), 3–30. DOI:10.1002/hyp.3360050103. (verified — SCA a=A/b.)
- Montgomery, D.R. & Dietrich, W.E. (1992). Channel Initiation and the Problem of Landscape Scale. Science, 255(5046), 826–830. DOI:10.1126/science.255.5046.826. (verified — eq.5/6, band 25–200 m read verbatim.)
- Montgomery, D.R. & Dietrich, W.E. (1988). Where do channels begin? Nature, 336(6196), 232–234. DOI:10.1038/336232a0. (verified — generalized slope-area A·S^θ.)
- Tarboton, D.G. (1997). A new method for the determination of flow directions and contributing areas in grid DEMs. (verified — per-facet slope vector eq.1–3, foundation of direction from 026.)
- Details and formulas verbatim: docs/GEOMORPHOLOGY_METHODS.md §5 (accumulation + channel threshold).
- (Constant-stream-drop threshold Tarboton, Bras & Rodriguez-Iturbe 1991, DOI:10.1002/hyp.3360050107 — verified, but objective choice of A_t deferred to separate sub-task, not here.)

## Clean-room notes
- All methods are textbook public hydrology (TauDEM, GRASS r.watershed, SAGA, RichDEM decades of open-source); do NOT copy code TauDEM/RichDEM/SAGA (GPL), only published formulas.
- TIN-only maintained: accumulation computed OVER TIN (per-face Δ via exact orient2d, half-edge adjacency via DCEL); **no raster** to "borrow" D8/D-inf 3×3 window — that is chart resampling, forbidden.
- Exact predicates: face areas and tie-break on flat faces via EXACT orient2d, no epsilon/long double. This task does NOT insert new vertices (only marks existing faces) — invariant "new vertices strictly inside face / on constrained edge" not violated.
- **Stop-flag (needs-citation):** exact weights for multi-downslope-edge split inside FFN were behind paywall and NOT read verbatim. If split needed beyond D-infinity weights from 026 — either get full text Rheinwalt 2019, or design split from first principles (project steepest-descent vector onto exit edges, weight by edge length) and cite EXACTLY that construction, not passing it off as formula from paper. This is stop-point for separate sub-task, not this commit.
- Depressions on bottom real (scour pits, basins): back-edge → `sink` flag + low confidence, **not** filling (fill is raster technique).

Task file: `/home/localadm/projects/leadline/backlog/new/027-geomorph-flow-accumulation-channel-threshold.md`


## ✅ Completed (2026-06-23)
Commits a039bd9→a5ce396. Priority-Flood (Barnes 2014) + breach (no-fill); thalweg tracked (top-A 20m from axis), sink 957→25. channel_init slope-area. Gate gates/flow_accum_analytic.png. Controlled by: 026. Sources: DECISIONS.
