# 004 — Exact predicates orient2d / incircle + exactness tests

- Stage: 0 (foundation, technical bedrock — BRIEF §9 "First action")
- Module: PREDICATES
- Complexity: hard
- Depends on: 003
- Blocks: Stage 2 (CDT). Not critical path for Stage 1 gate, but §9 requires it first.

## Goal

Provide mathematically exact sign of `orient2d` and `incircle` on integer coordinates —
bedrock of CDT correctness. No double/epsilon (BRIEF §2).

## What to do

- `orient2d` via determinant sign in `__int128` (integer coordinates).
- `incircle` — exact sign; if range demands — big-int (boost::multiprecision,
  record in THIRD_PARTY) or Shewchuk `predicates.c` (public domain).
- Fix "__int128 vs Shewchuk vs big-int" decision in DECISIONS.md with source.

## Acceptance (DoD)

- Unit tests on near-collinear / long edges where `double` **flips sign** —
  exact predicate gives correct sign. Include pairs that break naive double (as in
  Kettner et al.).
- All tests green; no epsilon branches.

## Public sources

Shewchuk 1997 *Adaptive Precision Floating-Point Arithmetic and Fast Robust Geometric
Predicates*; Kettner et al. *Classroom Examples of Robustness Problems in Geometric
Computations*. (BRIEF §2–§3.)

## Clean-room notes

Exact predicates — public/standard, legally clean and technically superior to naive
double approach. If no public path found for incircle at needed range — STOP.

---

## Result (completed 2026-06-19)
- **Implemented:** src/predicates.{h,cpp} — `orient2d`, `inCircle` in `__int128`.
- **How it works:** integer determinant sign; exact for `|coord| <= kGridMax`.
- **Verified:** tests/predicates_test.cpp (6 tests), key: `orient2d_exact_where_double_loses_sign` (naive double→0.0, exact→+1) and `incircle_large_scale_is_exact` (k=2^29: on/in/out by 1 unit where double cannot represent k²=2⁵⁸).
- **Diagnostics:** at `|coord| > kGridMax` overflow possible → assert in `Quantizer` catches on input; future — big-int (boost::multiprecision).
