# 037 — Stage 5 gate: three-mode advisory-panel (raw / naive / geomorphology), visible uncertainty

> **Closed 2026-12-21 as merged into #242 (Stage-5 three-mode gate figure & CLI determinism/monotonicity checks; UKC/routing citations resolved in DECISIONS 2026-06-27).**

- Stage: 5
- Module: GATES
- Complexity: medium — three-mode panel assembly + passability/uncertainty checks; re-estimated 2026-12-08 as the #173 gate, not separate surface work
- Depends on: 035, 036
- Blocks: Stage 6

## Goal
Assemble Stage-5 gate-picture: same region in three modes side-by-side — `raw` (original chart only: soundings/contours/walls), `naive` (Stage-3 linear interpolation/contouring over TIN, no geomorphology) and `geomorphology-advisory` (Stage-4 relief + traces/passability Stage 5). In mode 3, confidence field MUST be VISIBLE (transparency/hatching where interpolation least reliable), and loud caveat "advisory, not for navigation" in figure. Gate makes difference "raw → naive → geomorphology" clear and fixes that uncertainty not lost by end.

## What to do
- Export from C++ (nothing computed in Python). Via existing Stage-5 export layer (`src/routing/*` + general TIN/field writer) dump for ONE region three coordinated sets:
  - `raw`: original nodes/constrained edges (DCEL constraints) — soundings, contours, walls;
  - `naive`: TIN triangles + per-face/per-vertex z from Stage-3 interpolation + isobaths face-marching contouring (no geomorph-layers);
  - `geomorphology-advisory`: same isobaths + Stage-4 geomorphology + traces/passability and **per-vertex `confidence` C(v)∈(0,1]** (section 8 of docs).
- Export format — deterministic (fixed DCEL traversal order, no wall-clock/unseeded randomness), same bbox/affine for all three modes (else panels incompatible). If writer for confidence/passability doesn't exist — this is sub-task for 035/036, here just consume ready fields, don't add geometry.
- Plotter `tools/gate_stage5.py` (only read exports + rendering, no geometry/gradients/contouring in Python):
  - three subplots in row with common axes and common depth color scale;
  - mode 3 renders confidence as alpha and/or hatching (low C → more transparent/denser hatching), confidence scale legend;
  - traces/passability overlay in mode 3;
  - bold caveat-banner in figure: advisory reconstruction, no authoritative depths, not for navigation (AGENTS.md §5 / docs 1.x advisory-framing).
- Save picture to `gates/stage5_*.png` (name per convention gates/), reference from task at completion.
- Invariant-test (C++, `tests/*_test.cpp`, harness `tests/test_harness.h`, `LL_TEST(...)`):
  - **Passability monotone in depth:** at fixed draft/clearance, passability function nondecreasing in depth — if depth in cell/edge increases (gets deeper), passable-status cannot flip from "passable" to "impassable". Scan thresholds and check absence of non-monotone transitions; violation counter, target 0.
  - **Confidence not lost:** in `geomorphology-advisory` each node/face carries C(v); at original constraint-nodes C=1 (section 8: d=0 ⇒ C=1), and no exported vertex has "empty"/NaN confidence.
  - **Panel consistency (determinism):** re-export of same region byte-identical; bbox/affine of three modes match.

## Acceptance (DoD)
- On gate VISIBLE: (1) three panels of one region; (2) visual growth of detail raw → naive → geomorphology; (3) in mode 3 uncertainty shown by transparency/hatching (low C clearly distinct from high); (4) explicit caveat-banner "advisory / not for navigation" in figure.
- Invariant-tests green: passability monotone in depth (0 violations); confidence present at all vertices, C=1 at original constraint-nodes; re-export byte-identical, panels align by bbox.
- Project rule: stage doesn't exist without gate-picture AND invariant-test — both points above met.

## Public sources
- Advisory-framing and mandatory visible uncertainty — internal project spec: `BRIEF.md` §0.5 and AGENTS.md §5; docs §1 (Introduction, advisory-reconstruction, confidence field shown by transparency/hatching).
- Confidence field we visualize (drivers and formulas): `docs/GEOMORPHOLOGY_METHODS.md` §8 — Etherington, T.R. (2020), *PeerJ Computer Science* 6:e282, DOI:10.7717/peerj-cs.282 (open access); Amante, C.J. & Eakins, B.W. (2016), *J. Coastal Research* 76(sp1):123–133, DOI:10.2112/SI76-011; Yamamoto, J.K. (2000), *Math. Geology* 32(4):489–509, DOI:10.1023/A:1007577916868. Per-cell uncertainty as domain-language (NOT method to copy): Calder, B.R. & Mayer, L.A. (2003), *G-Cubed* 4(6):1048, DOI:10.1029/2002GC000486.
- Contouring/interpolation for naive/geomorphology panels — `docs/GEOMORPHOLOGY_METHODS.md` §10 (per-face slicing + face-marching: Peucker et al. 1978; van Kreveld 1997; de Berg et al. 2008) and §9 (Stage-3 barycentric).
- **needs-citation (stop-point):** specific passability function by depth (draft/under-keel clearance → passable/not) and its monotonicity — in docs NO separate public method for Stage-5 traces/passability (docs §11.2 covers only AIS-data sources, not passability algorithm). Monotonicity here — this is engineering invariant of gate (deeper ⇒ at least as passable), not reproduction of published algorithm; fix specific passability/clearance formula within Stage-5 tasks (035/036) and if needed back with source BEFORE implementation, don't invent method.

## Clean-room notes
- Method public: gate — reading already-computed C++ fields and rendering them; no new geometry. Uncertainty visualization and advisory-framing dictated by public project spec (BRIEF/CLAUDE), confidence — by public sources §8.
- TIN-only held: panels built from TIN exports (nodes/faces/constrained edges, per-face/per-vertex z and C), no raster as primary structure; Python only reads and draws, doesn't compute geometry/gradients/contours.
- No new vertices created by this task at all (pure gate over ready data); invariant "new vertices strictly inside faces / on constrained edges" ensured by upper stages, here only visualized.
- Passability/traces — no transfer of non-public know-how: specific passability function marked needs-citation as stop-point; implemented and justified in Stage-5 tasks, not here.
