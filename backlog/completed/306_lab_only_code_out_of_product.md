# 306 — Lab-only code out of the product library

Module: `CMakeLists.txt`, `src/validate`, `src/interpolate/refine`. Complexity: quick_win. Dependencies: #305.

The author accepted both proposals of #305: move the code the product does not use, and make the tree build with
g++ 13, the CI compiler.

## Outcome

- Seven modules moved to `leadline_lab`. Decision, evidence and the split: `DECISIONS.md`, 2026-12-29 (#306).
- `extremum_limiter.cpp` keeps the ordered pair by value. All 295 files in `src/` and `tests/` pass
  `g++-13 -std=c++20 -fsyntax-only`.

## Findings left open

- The CI lane `Release` builds with `-Werror`, and g++ 15 reports 19 warnings in the tree, mostly
  `-Wmissing-field-initializers`. That lane is expected to fail until they are fixed.
