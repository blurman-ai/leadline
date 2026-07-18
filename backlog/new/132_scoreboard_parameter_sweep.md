# 132 — Parameter sweep over the scoreboard: tune knobs against per-category worst-case

**Status:** new · **Blocked by:** #131 (geo_scoreboard must exist) · **Owner:** Sonnet
(spec by Fable; acceptance by the strong model per docs/RESEARCH_LOOP.md)

## 1. Context and goal

RESEARCH_LOOP rung 4: tuning a knob means re-running the SAME scoreboard per parameter set and
comparing per-category, worst-case-first — never "mean improved, ship it". Today each knob probe
is a hand-run (point_lab `--kring/--hscale`, worst_cell `--method`); there is no uniform delta
table. This task adds a sweep mode that runs `scoreboardAudit` per parameter value and prints a
DELTA table vs the baseline run, per category. The tool prints numbers; the agent (Opus/Fable)
reads deltas and verdicts by worst-case-not-average.

## 2. The knobs (live parameter surface, verified 2026-07-17)

| knob | where | default | sweep form |
|---|---|---|---|
| `aMax` | AnisoParams ([src/interpolate/aniso_estimator.h](../../src/interpolate/aniso_estimator.h):24) | 4.0 | `--sweep aMax=1:8:1` |
| `kRing` | AnisoParams | 2 | `--sweep kRing=1:4:1` |
| `hScale` | AnisoParams | 1.0 | `--sweep hScale=0.25:2.0:0.25` |
| `declusterStencil` | AnisoParams | false | `--sweep decluster=0:1:1` |
| `tension` | AnisoParams | true | `--sweep tension=0:1:1` |
| `method` | AnisoParams | MlsC0 | already a scoreboard COLUMN, not a sweep knob |

Case1 gate thresholds (`kShoalMargin` 0.5, `kEscapeMarginM` 1.0 in point_probe.cpp) are
`constexpr` today — sweeping them means promoting to ProbeEnv/params first; that is a SEPARATE
decision, out of scope unless the strong model asks (do not soften constexpr silently).

## 3. Mechanism

```
geo_scoreboard v2 --sweep <name>=<lo>:<hi>:<step> [--methods mls] [stride] ...
  for each value v in lo..hi step:
    spec = baseline; set knob <name> = v on ctx.sc.mesh.af.params (before any audit)
    grid[v] = scoreboardAudit(ctx, spec)
  print baseline table once (v = default), then per v a DELTA block:
    category | Δmean|err| | Δworst|err| | worst@(x,y) moved? | ΔbracketViol
  (deltas per affected estimator column only — sweeping an AnisoParams knob affects mls/tangent/ct
   columns; naive/hss/case1(hss-part) rows repeat as 0.000 — print them anyway, they are the control)
```

One knob per invocation (no grid product — combinatorics is the agent's loop, not the tool's).
Determinism: same invocation → byte-identical output (double-run diff is the промер).

## 4. Промер

`tests/scoreboard_test.cpp` additions:
1. `sweep_identity_at_default` — sweeping a knob over the single value == default produces
   all-zero deltas vs baseline (the delta math is sound).
2. `sweep_naive_column_invariant` — naive deltas are exactly 0.0 for every category and every
   swept value (naive does not read AnisoParams — the control column proves isolation).
3. `sweep_deterministic` — double run byte-identical.
4. `sweep_restores_params` — after the sweep, `af.params` equals the entry state (no leaked knob).

## 5. DoD (quantifiers intact) and kill

- DoD: all 4 tests green; `--sweep` works for **every** knob in the §2 table (5 knobs);
  a real sweep (`hScale=0.25:2.0:0.25`, v2) pasted into §6 with an agent verdict row.
- Kill/escalate: if a knob cannot be swept without touching production stage4 code paths → stop
  and report (lab-only constraint); if any sweep run mutates the baseline grid (test 4 fails
  irreparably) → architecture problem, escalate, do not hack around with rebuilds.

## 6. Session table (agent fills)

| # | knob | range | category most improved (worst-case) | category most harmed | verdict |
|---|---|---|---|---|---|

## 7. Guardrails

- NOT an optimizer: no argmin in C++, no "best value" printed — grid + deltas only (canon #100).
- Worst-case rule: a knob value that improves means but worsens ANY category's worst is not a
  candidate ([[worst-case-not-average]]); the verdict sentence must name the population (row).
- Sonnet scope: implement exactly this; no new metrics, no extra knobs, no changes to existing
  промеры; output not accepted until strong-model adversarial acceptance (RESEARCH_LOOP §Accept).
