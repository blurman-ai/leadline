# 035 — Headline figure: three routing modes over one region (raw / naive / geomorphology)

- Stage: 5
- Module: ROUTING
- Complexity: hard
- Depends on: 034
- Blocks: 037

## Goal
Assemble market headline figure: over ONE region (DEPARE 10–20 m, vessel draft 12.5 m) show three routing outcomes — (1) raw chart → conservative refusal (no route), (2) naive interpolation → route exists, but passability noisy/jagged/deceptive, (3) chart-preserving geomorphology → plausible advisory-route with explicit confidence-overlay and NO safety claim. Goal — show geomorphology "earns" passable corridor that raw rejects and naive draws deceptively.

## What to do
- `src/routing/passability.{h,cpp}`: over already-built TIN (input from stages 3/4) mark faces/vertices as passable by advisory-clearance. Input: draft `draft` (12.5), required clearance. Passability = function of depth interpolated IN FACE (per-face/barycentric, NO raster) and confidence field (section 8). API: `bool faceTraversable(FaceId, const PassabilityParams&)`, `Confidence faceConfidence(FaceId)`. No "safe" — just advisory-flag + uncertainty.
- `src/routing/route.{h,cpp}`: planner over TIN graph (DCEL half-edge): nodes — centers/vertices of passable faces, edges — adjacency via twins. Edge weight — anisotropic length by local metric M (section 7, formula `len = sqrt((v-u)ᵀ M(mid) (v-u))`), penalty for low confidence. Dijkstra over half-edge with deterministic tie-break by indices (section 7.7). API: `optional<Route> plan(StartFace, GoalFace, const RouteParams&)`; empty `optional` = refusal (raw mode).
- Three modes — same planner, different face-depth sources (no core copy-paste): `raw` (original DEPARE/contours only; face passable only if ENTIRE under-contour deeper than draft → almost always refusal), `naive` (flat/linear interpolation without geomorphology and without confidence-penalty), `geomorph` (anisotropic stage-4 interpolation + confidence field).
- Export for plotting: one JSON/CSV per mode (route polyline in chart coords + per-vertex confidence + "route/no-route" flag). Computes geometry/weights ONLY in C++; Python doesn't compute anything.
- `tools/plot_routing.py`: reads three exports, draws triple panel over one hidden-truth hillshade; confidence — by transparency/hatching (section 8.5). Disclaimer-caption "advisory, not nav depth" on geomorph panel.
- Large size → CUT into sub-tasks (minimum: passability separate, route-core separate, triple export+plotting separate), commit by one responsibility.

## Acceptance (DoD)
- Gate `gates/stage5_three_modes.png`: three panels over ONE region. Clear: raw — no line (refusal); naive — line exists, but jagged/passes over "deceptive" faces without uncertainty overlay; geomorph — smooth plausible line + visible confidence-overlay (transparency where interpolation weaker). Advisory caption on geomorph.
- Invariant-tests (`tests/routing_test.cpp`):
  - **Bracket/consistency:** passability computed by interpolation that on original constraint-nodes reproduces chart exactly (zero deviation) and doesn't push synthetic depth outside DEPARE-corridor (12 m stays in 10–15) — reuse assert from stages 3/4.
  - **Raw refusal:** on fixture where original contours give only "shallow" corridor for draft=12.5, `plan()` in raw mode returns empty `optional` (deterministic).
  - **Confidence monotonicity:** on synthetic with known gap — `faceConfidence` lower on faces farther from constraint-edges / higher curvature (section 8.2), faces on original nodes have C=1.
  - **Determinism:** one input → byte-identical route export (Dijkstra tie-break by half-edge-indices).
- (project rule: stage 5 doesn't exist without gate-picture AND invariant-test.)

## Public sources
- Graph/shortest-path and anisotropic edge metric: section 7 `docs/GEOMORPHOLOGY_METHODS.md` (§7.5) — Dijkstra over TIN graph + reduced anisotropic distance; **Boisvert & Deutsch (2011)** *Computers & Geosciences* 37(4):495–510, DOI:10.1016/j.cageo.2010.03.021 (non-Euclidean LVA distances); **Boisvert, Manchuk & Deutsch (2009)** *Math. Geosciences* 41(5):585–601, DOI:10.1007/s11004-009-9229-1; **SAS/STAT PROC KRIGE2D — Geometric Anisotropy** (reduced distance, rotation/scale matrices).
- Confidence-overlay and its drivers: section 8 `docs/GEOMORPHOLOGY_METHODS.md` (§8.5) — distance/density (Amante & Eakins 2016) and cross-validation error-distance (Etherington 2020); per-cell uncertainty language in bathymetry — **Calder & Mayer (2003), CUBE** (TPU/TVU, for measurements not interpolation — cite as language not method).
- AIS input (if used for calibration/visualization of real tracks): section 11.2 — **Marine Cadastre / NOAA OCM** (coast.noaa.gov/htdata/CMSP/AISDataHandler), CSV/GeoParquet format; "CC0" license mark NOT verbatim confirmed — don't claim (stop-flag §11/13).
- **needs-citation (STOP-POINT):** the methodology itself "least-cost vessel route planning by advisory-passability with draft/clearance over TIN" (not just generic Dijkstra) has NO verified public source in docs. Before coding passability model/clearance penalty — find and enter in `docs/GEOMORPHOLOGY_METHODS.md` cited public method (marine least-cost / cost-surface routing with under-keel clearance), or explicitly fix that only generic Dijkstra used + advisory-flag without navigation-model claim. Don't invent cost/clearance function without source.

## Clean-room notes
- TIN-only held: passability and route computed OVER TIN (per-face depth interpolation, half-edge traversal), no raster as primary structure; truth hillshade — only gate background, not input.
- New vertices (if planner constructs points on corridor edges) — strictly on CONSTRAINED edges / inside faces; no edge-intersection points constructed (v1). Anisotropic metric — for edge WEIGHTS, not predicates: `orient2d`/`inCircle` remain exactly integer (§7.7).
- Methods public: Dijkstra, geometric/LVA-anisotropy, confidence-drivers — academic classics with DOI (§7.5, §8.5). Take steering-cores from IEEE TIP 2007 / dissertations, NOT patented Milanfar/Takeda implementations (§7.6) — no code copying.
- Framing: geomorph panel carries disclaimer "advisory reconstruction, not authoritative nav depth"; no conclusion claims passage safety. Specific passability cost-function without public source → STOP (see needs-citation above); method — only from public source (CLAUDE.md §1).
