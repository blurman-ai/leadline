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

## Goal
Release builds are warning-free and CI builds Release at least once, since benches and the viewer worker run Release.

## Why (evidence)
A clean Release build with g++ 13.3 (2026-12-08) emits two `-Warray-bounds` warnings from vector copies in `detrendProfile` (geometry_profile.cpp:148) and `orientDescending` (carve.cpp:36). CI only builds Debug, so Release-only diagnostics and optimiser-dependent behaviour are never seen, while every corpus number in STATUS comes from Release.

## Scope
- Inspect both sites (likely GCC false positives on small vectors; fix or locally suppress with a comment).
- Add a gcc-13 Release + ctest job (labs off, see #163).

## Definition of Done
- [ ] Release build has 0 warnings; CI Release job green.

## Rules
Work in branch `t/169-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
