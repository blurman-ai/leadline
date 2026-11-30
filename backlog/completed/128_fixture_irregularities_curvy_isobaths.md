# 128 — v2 fixture irregularities: make the isobaths CURVY (author wants to watch the scene)

**Status:** new · **Author steer:** 2026-07-12 ("наверное тебе надо написать в твою идеальную
синтетику всяких неровностей, чтобы изобаты были кривые … попробуем добавить бугров — я буду
смотреть на сцену") · **Owner:** —

## 1. Context and goal

The v2 verification seabed is analytically smooth (Dean profile + tanh escarpment + Gaussian
bank/pit + sine channel), so its isobaths are near-ideal curves and the between-contour strips are
geometrically easy. Real chart isobaths wiggle: lobes, embayments, spurs. The estimators' hard case
— a strip whose two bounding contours are NOT locally parallel — barely exists in v2. Add
deterministic irregularities (bumps/hollows) to the analytic truth so the isobaths become curvy,
then re-render the scene for the author's eye (the explicit review surface for this task: the /view
scene, author watching).

## 2. Constraints (load-bearing)

- **Recoverable-by-design** ([[verification-fixture-recoverable-by-design]]): every added feature
  must be information-recoverable from the synthesized chart (crossed by isobaths, or carrying a
  fishnet/extremum sounding). A bump that no chart feature witnesses only inflates every
  estimator's error floor equally and proves nothing — размер/положение бугров подбирать так,
  чтобы ladder rungs {2,5,10,20,30,50} их пересекали.
- **Deterministic** — parameterized analytic terms (e.g. a few fixed-seed Gaussian bumps or a
  low-order sinusoidal field on the slope), NO unseeded randomness (CLAUDE.md reproducibility).
- This is FABRICATION of the input (DECISIONS 2026-06-27 phase boundary) — free to shape; the
  pipeline over the resulting chart stays untouched.
- Do NOT tune irregularities to favor any estimator (memory: preserve-intent-when-authoring-tasks);
  place them where real seabeds have them (slope face, channel flanks, bank margins).

## 3. Промер (check sounding)

- `verif_gate` still green: all existing recoverability tests pass on the modified scene
  (`ctest -R verif`), incl. pit/bank presence; regression-free per [[task-needs-check-sounding]].
- New assertion: at least N isobath polylines gain measurable curvature (e.g. mean turn angle of
  the 10 m / 20 m lines above a threshold vs the old fixture) — the "curvy" claim must be a number,
  not an adjective.
- Visual: /view scene re-export + author eyeball (the author explicitly asked to watch); plus
  `case1_field v2` re-run to re-baseline naive/geo/case1 field numbers on the harder fixture
  (expect naive's headroom to GROW — #125's per-cell probe will then find more signal).

## 4. Relations

- **#125** (per-cell worst-vs-naive) explicitly defers this: "making naive's worst spots worse is a
  separate fixture task, not #125" — this is that task. Land it AFTER #125's tool exists so
  before/after per-cell tables can be compared.
- **#127** (shape transfer): curvy strips are exactly where t = d1/(d1+d2) gets stressed
  (non-parallel rungs); this fixture upgrade doubles as #127's harder synthetic pre-check.
- Where the knobs live: `VerifSeabedParams` / the v2 branch of
  [src/validate/lab_scene.cpp](../../src/validate/lab_scene.cpp) (see #123 "Fixture made
  realistic" for the generalization/fishnet machinery the bumps must survive).


## Verdict (2026-11-30 — FOLDED into #145)

CLOSED (folded). The curvy-isobath synthetic slope requirement (headlands/embayments stressing
non-parallel strips) is absorbed into **#145** (`backlog/completed/145_strip_view_and_hidden_isobath_bench.md`)
as a dedicated `curvy` scene, avoiding the blast radius of mutating `v2` across 368 existing baseline
tests (noted in JOURNEY 2026-07-18). Moved to `backlog/completed/` so `backlog/new/` stays clean.
