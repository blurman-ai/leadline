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

**Now (updated 2026-12-01 — Strip-Based TIN Densification #145–#148 LANDED; next: real Band 3/4 vs Band 5 ENC validation):**
The 4-step general strip densification track ([STRIP_DENSIFY_PLAN.md](STRIP_DENSIFY_PLAN.md)) is **complete and wired into production** (`56a7f9e`, `853f77a`, `8d78542`):
1. **#145 (DONE)** — world-metre strip triptych inspector (`strip_lab`, Plan + Cross-Strip + Along-Strip) and
   hidden-isobath contour-recovery benchmark + multi-surface `Section L` in `/view`.
2. **#146 (DONE)** — `strip_refine.{h,cpp}`: inserts free integer-grid Steiner vertices into flat bend ears
   and wide spanning faces with Hormann strip-profile depths (auto-C1 on interior multi-rung strips where both
   outer rungs exist; linear on boundary/2-rung strips). Measured on real 7-level EMODnet terrain (`trench_80`,
   220 m held out): **`recon mean 146.2 m → 94.7 m` (−35.2%)**, `ref mean 160.4 m → 102.9 m` (−35.8%),
   flat faces `472 → 20`, `bracket_violations = 0`, `originals-exact = 0`.
3. **#147 (DONE)** — `strip_relax.{h,cpp}`: `Original` vs `Inserted` vertex provenance, coastline (`z < 0`)
   and wall barriers, and deterministic Jacobi relaxation around `Cartographic` soundings (ignoring
   `NeatlineSupport` scaffolding, #095) with adaptive sounding-spacing reach.
4. **#148 (DONE)** — wired into `leadline densify` (default `--strip`, preserving `--naive` for Stage-3
   comparison) and `/view` (`surface/strip-tin` + `map/strip-mid-isobaths`), with `emitExtremaSoundings`
   guarded by provenance. 390/390 unit tests + `gallery_profile_parity` green, 0 `archcheck` strip clones.

**Next focus (real-world validation & product convergence):**
1. **Cross-band real ENC validation (Band 3/4 → Band 5 truth):** select characteristic Usage Band 3/4
   coastal/approach cells where Usage Band 5 harbour charts exist underneath (e.g. Japan & Greece: complex
   coastlines, narrow straits, islands, steep shelves) — run `leadline densify` on the coarse Band 3/4 cell
   and compare against the hydrographer's Band 5 contours/soundings in `strip_lab` and `/view`.
2. **Strip-side correspondence on sharp bends & bifurcations:** replace `nearestPointOnLines` where Band 3/4
   vs Band 5 exposes cross-flank jumps on tight headlands, horseshoe bays, or contour forks.
3. **Channels + Stage 5 navigation slice:** connect the validated cross-profile channel recognizer
   (#142/#143) + bed carving (#139) into the strip pipeline, then move to the thin Stage 5 routing/passability
   demo (draft + confidence overlay) once real ENC visual gates pass in `/view`.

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
