# 028 — Thalweg / drainage network extraction from TIN (channels + banks)

- Stage: 4
- Module: GEOMORPH
- Complexity: hard
- Depends on: 025, 027
- Blocks: 029, 030

## Goal
Extract thalweg network (channels/gullies) and dual ridge network (banks/crests) **over TIN**: from flow accumulation above threshold and by convergent plan curvature of valleys. This is the project's core interest — thalweg network distinguishes geomorphologically reconstructed bottom from naive Stage 3 interpolation. Lines traced over faces, non-dispersively (no kinks), stitched into graph and placed in TIN as constrained break-edges for subsequent carving (029) and validation (030).

## What to do
Single responsibility: **detection + tracing + stitching of thalweg/ridge network over TIN**. Drainage-enforcement/carving (inserting Steiner vertices, lowering profile, ANUDEM) is separate task 029; here only line extraction and marking as constrained. If estimate exceeds commit limit (≤~50 rows, ≤2 files, 1 module) — split to sub-tasks: (a) critical points + classification; (b) slowline tracing over faces; (c) stitching/pruning/smoothing.

- New module `src/geomorph/thalweg.{h,cpp}` (channel network) over existing per-face gradient / accumulation (025) and plan-curvature (027). Do not touch `cdt`/`dcel`/`predicates` — only consume their interfaces.
- **Critical points (Morse) via 1-ring half-edge traversal:**
  - `isPit(v) = ∀u∈1-ring: z[u] > z[v]` (strictly; equality → flat, separate branch).
  - Saddle via alternation-count: cyclically order 1-ring (CCW by half-edge), `sign_i = sign(z[u_i]-z[v])`, `isSaddle(v) = flips ≥ 4` (regular=2, extremum=0). Deterministic tie-break at equal heights.
  - API: `struct CriticalPoint { VertexId v; enum class Kind {Pit, Saddle, Peak, Regular} kind; }`; `std::vector<CriticalPoint> classifyCritical(const Tin&)`.
- **Thalweg tracing over faces (non-dispersive):** from each saddle emit two steepest-descent lines (thalwegs to pits) and two steepest-ascent lines (ridges to peaks). Slowline ⊥ contours, traced by per-face aspect (D8-LTD analog over faces: choose continuation minimizing **accumulated** cross-slope deviation `Σ|TD_i|` from descent direction — Orlandini–Moretti), not post-smoothing. Intermediate trace points are candidate nodes strictly inside face / on edge; at this stage they only describe polyline, actual Steiner vertex insertion in 029.
- **Dual thalweg criterion:** (1) flow accumulation `A(c) ≥ A_threshold` from 025; (2) convergent plan curvature `κc < 0` from 027 (fix sign convention — deeper = lower — in one place and verify on analytical channel). Ridge dual: divergence `κc > 0` + dispersal-area `≥ S_c`.
- **Stitching into network and pruning:** link thalweg segments saddle↔pit and ridges saddle↔peak into graph (course lines / ridge lines, Cayley–Maxwell); prune by significance: thalweg if `drainage_area ≥ A_c`, ridge if `dispersal_area ≥ S_c` (Moretti–Orlandini). API: `struct ThalwegNetwork { std::vector<Polyline> channels, ridges; }`.
- **Smoothing without kinks — only new trace nodes**, with check via exact `orient2d` that point stays inside its face and does not cross constrained edge (do not touch original nodes).
- **Endorheic basins** connect via spilling-saddle at topology graph level — do not change relief here (any height edit is already 029).
- Mark final lines as constrained immutable break-edges TIN (flag, no re-triangulation at this stage).
- **Confidence per segment:** higher for larger drainage area, lower for noisy curvature / sparsity (for gate 030 — transparency/hatching).
- Plotter `tools/plot_thalweg.py`: reads **exported** network (nodes + polylines + confidence), draws over Stage 3 isobaths. No geometry in Python — plotting only.

## Acceptance (DoD)
- **Contribution to Stage 4 gate** (image): on analytical test bottom (channel + bank + slope + quay wall from CLAUDE.md) over Stage 3 isobaths visible thalweg network running **along channel bottom**, and ridge **along bank top**; lines smooth (no D8-kinks); confidence shown by transparency. Show sensitivity to `A_threshold` (2–3 density values) — noted in notes as mandatory for gate.
- **Invariant tests (`tests/thalweg_test.cpp`, `LL_TEST`):**
  - On analytical bottom with one channel: ≥1 thalweg extracted, its nodes lie in zone `κc<0` and its cross-slope coordinate close to channel axis (verify 2–3 specific points manually, input → expected output, not just summary).
  - **Determinism:** one input → byte-identical network export (nodes, polyline order, confidence). Deterministic saddle tie-break.
  - **Containment:** each new trace node strictly inside its face / on edge via exact `orient2d`; none crosses constrained edge; original nodes unchanged (zero deviation).
  - **Saddle classifier:** on fixture with known saddle (monkey-saddle/flat faces included) alternation-count gives correct Kind.
- Project rule: stage does not exist without gate image **AND** invariant test.

