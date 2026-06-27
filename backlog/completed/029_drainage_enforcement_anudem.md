# 029 — Drainage enforcement: elimination of false pits and carving of thalwegs (ANUDEM-style carving over TIN)

- Stage: 4
- Module: GEOMORPH
- Complexity: hard
- Depends on: 028
- Blocks: 030, 033

## Goal
Ensure continuous downslope flow at bottom: remove spurious pits remaining after interpolation/contouring, by carving monotonically-descending thalwegs from each false pit to lower outlet. Work strictly over TIN (half-edge), chart's original nodes untouched, new lowered vertices only Steiner vertices inside faces / on constrained edges. Method is publicly described ANUDEM descending-chain (Hutchinson 1989; Hutchinson, Xu & Stein 2011).

## What to do
- New module `src/geomorph/drainage_enforce.{h,cpp}` — single responsibility: carving false pits. Do not touch `cdt`/`dcel`/`predicates`.
- API (thin surface over DCEL):
  - `struct EnforceParams { int64_t toleranceQ; /* in quantized depth units */ int maxBreachLen; int64_t maxBreachDepthQ; bool allowFillFallback = false; };`
  - `struct CarvedChain { std::vector<VertexId> path; std::vector<HalfEdgeId> markedEdges; ConfidenceTag conf; };`
  - `[[nodiscard]] EnforceResult enforceDrainage(Dcel& tin, const CriticalPoints& cp, const EnforceParams& p);` where `EnforceResult` carries counters (pits before/after, carved/skipped) and list of `CarvedChain` for gate.
- Dependency on 028 (critical-point pass): use ready classification pit/saddle/peak (alternation count, CCW half-edge traversal — section 6.2/6.3 of notes). Do not duplicate classifier; if 028 gives `CriticalPoints`, consume it.
- Algorithm (section 6.4 of notes, ANUDEM-style carving — recommended):
  1. Pit filter: spurious if node not marked as declared real basin. Real pits — leave alone.
  2. For each spurious pit `s` search via half-edge traversal for **lowest saddle** on watershed rim, leading to strictly lower vertex/outlet/boundary (search by critical points + monotone front, like ANUDEM; priority-queue by key `(z, vertexIndex)` for determinism).
  3. Build descending chain `s → saddle → outlet`. Insert **only new Steiner vertices strictly inside faces or on constrained edges** (via insertion API from `cdt`/`dcel`; no constructed intersection points). Original nodes — ZERO tolerance, do not move.
  4. Lower chain to monotone profile: `z'[node] = max(z_target[node], z_orig[node] − toleranceQ)`; limit `maxBreachDepthQ`/`maxBreachLen` and **DEPARE bracket** (thalweg 12 m between contours 10 and 15 m stays in [10,15]). If monotonicity requires contradicting data beyond tolerance/bracket — **skip** (leave pit) and mark low confidence.
  5. Mark carved thalweg as constrained immutable break-edges (re-triangulation does not flip them).
  6. Re-pit-pass: re-classify; return counters.
- Sign convention (section 6.7): bottom deeper = lower. **Filling forbidden by default** — it raises bottom (shallows), anti-conservative. Default — carving. Keep `allowFillFallback` off; do not implement fill in this task (defer to separate sub-task if needed).
- Confidence: along synthetically carved thalwegs emit **low** confidence (input for layer 030); specific weight — take from general confidence module, do not invent here.
- Determinism: priority-queue with explicit tie-break by `vertexIndex`; no hash-order. One input + same params → byte-identical set of carved vertices/edges.
- Plotting — separate Python in `tools/` (reads exported carved chains and pit markers, draws only; no geometry computation).
- Size: module with single responsibility. If carving descending-chain + flat-edge rectification (Garbrecht–Martz 1997, section 6.4) exceed commit limit — **split to sub-tasks**: (a) pit-filter + lowest-saddle search; (b) descending chain construction/lowering + bracket-clamp + constrained-marking; (c) flat-edge rectification separately.

