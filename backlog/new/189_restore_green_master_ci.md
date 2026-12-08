# 189 — Restore green master CI: coverage gate and static analysis

- Stage: 0
- Module: TESTS / BUILD
- Complexity: hard — coverage shortfall across src/ plus cppcheck/lizard/clang-tidy debt in validation and wave code; must not weaken gates
- Depends on: —
- Blocks: trustworthy integration of all subsequent tickets
- Wave: 1 (start immediately)
- Touches: .github/workflows/ci.yml, scripts/check_coverage.sh, src/, tests/, scripts/lint.sh
- Executor: agent
- Filed: 2026-12-08 (post-wave audit)

## Goal
GitHub CI on `master` is green again, specifically the Coverage gate and Static analysis jobs, without lowering thresholds or hiding warnings.

## Why (evidence)
Master CI failed after the wave pushes. Example run `47980291325` (`merge: ticket #170 tension-gate`) had green build/format/archcheck jobs but failed `Coverage gate (lcov, src/ only)` and `Static analysis (cppcheck + lizard + clang-tidy)`. Coverage measured lines 85.5% against the existing ≥90% threshold; the wave did not create all of the debt but made it worse. Local `ctest 2/2` is therefore not sufficient integration evidence.

## Scope
- Inspect the latest failing `master` run with `gh run view --log-failed`; fix causes rather than masking them.
- Restore coverage to the existing thresholds with meaningful tests or deletion of dead production code. Do not lower thresholds, broaden exclusions, or mark lines as covered without executing behavior.
- Fix cppcheck, lizard, and clang-tidy findings at their cause. Complexity reductions should be small, reviewable refactors that preserve behavior.
- Repair coverage-report tooling incompatibilities only as needed; the gate itself must remain strict.
- Keep lab-split behavior from #163 intact while making the CI lanes coherent.

## Definition of Done
- [ ] A pushed master commit has a completed GitHub CI run with every job green, verified by `gh run list` / `gh run view`.
- [ ] Coverage lines/functions/branches meet the pre-existing thresholds without lowering them.
- [ ] Static analysis passes without suppressing whole files or broad classes of findings.

## Rules
Work in branch `t/189-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
