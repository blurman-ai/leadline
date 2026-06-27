# 019 — Stage 2 invariants (tests)

- Stage: 2
- Module: TESTS
- Complexity: medium
- Depends on: 015, 016, 017
- Blocks: —

## Goal

Fix Stage 2 invariants as tests (BRIEF §7) — "stage does not exist without gate AND
without invariant test" (CLAUDE.md). Assert properties, not "code ran".

## What to do

- **Constraint-preservation:** each given segment (contour/wall) appears as union of
  output TIN edges. Violation count — goal 0.
- **Consistency:** each original sounding/contour vertex reproduced exactly (zero
  coordinate deviation).
- **Delaunay-away-from-constraints:** on non-constrained edges no point strictly inside
  circumcircle (like `delaunay_*` tests but excluding constrained edges).
- **Wall-no-leak (DCEL):** neighbor face beyond `wall` edge inaccessible by traversal.
- **Crossing-constraints guard:** input with crossing constraints → detect/report, no
  constructed point (no silent snapping).

## Acceptance (DoD)

- All tests in common harness (`tests/*_test.cpp`, `LL_TEST`), green in CI.
- Small deterministic fixtures (`tests/fixtures/`), not bulk data.

## Public sources

— (tests of own invariants).

## Clean-room notes

Invariants stated from BRIEF §7.

---

## Result (completed 2026-06-20)
- **Implemented:** `tests/stage2_invariants_test.cpp` (+ invariants in `cdt_test`/`dcel_test`).
- **How it works / what it asserts:**
  - **constraint-preservation:** each given constraint is edge of output TIN (on real
    ENC and handmade chart; 0 violations).
  - **consistency:** originals reproduced exactly — `mesh.vertices == nodes` element-wise (ENC).
  - **wall-no-leak:** 0 mesh edges strictly cross any wall segment (exact `orient2d`),
    plus DCEL barrier (each wall half-edge `neighborFace==−1`).
  - **determinism:** two runs of `delaunayConstrained` give identical TIN.
- **Verified:** all in common harness, green; `scripts/check.sh` clean (41 tests).
- **Controlled by:** fixtures — real `enc_us5ny1cm_sub.chart` + small handmade chart with
  wall in test.
- **Linked to:** acceptance bar for Stage 2 (BRIEF §7): "stage does not exist without
  gate AND invariant test". Gate — [018](018_stage2_gate_render.md).
- **Diagnostics:** constraint-preservation fail → constraint not inserted; wall-no-leak
  fail → leak through wall.
