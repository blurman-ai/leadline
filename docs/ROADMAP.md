# ROADMAP

Leadline roadmap. Describes **scope and current focus**, not checkboxes of what's done
(done — in `git` + `TIMELOG.md`). Full stage description — [BRIEF.md §6](../BRIEF.md).

---

## Current focus

**Phase: Stage 5 — routing demo. Stage 4 (advisory surface + morphology) closed 2026-12-14.**
Stages 1–4 closed. Main pivot: P1 on constrained Delaunay TIN proved strong baseline; attempts to
smooth/approximate it don't give guaranteed RMSE win. So v1-positioning:
**chart-preserving advisory layer** for simulation/appraisal, with C1/display surface, confidence and honest
validation. RMSE table remains, but is not promise of victory over P1.

**Product path v1:** sparse chart → CDT/DCEL/walls → P1 baseline → one registry-selected product
surface (`canonical` is the frozen default; `tension` is an opt-in candidate) → confidence →
probe/viewer gate → held-out validation. This path should be simple, understandable and unmixed with
lab hypotheses.

**Experiment path:** DDT, sliver/off-center refinement, MLS/TangentBlend, skeleton/thalweg, Hormann,
error-driven placement and feature-labeling — separate hypotheses. They pass through testing + visual
gate + kill-criterion before becoming part of product path.

**Now (2026-12-18 — direction after the author decisions of 2026-12-18; supersedes the 2026-12-14 queue
below).** The product default is `tension` (#170/#172); the text further down still calls it `canonical`
and is out of date. Direction ([DECISIONS 2026-12-18](../DECISIONS.md)): free points go between the chart's
own data by chart-derived spacing laws (#228), not on a regular grid; a smooth C1 path with a crease at
source isobaths is an opt-in prototype (#229); overshoot is governed by the normals at the source data,
chosen by geomorphological rules (#227); solver bounds and the clamp are a safety net.
[ALGO_WIKI](ALGO_WIKI.md#relaxation-normals-and-placement--state-and-literature-map-2026-12-18) maps the code
and the literature.

Running threads — do not touch their files:
- **#227** geomorphological normal rules — GLM idle run, worktree `.worktrees/glm-227`, branch `glm/227-normals`.
- **#226** landform classifier — Devin session (`/home/localadm/flash-prompt-test`, region battery tools).

**Next task — bring the backlog and the status documents in line with the current model.** Docs only, no
`src/`; one worktree, markdown commits to `master`. Scope:
1. Read every ticket in `backlog/new/` and `backlog/wip/` against BRIEF §1.1 (2026-12-14) and DECISIONS
   2026-12-18 and give each one verdict with a one-line reason: keep as is, rewrite, merge into #227–#230,
   park in `future/`, or close as superseded (move to `completed/` with the reason). Leave #217–#227 alone
   (running threads). Stale `wip/` (#191 and #194, untouched since 2026-12-09) gets a verdict too.
2. Collapse the dated queue documents in `backlog/` (`LAUNCH_2026-12-08.md`, `LAUNCH_2026-12-14.md`,
   `HANDOFF_DISPATCHER_2026-12-15.md`, `EXECUTION_QUEUE.md`, `backlog_review.md`) into one current queue;
   archive the rest with a pointer, delete nothing silently.
3. Rewrite `STATUS.md` (last full refresh 2026-12-09) and the stage picture of this ROADMAP to the current
   state: default, direction, open tickets grouped by direction, running threads.
4. List, without removing, the stale worktrees and bb threads (`bb/216`, `bb/219`, `bb/220`, `bb/221`,
   `.worktrees/225-chart-signal`) with their last commit and whether the work reached `master`, for the
   author to decide.
5. Run `scripts/doc_staleness.sh` before and after; the result is the check.

**Now (2026-12-14 — post-#195 queue):** the runnable tickets and their dependencies are in
[backlog/LAUNCH_2026-12-14.md](../backlog/LAUNCH_2026-12-14.md): #196, #199 and #200 run in parallel;
#201 follows them; #170 and #172 are author decisions. The 2026-12-08 text below describes the stage,
not the current queue.

**Stage picture (updated 2026-12-08 — frozen default, tension candidate, parallel wave execution):**
1. **Surface governance (#161):** `leadline densify` reaches `naive`, `canonical`, `strip`, and
   `tension` through one registry. The product default is `canonical` and is frozen until `#170`; it
   may change only with a hold-out gate report plus a dated DECISIONS entry. The earlier `#154`
   re-score showed the canonical scheduler adds no measurable shape over the insertion/flip control
   (`sched/coarseonly = 1.0006`), so "default" is a governance state, not a claim that the core is solved.
2. **Leading candidate (#158–#160):** `tension_surface` is a dense-TIN tensioned biharmonic surface.
   `#159` promotes the geomorphological quartet P1/P2/P10/P3/P8 inside that surface, keeps bank/thalweg
   and fluvial hooks opt-in, and rejects P11/P12. It smooths isobaths everywhere and improves important
   chart/corpus cells, but accuracy is chart-dependent; it is **not** the product default before the
   `#167` corpus split and the `#170` two-axis gate. `#160` makes it interactive in the viewer.
3. **Insertion morphology frontier:** `#156` lines-first construction closed as an honest negative.
   Sounding fusion improves the pure morph backbone but loses decisively to the naive surface control
   and fragments the line work; the next research unit is support-gated fallback plus component-aware
   construction. The broader open frontier remains the inserted-height source (chart morphology /
   channel evidence), not more queue machinery.
4. **Corpus baseline:** across 15 overlapping Band 3/4 → Band 5 ENC pairs in five regions, the
   −1..−3% Band-5 `SOUNDG` RMSE ceiling is a chart-vs-chart information floor; near coarse data all
   methods converge. Stage 4 closed on 2026-12-14 (#172 accepted on the validator record), so Stage 5 is
   unblocked; the surface/confidence follow-ups are #212/#208, chart-ingest #209, dead knobs #210, viewer
   default #211.
5. **Execution:** tickets `#161`–`#187` run in dependency waves under
   [backlog/LAUNCH_2026-12-08.md](../backlog/LAUNCH_2026-12-08.md); milestone order and the external-user
   web-product decision are in [docs/PRODUCT_ROADMAP.md](PRODUCT_ROADMAP.md).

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
"hydrographer's look" (BRIEF §8.3). Snap-rounding is deferred with the overlay/arrangement
work; the unamended-BRIEF reconciliation of 2026-12-09 means v2-relax is not a general
silent-resample or original-moving policy.

---

## Document contract

ROADMAP = scope + current focus. Concrete done items — `git`/`TIMELOG.md`.
Snapshot "where we are now" — [STATUS.md](../STATUS.md). Task queue — [backlog/](../backlog/).
Divergence between this file and reality is caught by `/status-review` and warned about in CI by
`scripts/doc_staleness.sh` when the file lags the newest `src/` commit by more than seven days.
