# 212 — `tension` overshoots where the chart's own contours already determine the slope

- Stage: 4
- Module: INTERPOLATE
- Complexity: medium — `src/interpolate/tension_surface.cpp` (free-node height solve + the existing bracket clamp), `src/densify.cpp` (registry entry), one new `tests/` case; the change touches the promoted product surface, so it needs a hold-out gate, not a local patch
- Depends on: #170 (promoted default), #172 (gate that measured it)
- Blocks: —
- Wave: 1 of the post-#172 wave
- Touches: `src/interpolate/tension_surface.{h,cpp}`, `src/densify.cpp`, `tests/tension_surface_*`, `tools/headline_stage4.cpp` (measurement only), `DECISIONS.md`, `backlog/glm/tension212/`
- Executor: agent, then author promotion gate per #161
- Filed: 2026-12-14 from the #172 audit numbers

## Goal
On a chart whose contour set fully determines the field (`trench_80`, 1 m contours over 160–280 m), the
promoted `tension` surface is **worse than the naive P1 reference**: depth RMSE against the held-out truth
grid **1.29 m vs 0.97 m**, share of the window with > 2 m error **10.3 % vs 5.4 %**, and the overshoot
sits at confidence 0.7–0.9 so nothing flags it. Make the surface smooth *only as far as the chart's own
evidence allows*, so that this scene is no worse than P1 while the two real ENC pairs keep their gain
(GR3 6.92 → 5.73 m, GR4 4.21 → 3.02 m).

## Why (evidence, measured in #172)
- `backlog/new/172_stage4_headline_gate_and_closure.md` §"The figure's claims are measured"; rows in
  `data-local/stage4_closure_172/` (`STATS diff_*`, `slope_*`, `GRID`).
- Error grows with distance from a charted contour: **0.29 m** within 100 m, **1.07 m** at 250–600 m, while
  naive stays at 0.35 / 0.81 m. On GR3 the relation inverts (product better than naive at every distance),
  which is why a global smoothing-strength knob cannot fix this:
  - `--tension-scale 5`: trench 1.39 (worse), GR3 5.50 (better), invented-steepness cells 3 → 5;
  - `--tension-density 1.2` (free nodes 1520 → 558): trench **1.19**, GR3 unchanged 5.72, GR4 3.02 → 3.09.
  The mechanism is the number of free heights relative to the evidence, not the spline constant.
- `canonical` (scheduler topology, 389 free nodes) scores 1.16 m on the same scene — same direction.

## Scope
Bound the freedom of each inserted height by the chart evidence that brackets it: a free node may not
move from its bracket-implied (P1/original-chart) height by more than a fraction of its own level interval,
which is derived per face from the two charted rungs bracketing it (1 m interval → ±0.5 m; a 20–50 m wide
real strip → ±10–25 m, i.e. no effect where the smoothing earns its keep). This extends the existing
bracket clamp rather than adding a new surface method, and it is the surface-level form of BRIEF §0.1
("never contradict the source chart").

## Definition of Done
- [ ] `trench_80` depth RMSE ≤ the naive reference (0.97 m) and > 2 m cells ≤ 5.4 % on the #172 windows,
      with GR3/GR4 RMSE no worse than 5.73 / 3.02 m and invented-steepness cells ≤ 3.
- [ ] The bound is derived from the chart per face (no chosen constant), stated in `DECISIONS.md` with its
      public source for the shape-preserving interpolation it relies on.
- [ ] #161 promotion evidence: a hold-out gate on the #167 split on data not used to tune it, plus a dated
      `DECISIONS.md` entry naming old default, new default and rollback condition.
- [ ] `scripts/check.sh` green; `headline_stage4` `STATS` before/after in `backlog/glm/tension212/`.

## Rules
Clean-room, TIN-only, exact predicates, advisory framing (AGENTS.md §1–§6). Do not touch the chart reader
(that is #209) and do not change the confidence model (that is #208). Report, do not silently absorb, any
scene where the bound makes a real-chart panel visibly worse.

---

## Outcome (2026-12-14) — opt-in clamp implemented; headline DoD not met because trench ladder is 20 m

`--tension-bracket-deviation` (default off) clamps each free node whose original-chart TIN P1 lies in the
chart ladder to `P1 +/- 0.5 * (l2 - l1)` (`l1,l2` the two bracketing contour rungs), intersected with the
existing strip bracket and DEPARE clamp. Unit test
`tension_surface_bracket_deviation_is_opt_in_and_bounds_departure` plus schema/CLI hash updates in
`tests/param_schema_test.cpp`; parameter hashes `742a86aca9477703` / `1fefe6b1655f6ecf`; default off is
byte-identical.

The ticket's premise "`trench_80`, 1 m contours" is wrong for the committed scene: `trench_80.chart` has
contours 160,180,...,280 (20 m step). The solved departure from P1 peaks at 7.19 m inside the ladder, below
the 10 m half-interval, so the clamp binds 0 nodes there. `headline.tsv`: trench RMSE 1.294 m and >2 m cells
10.3 % are unchanged (naive 0.973 / 5.4); GR3 5.7267 -> 5.7358 m, GR4 3.0223 -> 3.0223 m, invented 0/3/0.
`iso_xray.tsv`: unsupported rings 9->9 / 42->46 / 68->67, closed loops 699->701 / 989->995 / 208->205,
unexcused breaks 7024->7049 / 6360->6354 / 723->718. `holdout.tsv` / `holdout_summary.*`: #167 gate
returns `rule=MET` (shape geomean 0.9208, CI [0.8349,0.9867], guard worst 1.0022) but per-chart deltas are
mixed and no #161 promotion is made. A diagnostic fraction sweep (LEDGER) shows no single interval fraction
fixes trench without destroying the GR3/GR4 gains; the flag stays opt-in.

## How it works

- `src/interpolate/tension_surface.cpp`: `bracketDeviationHalfGap(levels, z)` finds the bracketing rung pair
  and returns `0.5 * (l2 - l1)` (0 outside the ladder; exact-rung nodes use the adjacent interval).
  `clampOneFreeVertex` intersects that bound with `stripBracketOf(zRef, levels)` and the DEPARE clamp,
  counting `TensionSurfaceStats::bracketDeviationClamped`; `ClampPass` carries the opt-in flag and
  `trueP1` so the bound is centred on the original-chart TIN P1, never proposal heights. `LL_DIAG` adds
  `bracket_deviation=<n>` to the final audit line.
- `src/interpolate/tension_surface.h`: `TensionSurfaceParams::bracketDeviation` (default false) and the
  stat counter.
- `src/params/param_schema.cpp`: bool row `--tension-bracket-deviation` (citation `fritsch-carlson-1980`),
  default read from the struct; `DECISIONS.md` 2026-12-14 records the chart ladder conflict and rollback.
- `tests/tension_surface_test.cpp`, `tests/param_schema_test.cpp`: opt-in/determinism/bound invariant,
  boolean `on`/`--no-...` parsing, updated parameter hashes.

## Diagnostics

- `headline.tsv` (from `backlog/glm/tension212/`), `iso_xray.tsv`, `holdout.tsv`,
  `holdout_summary.md/.tsv`; raw runs in `data-local/212/` and `data-local/212/corpus170_candidate/`.
- `backlog/glm/tension212/corpus_170_212.sh` reproduces the candidate hold-out gate on
  `data-local/crossband_typed_194`.
- `LL_DIAG=1` prints `DIAG final audit: ... bracket_deviation=<n>`.
- Unit check: `./build/release/leadline_tests` -> 556 tests, 0 failed; `scripts/check.sh` green.
