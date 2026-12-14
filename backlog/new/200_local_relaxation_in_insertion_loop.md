# 200 — Relax locally inside the insertion loop (bring the code to BRIEF §1.1)

- Stage: 4 product surface
- Module: INTERPOLATE
- Size: at most one agent-day
- Depends on: —
- Blocks: #201
- Touches: src/interpolate/insert_scheduler.*, src/interpolate/tension_surface.*, src/densify.cpp, tests/
- Filed: 2026-12-14, split from #195

## Goal
After each insertion and its local Lawson repair, relax the free heights in the touched neighbourhood; the
next candidate is chosen on the relaxed surface. No height bypasses the relaxation, and this mode has no
final global solve. Relaxation length is given in metres. Behind an opt-in flag; the product default does
not change (#161).

## Evidence
Today `buildCanonicalEntry` runs `InsertScheduler::run()` with proposal heights and then one global
`solveTensionSurface`. Consequences measured on 2026-12-14: on JP44MONC 10 m one extra insertion
(4093 → 4094) moves the reference sample (11239.92, 11741.07) from 1181.26 m to 142.87 m; the tension
length scales with the chart-wide median edge. Evidence: `scratch/inverse/audit_1214/` in the archive branch `codex/195-inverse`, commit `c927e09`.

## Промер
- Invariants: originals unchanged, bracket violations 0, isobath invariants 0/0, byte-identical repeat.
- A test shows an insertion changes heights only inside its relaxation neighbourhood.
- JP44MONC 10 m, budgets 4093–4097: distance at the reference sample above, global vs local.
- Run time on GR4APP12 and AU439145 printed.
- Gate image: global vs local around the JP44MONC site.

## Done when
Flag, tests and gate image exist; Debug ctest green. Which mode gives better isobaths is #201, not this
ticket. Stop at one agent-day.
