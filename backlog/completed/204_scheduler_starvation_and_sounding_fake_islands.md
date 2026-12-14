# 204 — Fix scheduler budget starvation and biharmonic fake islands around isolated `z ≈ L` soundings

- Stage: 4 research / product surface
- Module: INTERPOLATE
- Complexity: medium — `src/interpolate/insert_scheduler.*`, `src/interpolate/insert_generators.*`, `src/interpolate/tension_surface.*`, `tests/`
- Size: at most one agent-day
- Depends on: #201
- Blocks: clean reachability on wide contourless shelves (JP44MONC-class sites)
- Closed: 2026-12-14 — ledger `backlog/glm/204/LEDGER.md`, gallery `backlog/glm/204/GALLERY.md`,
  gates `gates/204/*.png`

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

## Result (2026-12-14, with answer; ledger `backlog/glm/204/LEDGER.md`, gallery `backlog/glm/204/GALLERY.md`)

All three items closed; every new mechanism is an opt-in flag, the product default is unchanged (#161).

1. **Scheduler need weighting (`--sched-need-gain`, default 0 = frozen order).** Queue metric becomes
   `rank = max(benefitM, needGain x max(0, meanEdgeM - targetM))`: a face whose height evidence is neutral
   (a sounded plateau where the strip profile collapses onto P1) is no longer ranked behind every
   positive-benefit candidate on the chart. Measured with the Dean profile ON:
   - JP44MONC 10 m: **0 site insertions at 4096/16384 with `needGain = 0` -> 5 at 4096 and 8 at 16384 with
     `needGain = 10`** (9 at 100); local `ref->rec` max `1181.3 -> 813.6 m` at 16384.
   - GR4APP12 100 m: bend crop insertions `122 -> 169` at `budget = 4096`, crop `ref->rec` max
     `964.9 -> 526.5 m` (beating `--no-sched-profile` `628.5 m` at the same budget); `498.0 m` at 16384.
2. **Flat-sounding tension guard (`--tension-flat-sounding-tension`, default 0 = off).** A charted sounding
   whose own base-TIN patch is flat relative to the chart's strip slope gets a harmonic-term edge-weight boost
   `1 + G exp(-(d/R)^2)` inside its nearest-neighbour data spacing `R` (Smith & Wessel 1990 tension length as
   a field; Ciarlet & Raviart 1973 maximum principle as `Lt -> 0`), symmetric weighted Laplacian, PCG
   unchanged. On JP44MONC `tension ms=100 ts=10 p=1.5 pcg=5000` with `G = 100`: **2 closed fake 10 m rings ->
   0**, `unexc50 1 (57.5 deg) -> 0` (`maxTurn10 32.2 deg`, the `(11136, 11839)` spike removed), local
   `ref->rec` mean/p95/max `329/741/879 -> 296/607/624 m`. **Cost, recorded:** `wiggleRatio 1.46 -> 2.06`
   fails the #198 gate on wiggle alone; stays opt-in with no promotion claim. Two other guards were measured
   and rejected (hard local-bounds clamp: 18 spikes, rings stayed; 1-ring no-new-extrema projection: rings
   stayed because the >10 region is a ridge, not an extremum) — code removed, numbers in the ledger.
3. **`DIAG pcg` relative-residual guard.** `pcgRelativeResidual()` returns `nullopt` for a degenerate `||b||`;
   with `fcNormalWeight = 0` the line now reads `rN/b=n/a (no rhs)` instead of `1e+290`
   (`tension_pcg_relative_residual_is_undefined_without_a_rhs`).

Also added: `iso_quality --loops` / `closedLoops()` closed-component census (the promер instrument for the
fake islands), journal `rank` column, `tests/` cases for the need term, the loop census, the residual guard
and the flat-plateau fixture; `scripts/check.sh` green.
