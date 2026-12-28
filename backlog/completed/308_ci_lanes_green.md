# 308 — CI lanes Release and cppcheck

Module: `src/geomorph`, `src/chart_curve.cpp`. Complexity: quick_win. Dependencies: #307.

The manual CI run 52354057015 on `8e0a9a70` failed in two lanes that pass with the local tool versions.

## Outcome

- `Release` (g++ 13, `-O3 -Werror`): loops over `std::pair` take references; one `vector::insert` uses the form with
  a count, because g++ 13 reports a false overflow for the other. The arrays there have equal length by contract.
- `cppcheck` 2.13: two initializations no longer repeat the same expression.
- Behaviour does not change.
- Checked before the push with g++ 13.4 (`-O3 -Werror`, labs on, all tests), with g++ 13.3 for the loop warnings, and
  with the cppcheck command of the lane.
