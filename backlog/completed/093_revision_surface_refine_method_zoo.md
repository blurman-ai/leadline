# 093 — Revision of surface/refine methods zoo: extract measured negatives and dead code

> **Closed 2026-12-18 as merged into #126: the 2026-12-03 insertion-zoo cleanup (a0cf37c) did the code part; the remaining registry of methods and verdicts is #126.**

- Stage: 4
- Module: INTERPOLATE / GEOMORPH / VALIDATE
- Complexity: medium
- Depends on: —
- Blocks: —

## Goal

Over Stage-3/4, a set of competing surface/refine methods accumulated, some measured as **honest
negatives** or **documented dead ends**. To prevent a tangle and dead code from remaining after integration of 087–091
(explicit author request: "better to rewrite to avoid tangle and dead code"), go through them,
explicitly classify **KEEP / QUARANTINE / REMOVE** and bring code into alignment. **Do not rewrite
working code**; remove/isolate knowingly dead code.

## What to do (first revision list, then targeted commits with review between)

- Inventory of candidates (by code map / DECISIONS):
  - **`refineSliversInterior`** (`sliver.cpp`) — DOCUMENTED DEAD END (edge-midpoint of interior edges:
    794→1069 slivers). → REMOVE or explicit quarantine + test "do not call in pipeline".
  - **`MlsC0` / steered anisotropic MLS** — measured as loss to P1 (030; DECISIONS 2026-06-20
    CORRECTION). 063: product default `MlsC0` — under suspicion. → decide: validation comparison or
    remove from product path.
  - **C1 alternatives Coons / Powell-Sabin / Nielson** with chosen product CT (DECISIONS 2026-06-21):
    PS — C1 not achieved (crease 8.9°). → KEEP-as-comparison vs REMOVE. Coons — 0° on convex quad,
    complementary → probably KEEP. Nielson — role duplicates Coons? check.
- For each: verdict **KEEP** (working/chosen/needed for comparison) / **QUARANTINE** (behind flag, not
  in pipeline, test "no-op in product") / **REMOVE** (dead, git history preserves).
- Do not mix with integration of 087–091; separate small commits, tests green between. "Never
  refactor during feature / without passing tests / code you don't understand" (AGENTS.md).
- What is removed/isolated and why (with link to measured negative) — in DECISIONS, to avoid revisiting.

## Gate + test

- This is not a stage feature: **gate = tests green + /view product surface BYTE-identical before/after**
  (removing dead code does not change product).
- **Invariant:** product surface unchanged (regression: same TIN/metrics); removed paths not
  called (grep/test).

## Public sources

Measured negatives already in DECISIONS/JOURNEY (030 CORRECTION; 043; 063; `refineSliversInterior` §).
Policy: AGENTS.md — "solve problem by removing code"; "commented-out/dead code is not left behind —
git history preserves it".

## Clean-room notes

Cleanup, introduces nothing. Determinism: product byte-identical.

## Do NOT

Do not touch chosen product CT + bracket-tension. Do not delete what is deliberately held as
comparison register without coordination. Do not do it in the middle of another feature.

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

VERDICT: current; inventory GREW — #117 added fresh measured negatives to classify: bake (coarse
field frozen in, loses), clamp-to-face variant, bake2 two-generation (loses at equal budget, best
C0 at 1200), adaptive-bandwidth v1 (band-width proxy, loses), all living in tools/upscale_lab.cpp;
plus AnisoParams.hScale / AnisoField.hLocal knobs (defaults preserve production byte-identically).
CHECK SOUNDING: full suite green + archcheck --duplication; the lab tool itself is KEEP (it is the check sounding for
092/091 acceptance).