## Acceptance (DoD)
- **Gate image** (contribution to Stage 4 gate): TIN with highlighted spurious pits BEFORE and overlaid carved thalwegs AFTER; visible that false pits vanished, thalwegs descend monotonically to outlet and do not cross constrained contours. Real basins remain untouched.
- **Invariant tests** (`tests/drainage_enforce_test.cpp`, harness `LL_TEST`):
  - *Spurious-pit reduction:* on fixture with known false pit (channel with artificial local minimum) `pitsAfter < pitsBefore`, real basin preserved.
  - *Consistency / zero-tolerance:* each chart's original node reproduced exactly (zero depth deviation) after carving.
  - *Bracket:* any carved thalweg vertex numerically stays in DEPARE bracket of original contours (12 m does not leave [10,15]); violation count = 0.
  - *Monotonicity:* along each carved chain profile monotonically descends to outlet.
  - *Determinism:* re-run yields byte-identical set of carved vertices/edges.
- (Project rule: stage does not exist without gate image AND invariant test.)

## Public sources
- **Hutchinson, M.F. (1989).** A new procedure for gridding elevation and stream line data with automatic removal of spurious pits. *J. Hydrology*, 106(3–4), 211–232. DOI:10.1016/0022-1694(89)90073-5. (verified)
- **Hutchinson, M.F., Xu, T. & Stein, J.A. (2011).** Recent Progress in the ANUDEM Elevation Gridding Procedure. *Geomorphometry 2011*, 19–22. geomorphometry.org/uploads/pdf/pdf2011/HutchinsonXu2011geomorphometry.pdf. (verified — "lowest adjacent saddle / descending chain condition / elevation tolerance" read verbatim)
- **ESRI.** How Topo to Raster works. (verified — independent public description of ANUDEM, Tolerance 1) — use as second independent method source instead of proprietary code.
- **Soille, P., Vogt, J. & Colombo, R. (2003).** Carving and adaptive drainage enforcement of grid DEMs. *WRR*, 39(12), 1366. DOI:10.1029/2002WR001879. (verified) — for breaching/carving fallback.
- **Lindsay, J.B. (2016).** Efficient hybrid breaching-filling sink removal… *Hydrological Processes*, 30(6), 846–857. DOI:10.1002/hyp.10648. (verified) — least-cost breach / hybrid.
- **Zhang, F., Zhou, Q., Li, Q., Wu, G. & Liu, J. (2018).** An enhanced approach for surface flow routing over drainage-constrained TINs. *Transactions in GIS*, 22(1), 43–57. DOI:10.1111/tgis.12294. (verified — closest published precedent for drainage enforcement precisely on TIN; first author Fangli Zhang, volume/pages 22(1):43–57)
- **Garbrecht, J. & Martz, L.W. (1997).** The assignment of drainage direction over flat surfaces… *J. Hydrology*, 193(1–4), 204–213. DOI:10.1016/S0022-1694(96)03138-1. (verified) — for flat-edge rectification (if split to sub-task).
- **Barnes, R., Lehman, C. & Mulla, D. (2014).** Priority-Flood… *Computers & Geosciences*, 62, 117–127. DOI:10.1016/j.cageo.2013.04.024. (verified — works on irregular meshes, can carve).
- **Planchon, O. & Darboux, F. (2002).** A fast, simple and versatile algorithm to fill the depressions of DEMs. *CATENA*, 46(2–3), 159–176. DOI:10.1016/S0341-8162(01)00164-3. (verified — presented as fill contrast; in leadline fill by default inappropriate).
- Full context and TIN adaptation: `docs/GEOMORPHOLOGY_METHODS.md` §6 (6.2 pit/saddle criteria, 6.4 ANUDEM-style carving over TIN, 6.6 clean-room, 6.7 pitfalls).
- **needs-citation (stop-points):** specific confidence weight for synthetic thalwegs and any particular Steiner lowering heuristic — if no direct public citation found, STOP and ask (section 6.6 trip-wire), do not invent. Moretti–Orlandini 2023 trademark terms ("LANDMARK", "average rejunction length") do not use here without verifying via open-access PDF.

