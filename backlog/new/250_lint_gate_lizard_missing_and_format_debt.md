# 250 — Lint gate passes without lizard, and one file breaks the tree-wide format check

- Stage: engineering hygiene
- Module: `scripts/lint.sh`, `tests/sliver_test.cpp`
- Depends on: —
- Complexity: quick_win
- Touches: `scripts/lint.sh`, `tests/sliver_test.cpp`, `docs/ENGINEERING.md` (if the tool requirement is written down there)

## Why

`scripts/check.sh` is the delivery gate (AGENTS.md, ENGINEERING.md), but its lint stage does not say
what it checked. Found in the 2026-12-21 review of that day's commits:

1. **lizard is not installed on Legion, and the gate reports OK anyway.** `scripts/lint.sh` runs
   `lizard … 2>&1` and only greps for `warning:`/`!!!`; on this host it prints
   `scripts/lint.sh: line 64: lizard: command not found` and then `lizard: OK`. The CCN ≤ 15 /
   nloc ≤ 30 / args ≤ 5 rule has therefore not been checked here, in pre-commit or in `check.sh`.
2. **The tree-wide format check is red on one file.** `scripts/lint.sh` (no args) fails on
   `tests/sliver_test.cpp:343-345` (trailing comments aligned against clang-format; last change
   `514f3c1`, 2026-12-14). Every `check.sh` run is red for a reason unrelated to the change being checked.

## Work

1. `lint.sh`: a missing `lizard` (or `clang-format`, `cppcheck`) is a FAIL with an install hint,
   not a pass. Same for any other tool the script calls.
2. Install lizard on Legion (`pipx install lizard` or the project's chosen route) and run
   `scripts/lint.sh` over the whole tree once. Record how many functions exceed the thresholds; if
   there are many, fix the ones in files touched since the rule was set and list the rest here
   rather than silently baselining them.
3. Reformat `tests/sliver_test.cpp:343-345` (`clang-format -i --lines=343:345`).

## Definition of Done

- [ ] With `lizard` absent from `PATH`, `scripts/lint.sh src/point.h` fails and names the missing tool.
- [ ] `scripts/lint.sh` over the whole tree: format and cppcheck green; the lizard result is recorded here.
- [ ] `scripts/check.sh` no longer fails on the lint stage for reasons outside the change under review.
