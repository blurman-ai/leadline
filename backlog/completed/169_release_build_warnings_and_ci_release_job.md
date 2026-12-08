# 169 — GCC-13 Release warnings and a Release job in CI

- Stage: 0
- Module: BUILD
- Complexity: quick_win — src/validate/geometry_profile.cpp:148, src/geomorph/carve.cpp:36, .github/workflows/ci.yml
- Depends on: —
- Blocks: #163
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: src/validate/geometry_profile.cpp, src/geomorph/carve.cpp, .github/workflows/ci.yml
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)
- Start date: 2026-12-08
- Completed: 2026-12-08

## Goal
Release builds are warning-free and CI builds Release at least once, since benches and the viewer worker run Release.

## Why (evidence)
A clean Release build with g++ 13.3 (2026-12-08) emits two `-Warray-bounds` warnings from vector copies in `detrendProfile` (geometry_profile.cpp:148) and `orientDescending` (carve.cpp:36). CI only builds Debug, so Release-only diagnostics and optimiser-dependent behaviour are never seen, while every corpus number in STATUS comes from Release.

## Scope
- Inspect both sites (likely GCC false positives on small vectors; fix or locally suppress with a comment).
- Add a gcc-13 Release + ctest job (labs off, see #163).

## Definition of Done
- [x] Release build has 0 warnings; CI Release job green.

## Rules
Work in branch `t/169-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.

## Result

Both warning sites were fixed in code, without diagnostic suppressions. A new `release-build` CI job builds and tests Release with GCC 13. No visual gate: build-only ticket. Tests are `leadline_tests` (including `profile_detrend_*` and `carve_*`) plus `gallery_profile_parity`.

## How it works

- `detrendProfile` no longer returns a `std::vector` copy from its degenerate branches. Zero trend coefficients are the degenerate case, and the single output loop writes every element explicitly; when no trend can be fitted the elementwise result is the same profile.
- `orientDescending` computes the orientation decision once, then writes the output vector elementwise forward or backward. This preserves the source→outlet tie-break and avoids the vector copy constructor / reverse-range copy that GCC 13 misanalysed.
- `.github/workflows/ci.yml` job `release-build` configures `CMAKE_BUILD_TYPE=Release` with `-DCMAKE_CXX_FLAGS=-Werror` on Ubuntu 24.04 + GCC 13, builds only `leadline`, `leadline_tests`, and the Release viewer worker `tension_viewer_recompute` (labs off until #163 introduces the real labs switch), runs `ctest --output-on-failure`, and smoke-runs `leadline --version`.

## What controls it

- `-Werror` is scoped to the Release CI configure step; local Debug/Release builds keep the existing non-fatal warning behavior.
- The product-target list is in the `Build product targets (labs off)` step. #163 should replace this explicit list with the planned `LEADLINE_BUILD_LABS=OFF` build split.
- The warning-free invariant is enforced only in the GCC-13 Release job; the existing Debug matrix remains the portability matrix.

## What it connects to

- `src/validate/geometry_profile.cpp` feeds profile classification used by the geometry-inspection harness.
- `src/geomorph/carve.cpp` feeds thalweg carving diagnostics and Steiner breach-around tests.
- `tension_viewer_recompute` is the persistent Release worker behind the interactive viewer recompute endpoint.
- #163 depends on this job and should coordinate the future lab/product target split with it.

## Diagnostics

A recurring GCC vector-copy false positive looks like `bits/stl_algobase.h ... __builtin_memmove ... -Warray-bounds` with an inline chain ending at a `return inputVector` or vector copy constructor. Reproduce the CI job locally with GCC 13:

```sh
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS=-Werror
cmake --build build/release --target leadline leadline_tests tension_viewer_recompute
(cd build/release && ctest --output-on-failure)
./build/release/leadline --version
```

Validation for this completion: exact Ubuntu 24.04/GCC 13.3 container — Release `-Werror` build of the full default target set green (including the three CI targets), copied build logs contain no `warning` lines and show both changed files compiled; Release `ctest` 2/2 green. Host Debug build green; Debug `ctest` 2/2 green. Scoped `scripts/lint.sh src/validate/geometry_profile.cpp src/geomorph/carve.cpp` green with `clang-format-18` via a temporary PATH shim because the machine's `~/.local/bin/clang-format` Python shim is broken (`ModuleNotFoundError: clang_format`). GitHub Actions itself does not run on this ticket branch (`on.push`/`pull_request` are limited to `master`), so the GitHub-side job becomes observable when the orchestrator integrates or opens the central PR.
