# 290 — Remove the 13 experimental placement laws of #228

- Stage: 4
- Module: INTERPOLATE
- Complexity: small
- Depends on: #228, #232, #289
- Rules: D1, D3, I1, S7 of `docs/SURFACE_RULES.md`

## Why

Placement laws 1–13 of #228 (and #232 mode-12/13 extensions) stayed opt-in and off by default after the
blind #161 hold-out (`backlog/glm/228/BLIND_HOLDOUT_MODE12.md`) returned a null result against mode 0
(paired shape geomean `1.0002`, CI `[1.0000, 1.0005]`). They carry ~1,300 lines of dead branches,
helpers, and fields in the scheduler and generator code, plus an S7 exception for `contourSkeleton`
inside `src/interpolate/insert_generators.cpp`.

## Scope

- Remove `placementLaw` modes 1–13 and everything only they use: branches, helpers, fields
  (`placementLaw`, `placementAngleDeg`, `placementAspect`, `placementGrade`), unused includes,
  placement-law-only tests in `tests/insert_scheduler_test.cpp`, and their rows in
  `docs/PARAM_FLAG_AUDIT.md`.
- Mode 0 stays and is no longer a mode.
- Remove the `interpolate/insert_generators` exception for `contourSkeleton` in `scripts/stage_check.sh`.
- Add a dated `DECISIONS.md` entry referencing `backlog/glm/228/`, the last commit that has the code,
  and the mode-12 note (exact-level corner lowered from ~75° to 47.73°) for #288.
- List (without deleting) every other off-by-default or unused option/module in
  `backlog/completed/290_switched_off_experiments.md`.

## Not here

- Other lab flags named with #228/#232 stay: `--sched-post-loop-height`, `--sched-slope-weight`,
  `--sched-slope-target-mode`, `--sched-post-loop-odt-iters`, and correction loops.
- `EvidenceSource::poll` and `InsertScheduler::pollSources` stay (used by `tools/wrinkle_lab.cpp`).
- `InsertCandidate::forced` and `SchedulerStats::insertedForced` stay (used by `correction_loop`).
- Reports, ledgers and old `DECISIONS.md` entries stay.
- `src/geomorph/landform_objects.*` and `src/geomorph/chart_forms.*` are untouched.

## Acceptance

- [x] `leadline densify` and surfaces `tension`, `canonical`, `strip`, `clough-tocher`, `naive` produce
  byte-identical output before and after (normalising `git_describe` in `META`).
- [x] All unit tests pass and `scripts/stage_check.sh` / `scripts/test-stage-check.sh` pass.
- [x] `DECISIONS.md` entry added and `backlog/completed/290_switched_off_experiments.md` written.