## Public sources
All from notes `docs/GEOMORPHOLOGY_METHODS.md` §6.5, §3.6 (only `verified`):
- **Cayley, A. (1859).** On Contour and Slope Lines. *Phil. Mag.* 18(120), 264–268. DOI:10.1080/14786445908642760. (course/ridge lines)
- **Maxwell, J.C. (1870).** On Hills and Dales. *Phil. Mag.* 40(269), 421–427. DOI:10.1080/14786447008640422.
- **Pfaltz, J.L. (1976).** Surface Networks. *Geographical Analysis* 8(1), 77–93. DOI:10.1111/j.1538-4632.1976.tb00530.x.
- **Werner, C. (1988).** Formal analysis of ridge and channel patterns. *Annals AAG* 78(2), 253–270. DOI:10.1111/j.1467-8306.1988.tb00206.x.
- **Peucker, T.K. & Douglas, D.H. (1975).** Detection of surface-specific points by local parallel processing. *CG&IP* 4(4), 375–387. DOI:10.1016/0146-664X(75)90005-2. (seed/topological network order)
- **Orlandini, S. et al. (2003).** Path-based methods for nondispersive drainage directions. *WRR* 39(6), 1144. DOI:10.1029/2002WR001639. (D8-LTD)
- **Orlandini, S. & Moretti, G. (2014).** Analytical basis for determining slope lines in grid DEMs. *WRR* 50(1), 526–539. DOI:10.1002/2013WR014606. (smooth thalweg without kinks)
- **Moretti, G. & Orlandini, S. (2023).** Thalweg and Ridge Network Extraction From Unaltered Topographic Data. *JGR: Earth Surface* 128, e2022JF006943. DOI:10.1029/2022JF006943 (CC-BY). **Stop-point:** trademark terms ("LANDMARK", "average rejunction length") and exact thalweg definition not confirmed verbatim behind paywall — verify via open-access PDF at idrologia.unimore.it **before** using in code/docs.
- **Hooshyar, M. et al. (2016).** Valley and channel networks extraction based on local topographic curvature. *WRR* 52(10), 8081–8102. DOI:10.1002/2015WR018479. (dual criterion curvature+accumulation)
- **Montgomery & Dietrich (1989).** Source areas, drainage density, channel initiation. *WRR* 25(8), 1907–1918. DOI:10.1029/WR025i008p01907. (channel initiation threshold)
- **Pelletier, J.D. (2013).** A robust, two-parameter method for drainage networks. *WRR* 49(1), 75–89. DOI:10.1029/2012WR012452.
- Plan/tangential curvature (sign = valley vs ridge): attribute to **Krcho (1991)** / **Mitášová & Hofierka (1993)**, *Math. Geology* — **not** Zevenbergen–Thorne (notes §6.5, attribution note).

## Clean-room notes
- All methods public, peer-reviewed, widely described in open-source (GRASS, WhiteboxTools, TopoToolbox). Pit/saddle classification, slowlines over faces, D8-LTD — standard.
- **TIN-only maintained:** critical points and tracing via half-edge traversal / per-face aspect, no raster as primary structure (raster DTM only held-out truth in 030).
- **New nodes strictly inside faces / on constrained edges**, verified by exact `orient2d`; original soundings/contours immutable (ZERO tolerance). No constructed intersections in v1.
- **Trip-wire:** each step traced to citation above. Specific confidence-weight/Steiner heuristic on trace **without source → STOP, needs-citation**, do not invent. Depressions: raster depression-filling forbidden (alters chart) → spilling-saddle at topology level. Historical Cayley 1859 / Maxwell 1870 not read in full (contents via Pike/Evans/Hengl 2009) — do not cite verbatim.

Task file: `/home/localadm/projects/leadline/backlog/new/028-thalweg-network-extraction.md` (proposed name; content above).

## Plan (2026-06-23, agent 028b — smooth tracing)
Core 028 ready (traceNetworkPruned, prominence+curvature; ridge-in-channel fixed, §50). OPEN: smooth non-dispersive 
tracing over faces (no D8-kinks). First ASSESS current state (read thalweg.{h,cpp}, JOURNEY §50/§53). Implement 
face-based slowline minimizing accumulated cross-slope deviation Σ|TD| (Orlandini-Moretti 2014, D8-LTD; notes §6.2). 
New trace points strictly inside faces / on edges, exact orient2d containment, originals immutable. Test: smoother 
trace (fewer angle kinks) on analytical channel; containment; determinism. Gate: thalweg_render before/after. OK 
TO EDIT: thalweg.{h,cpp}, thalweg_test, thalweg_render, plot_thalweg.py, gates/. CANNOT: CMake/JOURNEY/DECISIONS/
core(cdt/dcel/predicates), commit.


## ✅ Completed (2026-06-23)
Commits d3efec3(ridge-fix §50)+6a1ed23(028b smooth). smoothNetwork D8-LTD: jaggedness −49%, containment orient2d, 
originals immutable. prominence+curvature pruning. Gates thalweg_analytic/_smooth. Moretti-Orlandini significance 
connected (eaa8a4b, redundant with prominence — JOURNEY §53).
