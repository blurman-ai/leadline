# 305 — Build and tests within five minutes

Module: `tests/`, `scripts/hooks`, `CMakeLists.txt`. Complexity: quick_win. Dependencies: none.

The author asked for build plus tests in at most five minutes, and why the build takes so long.

## Outcome

Cold build 28 s and all 1009 cases 15 s on the 20-thread box, through `scripts/hooks/pre-push`.
Decision and evidence: `DECISIONS.md`, 2026-12-29. Reproduce: remove `build/check`, run the hook commands.

## Where the build time goes

- 76 thousand lines in `src/`, 33 thousand in `tests/`, 300 build steps.
- Each file parses 40 to 130 thousand lines of standard and project headers. For a 200-line test file
  that is most of its compile time. For the largest sources, code generation is about 60 %.
- `-O1` costs the same as `-O0 -g`.

## Findings left open

- 13 % of the `leadline_product` code (197 of 1467 KB) is not linked into the product binaries. Most of it:
  `embayment.cpp` (91 KB), `strip_bench.cpp` (36 KB), `tension_recompute.cpp` (16 KB), `upscale_audit.cpp` (6 KB).
  Tests and labs use it. Proposed: move it to `leadline_lab`, or delete what no open ticket needs.
- `src/interpolate/extremum_limiter.cpp:310` does not compile with g++ 13, which the CI lanes use: `std::minmax`
  returns a pair of references that `binary_search` cannot compare. Proposed: pass `std::pair<int, int>`.
