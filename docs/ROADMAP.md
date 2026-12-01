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

**Now (updated 2026-12-01 — #149/#150 real-ENC validation, 80× CDT speedup & text optics LANDED):**
The `#145–#148` strip densification track + `#149–#150` real-ENC hardening are **complete and merged**:
1. **#145–#148 (DONE)** — strip triptych & hidden-isobath benchmark, `strip_refine` + `strip_relax`,
   production `leadline densify` (`--strip` default, `--naive` preserved) and `/view` (`surface/strip-tin`).
2. **#149 (DONE)** — `tools/enc_to_chart.py` handles non-polygon `DEPARE`/`LNDARE`/`COALNE`/`SOUNDG`
   (all 12 Japanese & Greek Band 3/4 + Band 5 cells convert `collapsed=0`) + `GEOREF` header +
   `tools/crossband_bench` scoring coarse Band 3/4 cells against overlapping Band 5 `SOUNDG` & absent isobaths.
3. **#150 (DONE)** — fixed the P0 real-ENC regression (`JP44MONC` `427.9 → 125.7 m`, confetti `254 → 14`
   loops vs Naive `15`, `69 s → 3.5 s`):
   - **~80× CDT speedup (`src/cdt.cpp`):** 71k nodes `26.8 s → 0.33 s` via generation-stamped cavity,
     incremental `LiveMesh`, `vTri` fan-walk `findEntry`, and Morton insertion order; plus STR R-tree
     `src/geomorph/segment_index.{h,cpp}` (bit-equal to linear scan).
   - **Sounding-safe production default:** flat-ear-only densification + elastic relax beats Naive on
     5/6 Band-5 `SOUNDG` RMSE pairs, 4/6 over-depth p95 safety ratios, and pulls the absent `30 m`
     isobath **7.5–10.1% closer** to Band-5 truth; `--strip-spanning` opt-in retains `trench_80` **−38%**
     (`88.4 m`) and `curvy` bend recovery.
   - **Text-only agent optics:** `strip_lab --viewpoints K [--truth-chart ...]` prints Top-K diagnostic cards
     with 1D cross-strip profiles, sounding conflict, barrier crossings, and failure tags.
   - 394/394 unit tests + `gallery_profile_parity` green, `scripts/lint.sh` & `archcheck` clean.

**Next focus (high-leverage product work):**
1. **Per-sounding local residual / smooth surface vs ears-only on Band-5 `SOUNDG`:** ears-only is safe and
   beats Naive across 5/6 pairs, but the gain on open strips is modest (~1–3% RMSE, 8–10% on absent 30 m
   isobath) because spanning faces are skipped where soundings exist. Next leap: **local per-sounding
   correction** (smoothly anchoring the strip profile to actual `SOUNDG` points rather than vetoing whole
   strips) or **channel bed carving (`#139/#142/#143`)** wired into the strip pipeline.
2. **Stage 5 thin navigation/passability slice:** draft clearance + confidence overlay on real JP/GR ENC
   charts (using the now-fast 0.33 s CDT and Band-5 `shoal_overdepth_p95` safety metric).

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
