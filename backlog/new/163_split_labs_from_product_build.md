# 163 — Split the lab zoo from the product build; CLI subcommand registry instead of a 1.4k-line main.cpp

- Stage: 0
- Module: BUILD / TOOLS
- Complexity: medium — CMakeLists.txt (64 add_executable), tools/*.cpp (≈20k lines C++), src/main.cpp (1431 lines, 13 cmd* functions incl. demos)
- Depends on: #161, #162, #169
- Blocks: #174
- Wave: 3 (start when every "Depends on" ticket is merged)
- Touches: CMakeLists.txt, src/main.cpp → src/cli/ (new), tools/_archive/ (only labs listed in the ticket)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
A default build compiles the library, the `leadline` CLI and the tests only; labs are opt-in; dead labs from closed tickets are archived; `main.cpp` becomes a thin dispatcher over `src/cli/*.cpp`.

## Why (evidence)
60 of the 64 executables are labs/gates; `tools/` holds ≈20k lines of C++ next to 30.6k in `src/`. A clean Release build on 2 cores takes several minutes and the CI matrix builds all of it three times. Closed negatives (#152 greedy, sliver_* series, case1_*) still compile. `main.cpp` mixes product commands with `insert-demo`, `steps-demo`, viewer exports.

## Scope
- `option(LEADLINE_BUILD_LABS OFF)` guarding every lab target; CI turns it ON in one job only (coordinate with the #169 Release job).
- Do NOT move live lab sources (other tickets edit them in parallel). Only archive labs of closed negative tickets (#152 greedy, sliver_*, case1_* — re-check each against completed/) → `tools/_archive/` (not built) with a README index.
- `src/cli/` one file per command + a registration table; demos move to a `leadline-lab` binary.
- `leadline --version` prints `git describe` instead of `0.0.0 (scaffold)`.

## Definition of Done
- [ ] Default configure+build time measured before/after in the PR (target: ≥3× faster).
- [ ] All gate commands documented in docs still run (smoke script).
- [ ] archcheck duplication baseline does not grow.

## Rules
Work in branch `t/163-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
