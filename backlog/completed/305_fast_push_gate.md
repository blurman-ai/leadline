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

## Findings

Both were closed by #306. The list of unused files here first named `tension_recompute.cpp` by mistake: the
measurement left out `leadline_service_worker`, which uses it.
