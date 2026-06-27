# 014 — Linters, checkers, and CI (after archcheck)

- Stage: 0 (foundation)
- Module: BUILD / CI
- Complexity: medium
- Depends on: 002
- Blocks: —

## Goal

Set up same quality checks as archcheck: format, static analysis, complexity thresholds,
and CI on GitHub Actions — so each commit passes a single gate.

## What to do

- `.clang-format` (LLVM + Allman, 120 columns, Regroup include).
- `.clang-tidy` (bugprone/performance/modernize/cppcoreguidelines/readability, noisy disabled).
- `scripts/check.sh` — local gate: format + cppcheck + lizard + build + ctest (clang-tidy warning-only).
- `.github/workflows/ci.yml` — three jobs: format-check; build-matrix (gcc-13, clang-18, clang-18-libc++); static-analysis (cppcheck + lizard gate, clang-tidy warning-only artifact).

---

## Result (completed 2026-06-19)
- **Implemented:** `.clang-format`, `.clang-tidy`, `scripts/check.sh`, `.github/workflows/ci.yml`.
- **How it works:** `./scripts/check.sh` mirrors CI; lizard thresholds CCN≤15 / NLOC≤30 / args≤5 on `src/`; tests excluded from complexity budget.
- **Verified locally:** all gates green — format OK, cppcheck OK, lizard OK, build OK, ctest 1/1, clang-tidy clean (after `modernize-use-auto` fix in quantizer).
- **Differences from archcheck:** paths `src tests` (no `include/`); no FetchContent cache (own test harness); removed dogfood job (no arch-checker); binary `leadline`.
- **Diagnostics:** CI builds on gcc-13/clang-18 (portability), locally Astra g++ 8.3; clang-format version mismatch may complain — pin 18.x in CI and locally.
- **Links:** thresholds — CLAUDE.md §Code quality; `/commit` calls same checks (if `.clang-format`/`CMakeLists.txt` present).
