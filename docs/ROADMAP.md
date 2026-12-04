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

**Now (updated 2026-12-03 — greedy edge-split closed negative; insertion height source is the frontier):**
Across **15 overlapping Band 3/4 → Band 5 ENC pairs across 5 regions** (JP, GR, NO, AU, US; 24 cells,
`collapsed=0`, full report in [backlog/glm/enc_breakthrough/REPORT.md](../backlog/glm/enc_breakthrough/REPORT.md)):
1. **Information ceiling proven:** the −1..−3% Band-5 `SOUNDG` RMSE ceiling is a chart-vs-chart data
   discrepancy floor (JP deep west passage absent from Band 3; NO un-sounded fjord shelves >2 km from
   any coarse sounding). Near coarse data (`0–100 m`), all methods converge.
2. **Wider-corpus regressions found & contained:** the `#150` ears-only default regressed US estuaries
   (`US5BALAF +77%`, `BALAE +13.3%`, `BALAD +6.3%`) and `NO5D1211 (+8.4%)`. New opt-in modules landed:
   - `flatEarsShallowOnly` (`--strip-ears-shallow`) eliminates all US estuary over-depth regressions
     (`BALAD 0.994`, `BALAE 0.999`, `BALAF 1.022`) and gives the first win on `JP54NC8H` (`0.992`).
   - `depare_index.{h,cpp}` (`--depare-clamp`) taps the chart's own `DEPARE` depth areas (quantified
     −5.1..−6.6% JP/AU potential; record `7.385 m` on `GR5QQK08`); `sounding_field.{h,cpp}` (Wendland
     residual field) & `XB strata` diagnostics added. 398/398 unit tests, `lint.sh` & `archcheck` clean.
3. **Insertion core status (Stage 5 deferred):** greedy edge-split (#152) is closed as a measured
   negative — invariant-clean and energy-reducing, but 15-pair Band-5 RMSE geomean **1.0010** rather
   than `< 1.0` (worst cell **1.0096**). Naive P1 remains the default. The open frontier is the
   inserted-height source (chart morphology / channel evidence), not another edge-queue or elastic
   smoothing ablation. Ceiling-only DEPARE and channel-aware insertion remain follow-ups only after a
   height-source mechanism shows a corpus-positive measurement. The prerequisite landed with #153
   (2026-12-03/04): one canonical insertion scheduler with living candidates on the current TIN
   (`LiveCdt` + `InsertScheduler`), exact invalidation and regeneration, a measured common metric
   (isobath-error area removed), falsification tests and real-chart gates. Its corpus measurement MET
   the #152 promotion rule (geomean **0.9945** of naive, worst 1.0060, no cell above +2%), so
   `leadline densify` now builds the canonical surface by default — the product finally inserts points
   out of the box. Honest size: ≈ 0.3% of the win is the scheduler's own (the rest is the Lawson-flip
   effect of any insertion), uneven across regions. The next step is a stronger inserted-height source
   (chart morphology / channel evidence) measured on this scheduler, not more queue work.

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
