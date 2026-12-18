# ROADMAP

Leadline roadmap. Describes **scope and current focus**, not checkboxes of what's done
(done — in `git` + `TIMELOG.md`). Full stage description — [BRIEF.md §6](../BRIEF.md).

---

## Current focus

**Phase: Stages 1–4 closed (Stage 4 on 2026-12-14). Stage 5 (routing demo, #173) is unblocked, not started.**
The surface work continues under BRIEF §1.1 (2026-12-14): insert one point → local re-triangulation →
local relaxation, greedily, toward correct and beautiful isobaths on real charts. The product default is
`tension` (#170/#172) until a replacement passes #161. Current state and running threads: [STATUS.md](../STATUS.md);
the one current queue: [backlog/QUEUE.md](../backlog/QUEUE.md).

**Direction (author, [DECISIONS](../DECISIONS.md) 2026-12-18).**
1. **Placement** — free points go between the chart's own data by chart-derived spacing laws (#228); a regular
   grid is not the placement model.
2. **Smoothness** — an opt-in C1 path on the existing Clough–Tocher surface, C1 inside each strip and a crease
   across source isobaths (#229).
3. **No overshoot** — governed by the normals at the source data, chosen by geomorphological rules (#227,
   registry [GEOMORPH_PRINCIPLES](GEOMORPH_PRINCIPLES.md)); solver bounds and the clamp are a safety net.
4. **Operator hygiene** — the clamped cotangent weights (#230).

[ALGO_WIKI](ALGO_WIKI.md#relaxation-normals-and-placement--state-and-literature-map-2026-12-18) maps what
relaxation is in the code today and the literature with its status here.

**Parallel tracks.** Landform classification (#219–#221, #226) supplies regime evidence for #218 and the
normal rules. Stage 5/6 (#173, #174) and the web product ([PRODUCT_ROADMAP](PRODUCT_ROADMAP.md)) wait for
the author's call.

*Why the synthetic seabed stays:* BRIEF §4 — an analytic seabed is the offline failsafe for deterministic
testing (same parameters → byte-identical result, known answer for invariants). Pipeline modules are
source-agnostic; real data is input plus held-out truth for validation, not a training sample.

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
