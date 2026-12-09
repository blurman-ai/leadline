# 132 — Parameter sweep over the scoreboard: tune knobs against per-category worst-case

**Status:** completed (measured negative; backlog hygiene close 2026-12-09) · **Start Date:** 2026-07-18 ·
**Owner:** Sonnet (spec by Fable; acceptance by the strong model per docs/RESEARCH_LOOP.md)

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
| 1 | hScale | 0.25:2.0:0.25, v2, stride 2, all 6 methods (`--sweep hScale=0.25:2.0:0.25`) | thalweg (Δmean −0.674 @0.25, flat −0.665, channel −0.305, bank −0.208 — all monotonic vs v, largest swing at the low end) | **pit** (Δmean **+0.064 @0.25** — worse at the SAME v that helps thalweg/flat/channel/bank most; slope also flips sign at 0.25, +0.010, though marginal) | measured, **not accepted** — pending strong-model review (RESEARCH_LOOP §Accept; Sonnet scope) |

**Sonnet's measured note (not a verdict, factual only):** naive/tangent/ct/hss/case1 columns are the
control and print exactly `dM+0.000` for every category at every swept `v` (confirms hScale only
reaches the MlsC0 correction path). mls deltas are **monotonic in v** for every category except pit
and slope, which are non-monotone (best around v=0.5–0.75, worse again at the v=0.25 extreme) — by
[[worst-case-not-average]], **no single hScale value is a pure win**: v=0.25 is the best mean-improver
for 8/10 categories but is simultaneously the worst point tested for pit. Full per-category Δmean
table (mls column) across all 8 values is in the run output, not reproduced here — rerun via
`geo_scoreboard v2 --sweep hScale=0.25:2.0:0.25` (deterministic, ~30s).

**Implementation note surfaced during this task (kept honest per §"Self-checking conclusions"):**
the first `runSweep` draft mutated `af.params` in place and left `af.vgrad`/`af.dirs` untouched —
this is CORRECT for aMax/hScale/kRing/decluster (read live per query inside `vertexSteer`/
`mlsC0At`/`kRingNodes`, confirmed by measured nonzero deltas), but SILENTLY NO-OPS `tension`
(baked into `af.vgrad` once inside `buildAnisoField`'s `tensionGradients` call, never re-read per
query — measured: `--sweep tension=0:1:1` printed `dM+0.000` for every column at v=0, which is
wrong, tension≠default there). Fixed by having `runSweep` rebuild the whole `AnisoField` per swept
value via the already-exported `buildAnisoField(tin, dcel, params)` (not a change to production
code — production already calls this same function; the sweep tool just re-invokes it with the
knob applied) and restoring the full entry `AnisoField` afterward. Re-verified: `tension=0:1:1` now
shows real deltas on tangent/ct (which consume `af.vgrad`) and correctly stays `+0.000` on mls
(which fits its own local quadratic per query, never touching `af.vgrad`) — internally consistent.

## 7. Guardrails

- NOT an optimizer: no argmin in C++, no "best value" printed — grid + deltas only (canon #100).
- Worst-case rule: a knob value that improves means but worsens ANY category's worst is not a
  candidate ([[worst-case-not-average]]); the verdict sentence must name the population (row).
- Sonnet scope: implement exactly this; no new metrics, no extra knobs, no changes to existing
  промеры; output not accepted until strong-model adversarial acceptance (RESEARCH_LOOP §Accept).

## Backlog hygiene disposition (2026-12-09)

Closed in `completed/` under the agent-applied #168 triage delegated in DECISIONS 2026-12-09. Verdict: measured negative — the sweep tool and tests were delivered; the real `hScale` sweep showed no pure win, and the estimator-knob lane was superseded by the #154 two-axis corpus gate.
