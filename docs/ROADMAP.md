# ROADMAP

Leadline roadmap. Describes **scope and current focus**, not checkboxes of what's done
(done — in `git` + `TIMELOG.md`). Full stage description — [BRIEF.md §6](../BRIEF.md).

---

## Current focus

**Phase: Stage 4 — advisory surface + morphology, not “geomorph beats P1”.**
Stages 1–3 closed. Main pivot: P1 on constrained Delaunay TIN proved strong baseline; attempts to
smooth/approximate it don't give guaranteed RMSE win. So v1-positioning:
**chart-preserving advisory layer** for simulation/appraisal, with C1/display surface, confidence and honest
validation. RMSE table remains, but is not promise of victory over P1.

**Product path v1:** sparse chart → CDT/DCEL/walls → P1 baseline → C1/display surface (currently
Clough-Tocher + tension) → confidence → probe/viewer gate → held-out validation. This path should be
simple, understandable and unmixed with lab hypotheses.

**Experiment path:** DDT, sliver/off-center refinement, MLS/TangentBlend, skeleton/thalweg, Hormann,
error-driven placement and feature-labeling — separate hypotheses. They pass through testing + visual
gate + kill-criterion before becoming part of product path.

**Now (updated 2026-11-30 — Strip-Based TIN Densification track, see [STRIP_DENSIFY_PLAN.md](STRIP_DENSIFY_PLAN.md)):**
single-point estimator tuning hit a measured ceiling (−1.25% on `geo_scoreboard`, #131/#132), and
channel-specific work was a special case while general curved-slope densification remained stuck on
`refine.cpp`'s planar `centroid + baryDepth`. Meanwhile real-ENC ingest is **one-to-one** — native S-57
integers, injective, collapsed=0/602, per-axis Quantizer (#129/#133/#135).
Active front is now the **4-step general strip densification sequence (#145 → #146 → #147 → #148)**:
1. **#145** — strip triptych inspector (plan + cross-strip & along-strip sections) and hidden-isobath
   contour-recovery benchmark (curved synthetic slope + real-chart level hold-out).
2. **#146** — strip-aware TIN vertex insertion on curved slopes (breaking flat contour-bend ears and
   spanning faces with strip distance-profile depths).
3. **#147** — vertex provenance (`Original` vs `Inserted`), coastline/wall barrier, and bounded "elastic"
   relaxation reconciling strip profiles with interior `SOUNDG` soundings.
4. **#148** — wiring the strip-densified TIN into production `leadline densify` and `/view` (closing the
   063/085 lab-to-product gap).
Channel-specific tasks (#139/#142/#143 L2) and projection decision (#134) remain queued behind general
slope densification. Product-closure owed: 085 (probe/viewer gate), 083 (thalweg). 094 closed (3621a78).

Recently landed (06-26/27): the **gallery viewer + 2-click cross-section** gate (#106) and the
**sparse/sounding-only input** path (#103 — reconstruct isobaths from DEPARE depth-areas, sounding-density
feature support, honest census, coastline→zero-datum #107). Channels are now built from coherent
connected components, not scattered per-face curvature (dd41b3b). The repo is now English-only (#109).

*Why this path:* BRIEF §4 — analytic seabed is offline failsafe for deterministic testing
(same parameters → byte-identical result, known answer for invariants) when download domain unavailable in build-env.
Pipeline modules are **source-agnostic** — real data passes through same modules, only source changes.
This is not “learning”: leadline is deterministic, real data is input + held-out truth for validation,
not training sample.

---

## Stages (scope)

Each stage closes **only** with its gate image in `gates/` (CLAUDE.md).

- **Stage 1 — Ingest + sparse-source (one chart, no intersections).** ← M1.
  From dense truth build sparse input on integer grid. *Gate:* input over
  hillshade of truth.
- **Stage 2 — CDT + break-edges + walls.** Unlocked by exact predicate module (004).
  *Gate:* raw TIN, walls highlighted, nothing "flows" through wall.
- **Stage 3 — Basic interpolation + contouring ("naive" baseline).** *Gate:* before/after —
  sparse input vs naive densified isobaths next to truth (terraces/artifacts visible).
- **Stage 4 — Advisory surface + morphology over TIN.** C1/display surface, confidence,
  feature/morphology layers, honest validation. *Gate:* viewer/probe + truth/naive/advisory/confidence;
  don't promise automatic RMSE-win over P1.
- **Stage 5 — Routing-demo (three modes).** raw / naive / advisory-confidence on one
  10–20 area, draft 12.5, with visible uncertainty. *Gate:* three-mode panel.
- **Stage 6 — Validation + article assets.** RMSE/mean-abs/max vs truth; metrics table;
  per-stage log of time/iterations.

## Out of scope v1 (designed-around, don't start)

Multi-chart overlay/clipping; ECDIS/S-102 authoritative navigation; production
"hydrographer's look" (BRIEF §8.3). Snap≤1 cell already allowed only as explicit
v2-relax for separate refinement tasks, not as general silent-resample policy.

---

## Document contract

ROADMAP = scope + current focus. Concrete done items — `git`/`TIMELOG.md`.
Snapshot "where we are now" — [STATUS.md](../STATUS.md). Task queue — [backlog/](../backlog/).
Divergence between this file and reality caught by `/status-review`.
