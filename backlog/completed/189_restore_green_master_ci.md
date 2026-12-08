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
- Completed: 2026-12-08, master integration run pending with the wave orchestrator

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
- [ ] A pushed master commit has a completed GitHub CI run with every job green, verified by `gh run list` / `gh run view` — **pending wave integration; workers are forbidden to push master**.
- [x] Coverage lines/functions/branches meet the pre-existing thresholds without lowering them.
- [x] Static analysis passes without suppressing whole files or broad classes of findings.

## Rules
Work in branch `t/189-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.

---

## How it works

The static-analysis failure is fixed at the complexity boundary instead of by suppression. The profile-chain
recognizer now passes transects and walk parameters as small data carriers (`ProfileQuery`, `ChainParams`,
`ChainWalk`): sampling, HydXS span expansion, rim-profile filling, bounding-edge accumulation, pocket flood
fill, one-step chain advancement, and seed-chain assembly are separate small functions. The greedy walk still
advances before sampling, recenters only on accepted profiles, keeps the same consecutive-failure stop rule,
and assembles backward points in the same reverse order as before. `strip_bench` keeps one dispatcher for the
benchmark densification mode, with the tension and strip product construction split into their own helpers;
the scheduler, naive, strip-refine, strip-relax, and tension semantics are unchanged.

The coverage restoration is behavioral rather than line-marking. New tests execute and assert real contracts
in four previously under-covered areas: strip-benchmark densification modes, exact-edge reconstruction, and
the #157 per-sample probe; upscale-audit CSV/artifact/print emission; tension recompute cropping, presets,
and holdout comparison metrics; parameter-schema JSON parsing/application; and viewer overlay/strip-scene
emission. No production file was excluded and no threshold changed.

## What controls it

- Coverage thresholds remain `MIN_LINES=90`, `MIN_FUNCTIONS=90`, `MIN_BRANCHES=55` in
  `scripts/check_coverage.sh`; exclusions remain the pre-existing `/usr/*`, `*/c++/*`, and `*/tests/*`.
- Static-analysis thresholds remain CCN ≤ 15, NLOC ≤ 30, and at most 5 function parameters in CI and
  `scripts/lint.sh`.
- The local/CI compiler-gcov pairing remains controlled by the existing `GCOV_TOOL` and `LCOV_IGNORE`
  environment hooks. No new suppression class was added.
- Lab behavior stays connected through the same `chainForPocket`/`evalProfile` implementations; only their
  parameter packaging changed.

## What it connects to

- `.github/workflows/ci.yml` is the authoritative gate layout. This branch changes no workflow or threshold.
- #163's lab split remains intact: the release lane with `LEADLINE_BUILD_LABS=ON` compiles
  `channel_profile_lab` and `fusion_lab` against the refactored profile-chain interface.
- #145/#154/#157 strip benchmarking supplies the reconstruction, densification-mode, exact-edge, and
  per-sample probe contracts exercised by the new tests.
- #103 upscale observability, #160 tension recompute, #162 parameter schema, and the viewer overlay exporters
  supply the other behavioral coverage surfaces.

## Diagnostics

Local machine caveats: the box has gcc/gcov 15.2, not the CI gcc/gcov 13 pair, and its clang-tidy is 21
rather than CI clang-tidy-18. That is a version-skew caveat, not a gate change. The exact pre-integration
evidence is:

- `lizard --CCN 15 -T nloc=30 --arguments 5 --warnings_only src/` — zero warnings.
- Full CI-shaped cppcheck over `src/` with warning/performance/portability enabled — exit 0.
- `scripts/lint.sh` on every changed `src/`/`tests/` C++ file — clang-format, cppcheck, and lizard all OK.
- Debug configure/build — passed.
- `(cd build/debug && ctest --output-on-failure)` — passed 2/2; `leadline_tests` reported 473 tests,
  0 failed, 0 check failures in 263.19 s, and `gallery_profile_parity` passed.
- `GCOV_TOOL=gcov-15 LCOV_IGNORE=mismatch,unused,empty,negative,inconsistent,format,gcov,source ./scripts/check_coverage.sh`
  — PASS at lines 91.0% (11772/12939), functions 95.2% (1470/1544), branches 61.9% (9306/15035), against
  the unchanged 90/90/55 thresholds.
- Release configure with `-DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS=-Werror -DLEADLINE_BUILD_LABS=ON` —
  passed; the full 231-edge release build completed with Werror, including `channel_profile_lab` and
  `fusion_lab`.
- `(cd build/release && ctest --output-on-failure)` — passed 2/2; `leadline_tests` in 15.97 s and
  `gallery_profile_parity` in 0.05 s.
- clang-tidy was run on the changed validation translation units as a diagnostic; CI keeps clang-tidy
  warning-only, so it is not the pass/fail mechanism.

The first DoD checkbox remains unchecked by design at worker scope: this worktree may not check out, merge,
or push `master`. The orchestrator must integrate `t/189-restore-green-ci` and verify the pushed master CI
run before treating that item as satisfied. There is no hidden human decision in the agent portion.

Deviation from the literal Touches list: `tools/channel_profile_lab.cpp` and `tools/fusion_lab.cpp` received
minimal call-site updates because the lab-only public profile-chain signatures were the lizard violations
being fixed. Leaving the old variadic signatures in place would have preserved the violations; not updating
the labs would have broken the release lane that builds them.

No gate image is attached: this ticket changes validation/build hygiene and executable tests, not a visual
pipeline stage.
