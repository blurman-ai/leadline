# 204 — Fix scheduler budget starvation and biharmonic fake islands around isolated `z ≈ L` soundings

- Stage: 4 research / product surface
- Module: INTERPOLATE
- Complexity: medium — `src/interpolate/insert_scheduler.*`, `src/interpolate/insert_generators.*`, `src/interpolate/tension_surface.*`, `tests/`
- Size: at most one agent-day
- Depends on: #201
- Blocks: clean reachability on wide contourless shelves (JP44MONC-class sites)

## Two structural defects exposed by #201 (`backlog/glm/201/LEDGER.md`)
1. **Scheduler budget starvation (`--sched-profile` ON):** On JP44MONC hidden 10 m, `canonical` inserts **0 nodes** near `(11136.15, 11839.27)` even at `budget = 32 768` (`segs = 17`, byte-identical to `naive`, `refMax = 1181.3 m`), and on GR4APP12 hidden 100 m it starves the bend (`segs = 271`, `refMax = 964.9 m`). The Dean strip-profile `benefitM > 0` class elsewhere on the chart consumes the entire budget before zero-benefit coarse faces are ever popped; turning `--no-sched-profile` immediately unlocks both sites (`JP44 1181 → 611 m`, `GR4 965 → 401 m`).
2. **Biharmonic fake islands around isolated pinned soundings (`z ≈ L`):** On JP44MONC's 15 km wide 5–20 m shelf, raising `tensionScale` to `10–20` (with `maxSpacingM = 100 m`) smooths the turn at `(11136.15, 11839.27)` below 40°, but biharmonic overshoot spawns two closed 10 m loops ("fake islands") around neighbouring pinned `z = 10.00 m` soundings `(10095, 12286)` and `(9820, 14060)–(10136, 14780)` (`gates/201/jp44_reachability.png`), pushing `recMax` from `647 → 877–910 m`.
3. **Side finding (diagnostics):** In `tension_surface.cpp`, `DIAG pcg` prints `rN/b = 1e+290` when `fcNormalWeight = 0` because `||b|| ≈ 0` even though `rN ≈ 1e-10` is converged; guard the relative-residual denominator.

## Goal
1. Design and test a fair / two-queue or need-weighted scheduler priority so `--sched-profile` does not starve zero-benefit coarse faces (opt-in flag; #161 default unchanged).
2. Test a cited maximum-principle / monotonicity guard (or localized tension length near isolated soundings) to prevent biharmonic fake islands around `z ≈ L` soundings.
3. Fix the `||b|| == 0` guard in `DIAG pcg` with a unit test.

## Промер
- Frozen JP44MONC 10 m site (`[9136.15, 9839.27, 13136.15, 13839.27]`): scheduler with profile ON inserts into the site at `budget = 4096..16384`; tensioned surface removes the spike at `(11136, 11839)` with 0 fake islands around `(10095, 12286)` and `(9820, 14060)`.
- Frozen GR4APP12 100 m bend: scheduler with profile ON no longer starves the bend.

## Done when
Both mechanisms measured on the frozen sites with gallery verification, `DIAG pcg` guard tested, `scripts/check.sh` green. Stop at one agent-day.