## Clean-room notes
- Method is public: ANUDEM descending-chain documented by author himself (Hutchinson 1989; Hutchinson, Xu & Stein 2011) AND independently in public ESRI documentation — work from THESE descriptions, not proprietary ANUDEM code. Each carving step traced to citation; step without source — STOP.
- **TIN-only maintained:** no raster/grid as primary structure; pit/saddle classification and chain tracing via faces and 1-rings of half-edge (per-face/half-edge).
- **New vertices strictly inside faces or on constrained edges** (Steiner vertices via `cdt`/`dcel` API); no constructed intersection points, no snap-rounding (v1). Carved thalweg fixed as constrained immutable break-edge so re-triangulation does not flip it (protection from Steiner explosion, section 6.7).
- **Chart's original nodes — ZERO tolerance**, do not move and reproduced exactly; only inserted thalweg vertices lowered, and only within DEPARE bracket — guarantee of non-contradiction with chart (advisory framing). Over-carving ("quarry") limited by `maxBreachDepthQ`/`maxBreachLen`; if exceeded — leave pit + low confidence, do not force.
- Exact predicates (`__int128`) inherited from `predicates`/`cdt`; this module does not duplicate or replace them with epsilon logic.

## Plan (2026-06-23, agent B — carving thalwegs)
Thalwegs extracted (028, `traceNetworkPruned`). Task — insert them in TIN as constrained break-edges and
CARVE (NOT fill — notes §6.2), without moving original nodes.
- New module `src/geomorph/carve.{h,cpp}` (stub ready). Input: TinField/Dcel + SurfacePath network (channels).
  Output: CdtInput with thalweg edges marked constrained (immutable break-edges) + carved depth.
- Carving (ANUDEM descending-chain, notes §6.2): force monotone descent along thalweg, lowering ONLY
  inserted thalweg vertices within tolerance; ORIGINAL nodes — zero tolerance (do not move, ZERO
  deviation); carved depth stays in DEPARE bracket (12 m between contours 10/15 does not leave [10,15]).
- At this stage thalweg runs OVER existing TIN edges/vertices (028 traceNetwork) — mark these edges
  constrained; do NOT insert new vertices (Steiner on thalweg) (out of scope, separate step). filling forbidden.
- Test (`tests/carve_test.cpp`, stub ready): original nodes not moved (zero deviation); depth monotonicity
  along carved thalweg; bracket holds; determinism. Gate `tools/carve_gate.cpp` (stub): depth profile
  along thalweg before/after carving. Skeptic: 2-3 vertices manually.
- Sources: Hutchinson (1989) ANUDEM; notes §6.2. Exact predicates for sign decisions; clean-room — formulas,
  not code. OK TO EDIT: src/geomorph/carve.{h,cpp}, tests/carve_test.cpp, tools/carve_gate.cpp, gates/.
  CANNOT: CMakeLists/JOURNEY/DECISIONS, core (cdt/dcel/predicates/thalweg), commit.

## Plan (2026-06-23, agent 029-step2 — Steiner carving)
Step 1 ready (carve.{h,cpp}: constrained edge marking + ANUDEM false barrier diagnostics, commit b8e22ba).
OPEN: actually ELIMINATE false barriers — insert Steiner vertices on thalweg and lower them within tolerance/
bracket (without moving original nodes). First ASSESS carve.{h,cpp}+test. Use IncrementalDelaunay::insertVertex
(cdt.h) to insert strictly inside face/on constrained edge, exact predicates. carved depth: monotone
descent, lower ONLY inserted, in DEPARE bracket, filling forbidden. Tolerance without public citation → STOP.
Test: false barrier eliminated (monotonicity after, nViolations→0), originals ZERO deviation, bracket, determinism.
Gate carve_gate before/after. OK TO EDIT: carve.{h,cpp}, carve_test, carve_gate, plot_carve.py, gates/. CANNOT: CMake/
JOURNEY/DECISIONS/core, commit. Clean-room: ANUDEM Hutchinson 1989, formulas not code.


## ✅ Completed (2026-06-23)
Commits b8e22ba(diagnostics)+f9d47d4(Steiner breach). carveThalwegsSteiner: 2 Steiner to bypass barrier, bent 1→0; 
real bottom — skip on contour crossing (honest). Originals ZERO deviation, bracket. Gate carve_analytic. Full 
elimination on dense chart — open step (bypass tracing over faces).
