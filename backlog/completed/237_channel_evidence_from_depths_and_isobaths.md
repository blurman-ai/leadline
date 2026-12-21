# 237 — Replace the global depth gate with source depth/isobath evidence for channel axes

- Stage: 4 product surface (research; landform track)
- Module: GEOMORPH / lab region classifier and tools
- Depends on: #236 (axis-first terrain-only prototype, completed 2026-12-20, not promoted), #233
  (DRGARE/FAIRWY control-only rule), #226 (classifier research)
- Filed: 2026-12-20 (author follow-up to #236 depth-gate checks on FAIRWY 1698 and shallow axes)
- Complexity: hard
- Start date: 2026-12-21 (single-model investigation, self-review)
- Completed: 2026-12-21 (self-review; not promoted)

## Context and reason

#236 delivered a depth-only axis-first prototype using raw `z_p1` and a global chart quantile
gate `DEEP_FRAC = 0.55`:

`z_deep = p50(z_p1) + 0.55 * (p95(z_p1) - p50(z_p1))`

The gate was an empirical patch for false shallow axes on shallow TIN ridges and shelves, not a
physical rule. It raises precision on the tune set but removes real shallow channels and fairways.
The author's follow-up position: small channels outside fairways are not a problem if they are
determined by real chart depths and isobaths; they must not be produced by TIN triangulation
peculiarities. The next research task is to replace the global shallow-depth rejection with
evidence from the chart's own depths and isobaths so real shallow channels stay while
interpolation artifacts are rejected.

## Measured evidence from #236 and its follow-up diagnostics

All scratch paths are under `tmp/landform-experiment/`; they are ignored by git.

- **FAIRWY 1698 is a real shallow fairway and is killed by `DEEP_FRAC`.** In RU5NTL01 it is
  `Korabel'nyy Channel` (Petrovsky Canal to the Bolshaya Neva mouth / Nevskie Vorota): width
  **80 m**, chart depths **4.3–5.7 m**; the current port-captain summary gives actual depth
  **4.9 m** and allowed vessel draft **3.5 m**. This is not the Bolshoy Korabelnyy fairway
  (depths 17.8–25.5 m, allowed draft up to 12.4 m). Official references checked:
  Mintrans Order 191 of 24.06.2025 Appendix 5
  <https://www.consultant.ru/document/cons_doc_LAW_520255/27104695b12a280bcda00848809e1487e170e32e/>,
  <https://www.mintrans.gov.ru/file/396840>, port-captain orders
  <https://www.pasp.ru/rasporyazheniya_kapitana_porta3>, contrast
  <https://portnews.ru/news/379418/>.
  On RU5NTL01, `p50(z_p1) ≈ 1.09 m`, `p95(z_p1) ≈ 10.78 m`, so `z_deep ≈ 6.42 m`. FAIRWY 1698
  has median depth 5.0 m (p10 3.96, p90 5.55, max 9.53; only 4.3% of its cells are >= `z_deep`),
  despite 147 ridge pixels and raw-profile support 0.88. With `DEEP_FRAC = 0.55` it overlaps only
  **6/441 cells (recall 0.014)** and has no 1698 axis. The diagnostic copy with `DEEP_FRAC = 0`
  (`S236/candidate_rA/axis_prototype_deep0.py`) recovers **405/441 cells (recall 0.92, min axis
  distance 1.4 m)**.
- **Simply removing `DEEP_FRAC` is not acceptable.** `DEEP_FRAC = 0` changes all 11 tune charts:
  pooled predicted cells **62,620 -> 94,877**, precision **0.24 -> 0.17**, no-label DRGARE
  **2,005 -> 2,457**, RU5NTL01 recall 0.08 -> 0.84 (axes 13 -> 22), US5BALAD 1 -> 12 axes
  (precision 0.68 -> 0.42), AU439145 precision 0.29 -> 0.20, and the open `basin_dx10` control
  gains a false axis over 816 cells. Logs/JSON and failure diagnostics: `S236/orch_deep0_tune.log`,
  `S236/orch/axis_eval_deep0_tune.json`, `S236/diag_deep0_failures.py`/`.txt`,
  `S236/diag_deep0_plot.py`, `S236/plots/236_deep0_failures_us5balad_ru5ntl01.png`.
- **The new failure is not uniform: some shallow axes are real, some are TIN interpolation gaps.**
  Follow-up scripts `S236/diag_source_support.py`, `S236/diag_profile_probe.py`,
  `S236/diag_profiles_plot.py` compared each deep0 axis with raw chart soundings and source
  isobaths, and plotted transverse TIN profiles with chart soundings and isobath crossings:
  - **RU5NTL01 axis 9 (median centre depth 1.57 m; length 1,284 m; median width 77 m): real small
    waterway.** 49 of 60 sampled axis points have a chart sounding within 60 m; median nearest
    sounding is 28 m; three profile sections contain soundings 0.6–4.1 m along the channel. No
    5/10 m source isobath crosses within ±330 m because the channel is shallower than 5 m; the
    −3 m flanks are dry quay walls. Profiles: `S236/plots/236_profiles_ru5ntl01_axis9_1p6m.png`.
  - **RU5NTL01 axis 1 (median centre depth 1.59 m; length 713 m; median width 248 m): TIN
    artifact.** 0 chart soundings within 60 m at all 60 sampled axis points; median nearest
    sounding 434 m; median nearest source isobath 428 m; each of three profile sections has zero
    soundings within the ±45 m corridor (nearest 197/426/590 m) and zero isobath crossings within
    ±450 m. TIN draws a smooth trough (centre 3.3 -> 1.7 -> −0.1 m across the three sections)
    between dry −3 m walls with no chart observations inside. Profile:
    `S236/plots/236_profiles_ru5ntl01_axis1_1p6m.png`.
  - **US5BALAD axes 3 (5.4 m) and 5 (5.5 m): source-constrained gentle depressions, not empty
    interpolation gaps.** Source isobaths 5.4 m and 3.6 m cross the profile sections and chart
    soundings 3.3–6.0 m / 4.5–6.0 m lie near them. The profiles show real broad shallow lows
    around the shoal/shelf with relief about 1.0–1.8 m and centre-over-flank margin only
    0.2–0.9 m. Whether such weak relief counts as a channel is a threshold/significance question,
    not the same defect as axis 1. Profiles:
    `S236/plots/236_profiles_us5balad_axis3_5p4m.png`,
    `S236/plots/236_profiles_us5balad_axis5_5p5m.png`.

The final #236 candidate (`F20/axis_prototype.py`, snapshot
`S236/candidate_rA/axis_prototype_final.py`, sha256 `a44dbe90...`) is unchanged and not promoted;
`DEEP_FRAC = 0` is a diagnostic only. v12 remains the research prototype.

## Question

How should a channel axis and corridor be accepted from chart depths and isobaths (soundings,
TIN P1 depth, source depth contours) so that genuine shallow channels — including FAIRWY 1698 and
small non-fairway waterways — are retained without a global chart-depth quantile cut, while TIN
interpolation artifacts such as RU5NTL01 axis 1 are rejected? What per-section evidence,
source-spacing/uncertainty condition or contour/sounding representation separates
observation-supported channels from triangulation-dependent shapes, and what does that cost or
gain against the 11 allowed tune charts and the synthetic controls?

The researcher owns the method choice. Possible routes (not prescribed): evaluate each candidate
axis section against raw chart soundings and source isobath crossings; fit/form a local
centre-vs-bank test on source observations only; require the candidate width to exceed local
source spacing / isobath bracket width and the depth contrast to exceed local interpolation
uncertainty; use source-isobath geometry (bounding/parallel contours, bends) plus sounding chains
along the axis; treat unconstrained centre/flanks as unknown and reject rather than emit; do not
let dry/negative wall cells alone supply the apparent channel banks. A triangulation-invariance
check is useful as a diagnostic, but any runtime implementation must stay within the chart/TIN
constraints.

## Useful answer

- A replacement for the `DEEP_FRAC = 0.55` gate (or a measured demonstration that a different
  representation is required), with a written rule before the candidate and before/after results
  on all 11 allowed tune charts plus open and closed synthetic controls. Report predicted cells,
  precision/recall/IoU, corrected corridor split, no-label DRGARE, axis count and per-axis/profile
  source-support measurements.
- Explicit case decisions with measurements:
  - FAIRWY 1698 (`Korabel'nyy Channel`) recovered on its 80 m, 4.3–5.7 m channel without a global
    shallow-depth skip.
  - Real shallow RU5NTL01 axis 9 (1.6 m, chart soundings along the channel) retained if its
    support criterion passes; artifact RU5NTL01 axis 1 (no soundings/isobaths in the wedge)
    rejected.
  - US5BALAD shallow contour-following axes (5.4–5.5 m) retained or rejected by the stated
    source-evidence/significance rule, with the weak margin (0.2–0.9 m) reported rather than
    hidden by a global cut.
  - `basin_dx10` false axis eliminated without `DEEP_FRAC`; open/closed synthetic channel
    controls remain passing; #236 critic limits (flat-bottom pit / pit chain, NaN strip, fixed
    offsets) still reported and not worsened.
- A clear statement of where chart data do not constrain a channel (source spacing, missing
  soundings, sub-isobath depths) and what decision the rule takes there; whether the result is a
  better research candidate for later #161-style promotion, with no product/default change from
  this ticket alone.

## Constraints

- All #236 constraints apply: channels use depths and isobaths only; never use DRGARE/FAIRWY
  geometry, maintained-depth/exact-depth records, DEPARE, WALL, LAND, `d_wall`/`d_land` or control
  masks as detector input, candidate or feature. DRGARE/FAIRWY remain evaluation/control truth
  only; the do-not-label split is not a channel target.
- Keep chart/TIN vertices and depths exact; clean room and public charts/standards only; no
  resampling or smoothing of real chart geometry (AGENTS.md).
- Follow the research loop: written rule before each candidate, open/closed separation,
  independent critic; preserve the F17 closed rule unless a dated decision revises it. v12 and the
  product default (`tension`), `tools/run_battery.py` and `src/` remain unchanged; no promotion
  from this ticket alone.
- Allowed tune/dev charts stay spent as a blind reserve; `heldout/` and the spent reserve remain
  blocked unless a journal row precedes access.

## Result (2026-12-21, single-model investigation, self-review)

Mode: one agent, no independent critic context (label: **self-review**). Rule before each candidate,
measurements and replay commands: [backlog/glm/237/LEDGER.md](../glm/237/LEDGER.md). Scratch:
`tmp/landform-experiment/S237/` (ignored); scripts copied to `backlog/glm/237/`. Scorer:
`S236/axis_score.py` (unchanged). Candidate `S237/axis_prototype_237.py` (sha256 `7b2cfc59...`) =
#236 final with `DEEP_FRAC` removed and rule **R2**. It reads only `META`/`CONTOUR`/`SOUNDING`
from the sanitized chart.

**Rule R2.** For every axis section (point, normal, emitted width `w`):
1. *Source-constrained centre*: a chart sounding in the centre box `|s| <= w/2, |u| <= max(w/2, 2dx)`,
   or a *bracket* — one source isobath level `L < center_z` crossing the transverse segment on both
   sides within `|s| <= 1.5w`. Dry/negative TIN flanks (walls) never make a section constrained.
2. *Significant contrast*: TIN `margin_m > max(0.02 z_rng, 0.5 m + 0.01 depth)` (S-57 `CATZOC` A1
   depth accuracy).
3. Statuses: `supported` = 1 and 2; `weak` = 1 without 2 (no cells); unconstrained = `insufficient`
   with `source='none'` (unknown, no cells); runs of unconstrained significant sections between
   supported ones are bridged if no longer than 2 × the chart's median sounding spacing.
4. #236 hump/length/aspect gates and the cell contract apply to the R2 `supported` mask.

R1 (same rule with the CATZOC A2/B bar 1.0 m + 2%) was run first; it rejected the constructed
`shallow_real_dx10` channel because the TIN margin at the emitted width underestimates relief on
narrow channels (0.53–0.88 m measured for 1.6 m true), so the bar was lowered to A1 (R2).

**Measured (11 tune charts, pooled).**

| run | cells | P | R | IoU | corrected P/R/IoU | no-label DRGARE | AU 2281 R | FAIRWY 1698 R |
|---|---|---|---|---|---|---|---|---|
| #236 final (`DEEP_FRAC` 0.55) | 62,620 | 0.24 | 0.32 | 0.16 | 0.24/0.42/0.18 | 2,005 | 0.33 | 0.01 |
| deep0 (`DEEP_FRAC` 0) | 94,877 | 0.17 | 0.34 | 0.13 | 0.16/0.43/0.13 | 2,457 | 0.33 | 0.92 |
| R1 (A2/B bar) | 73,669 | 0.16 | 0.25 | 0.11 | 0.16/0.32/0.12 | 1,401 | 0.19 | 0.85 |
| **R2 (A1 bar)** | 85,191 | 0.15 | 0.28 | 0.11 | 0.15/0.36/0.12 | 1,681 | 0.23 | **0.90** |

Per-chart table, controls and section census: LEDGER. Validation errors, stray cells and axisless
components are 0 on every chart and control. Runtime 146 s for 11 charts (final 57 s).

**Case decisions.**
- [x] FAIRWY 1698 (`Korabel'nyy Channel`, 80 m, 4.3–5.7 m) recovered without a global depth skip:
  recall 0.90 (399/441); its sections are sounding-observed.
- [x] RU5NTL01 axis 9 (1.6 m) retained (coverage 0.92; 24/26 nearest sections sounding-supported);
  shallow sounding-observed neighbours (2.2–4.1 m) retained as well.
- [x] RU5NTL01 axis 1 rejected: no candidate axis in its wedge (every section unconstrained).
- [x] US5BALAD shallow axes decided by the stated rule, margins reported: axes 1 (0.82 m) and 8
  (0.60 m) partly retained; axes 2–7, 9–11 rejected as `weak`/`absent` (margins −0.03–0.71 m, axis
  3 0.30 m, axis 5 0.32 m, bar 0.55–0.57 m). They are source-observed, so they fail on relief, not
  on data.
- [x] `basin_dx10` false axis eliminated without `DEEP_FRAC`. Open and closed synthetic channel
  controls pass (coverage 0.94–1.00, IoU 0.78–0.94).
- [x] #236 critic limits re-measured through the real chart pipeline (`make_limit_controls.py`):
  pit chain 1 → 0 axes; NaN strip 0 cells in the strip; flat-bottom pit **still 2 false axes**
  (1,773 → 1,699 cells, not worsened); fixed-offset support unchanged (not addressed).
- [ ] Control precision is **not** restored: pooled P 0.15 vs 0.24 (final) and 0.17 (deep0).

**Answer.** Source evidence replaces the global quantile for the question asked: it keeps
observation-supported shallow channels and rejects triangulation-only shapes. On the emitted R2 axes
only 4% of TIN-positive sections are unconstrained, and 5 of 106 deep0 tune axes have no
constrained section at all. The global gate therefore mostly removed **observed natural shallow
channels** (Neva branches, a submarine valley, tidal creeks; `S237/plots/237_R2_*.png`), not
interpolation artifacts. Precision against DRGARE/FAIRWY measures maintained-vs-natural, which
depths and isobaths cannot separate, so it cannot score this rule.

**Where the chart does not constrain a channel.** A section has no sounding in the centre box and no
bracketing isobath. Typical cases are dredged areas whose depth is carried by the DRGARE record
(AU439145 2281 middle; US5BALAE axis 1) and channels shallower than the shallowest contour between
walls with no soundings (RU5NTL01 axis 1). R2 marks these sections `insufficient`/`source='none'` and
emits no cells. Cost: AU439145 recall 0.33 → 0.23 and US5BALAE 0.50 → 0.29.

**Recommendation.** R2 is a better research candidate than #236 final for keeping real channels and
rejecting artifacts. It is not promoted; v12, `tools/run_battery.py`, `src/` and the product default
`tension` are unchanged. Promotion would require an independent critic, truth for natural channels
that does not depend on DRGARE, and a triangulation-invariance check. This ticket ran none of them.
Open limits are flat-bottom pits, the fixed A1 bar without chart CATZOC, the transverse-line-only
bracket test, and ×2.5 runtime. The R1 → R2 bar change came after the tune charts had been seen
under R1.

## Session 237-2 result (2026-12-21, multi-role research)

The author asked for the research to be run properly, with executors on DeepSeek Flash from the
second OpenCode account. Roles:
- orchestrator: this agent;
- executors: rB `thr_5i8heetvf6` and rC `thr_z4khnsgmzk`, both `acp-opencode-2` /
  `opencode-go/deepseek-v4.1-flash`, open scratch `tmp/landform-experiment/F21`;
- critic: `thr_vpzij7g3bb`, `opencode-go/qwen3.8-flash`, separate scratch.

The rules were written before each candidate (`F21/AXIS_RULE_237.md`, `_rC.md`). The closed battery
was `S236/closed_controls` + `S237/closed2`, with a fresh one-shot `S237/closed3`; executors saw only
PASS/FAIL per class. Journal: [LEDGER](../glm/237/LEDGER.md) sessions 237-2. Artifacts:
`backlog/glm/237/session2/`.

**Candidate rC** (`session2/axis_prototype_rC_final.py`, sha256 `9d6d99fe...`) uses the R2 machinery
without any global depth gate. A section is supported by a depth-consistent chart sounding **or** by
a source isobath level that brackets it on both flanks, and its TIN margin must exceed the CATZOC A1
accuracy. Additional rules:
- unconstrained sections are `insufficient`;
- bridges cover gaps up to two median sounding spacings and NaN gaps along the axis;
- cells are masked to finite `z_p1`;
- the plateau-rim gate rejects flat-pit rims;
- the pit-chain gate requires centre-depth continuity between separate closed depressions;
- the compact closed-isobath-loop gate rejects closed loops with `P²/A <= 28`.

rB had added a "sounding-chain" gate. The closed battery caught it: it deleted a channel described
only by isobaths, and it "fixed" the closed flat pit only by coincidence. The failure was reproduced
on open controls (`limit_controls2`), and rC replaced the gate.

| | R2 (self-review) | rB | **rC** |
|---|---|---|---|
| pooled P / R / IoU | 0.15/0.28/0.11 | 0.15/0.28/0.11 | 0.15/0.28/0.11 |
| corrected R, no-label DRGARE | 0.36, 1,681 | 0.36, 1,681 | 0.36, 1,681 |
| AU 2281 R, runtime | 0.23, 146 s | 0.25, 62 s | 0.25, 68 s |
| FAIRWY 1698 / RU axis 9 / RU axis 1 | 0.90/0.92/0 | 0.90/0.92/0 | 0.90/0.92/0 |
| closed: channels | PASS | **FAIL** (bend) | PASS |
| closed: flat pit / pit chain / data gap | FAIL/FAIL/FAIL | PASS/FAIL/FAIL | PASS/PASS/PASS |
| fresh closed3: contour-only channel / 5-pit chain / drying-bank channel / NaN 120 m | P/F/P/P | F/F/P/P | P/P/P/P |
| fresh closed3: elongated flat pit 900×150 m | FAIL | FAIL | **FAIL** |

The critic verdict was **ACCEPT_PARTIAL**. It reproduced every number and found no leakage. Its
main finding is that elongated closed depressions with aspect above about 5–6 are emitted as
channels, because the loop gate is shape-based (`P²/A ≈ 4L/W`). This matches the orchestrator's
closed3 failure. Its other findings:
- `COMPACT_RATIO` has little slack;
- no-label DRGARE has zero slack against its bar;
- the source census is circular, being the gate's own labels;
- the code has dead flags.

Answer after session 2: rC replaces R2 as the #237 research candidate. Every case decision and tune
number is kept, and it additionally rejects pit chains and flat pits and handles contour-only
channels and data gaps on unseen variants. Still open:
- elongated closed depressions;
- the stretch targets (AU 2281 recall 0.25 < 0.30, P 0.15 < 0.17).

Not promoted: v12, `tools/run_battery.py`, `src/` and the product default are unchanged. Next check:
a topological closedness test (bracketing level is an open tongue rather than a closed ring, at any
aspect), validated on the elongated pit and on a real channel inside a closed deeper contour,
followed by a fresh closed variant.

## Session 237-3 result (2026-12-21, multi-role research, rounds rD–rJ)

Roles:
- orchestrator: this agent;
- executors: three per round, `acp-opencode-2` / `opencode-go/deepseek-v4.1-flash`, sandboxed
  scratches `F23`…`F29`;
- battery generator: a separate agent working from a written class specification;
- critics: rE and rG, `qwen3.8-flash`.

Journal: [LEDGER](../glm/237/LEDGER.md). Artifacts: `backlog/glm/237/session3/` (spec, addenda
rD–rJ, prompts, generators and validators, candidates, critic reports, logs).

**What changed in the method of the research itself:**
- **Written class spec.** `CLASS_SPEC_237.md` defines the classes:
  - positives P1–P5: channel, isobath-only channel, shallow narrow channel, channel crossed by a
    missing-depth band, sounding-only channel;
  - negatives N1–N4: basin/flat, closed flat pit, smooth closed elongated depression, pit chain.

  A channel is open at least at one end and is at least 6 widths long.
- **Mislabelled older controls corrected.** Most pre-spec synthetic channels were closed at both
  ends, so by that definition they were closed depressions. They were regenerated as `*_os`.
- **Closed sets from the generator.** `closed_v3`/`closed_v4` are built by the generator, with a
  validator and a judge selftest (truth oracle plus mutations). Executors saw only per-class
  PASS/FAIL. Each closed failure was first reproduced on open controls.
- **Withdrawn claims.**
  - The session-2 claim that rC passes the closed classes is withdrawn: on spec-consistent sets rC
    fails N2–N4.
  - The interim rE2 winner is withdrawn.

**Winner rI3** (`session3/candidates/axis_prototype_rI3_final.py`, sha256 `0a03cbef...`). It extends rC
with class-based gates, each at the CATZOC A1 bar T:
- end-openness (closed-wall) test with a centre-rise condition;
- closed-pit aspect gate;
- pit-chain return rule;
- contour-free closed-pit rejection;
- a detrended sounding-only axis and width estimator for channels without nearby isobaths.

| | rC | rI3 |
|---|---|---|
| open/consistent synthetic scenes | 59/79 | 77/79 |
| closed_v4: failing classes | N2 N3 N4 P1 P3 P4 P5 | P1 P4 P5 |
| closed_v4: false-axis / lost-channel scenes | 6 / 7 | 0 / 4 |
| **final_blind4 (once)**: failing classes | N2 N3 N4 P1 P3 P4 P5 | P1 P3 P4 P5 |
| final_blind4: false-axis / lost-channel scenes | 5/12 / 8/15 | **0/12 / 6/15** (subset of rC) |
| 11 real charts: P / R / corrected R / no-label DRGARE / FAIRWY 1698 | .15/.28/.36/1,681/.90 | identical |

Limits and open defects:
- **Synthetic-only gain** (rG critic F6): on the 11 real tune charts every post-rC change is
  bit-identical.
- **Positive classes still partly lost:** P1, P3, P4 and P5 have centre or coverage failures. Those
  scenes are also lost by rC.
- **Curved sounding-only channels are not observable on our synthetic charts.** The
  `grid_to_chart` sounding selection leaves 2–4 bed soundings, so those targets were withdrawn.
  A fair test needs bed-sampling soundings.
- **New defect.** With dense soundings (`limit_controls10b`), a bent closed smooth trough is
  emitted.
- **No independent critic on rI3.** The OpenCode monthly budget was spent, and rJ1/rJ3 were
  stopped.

Not promoted: v12, `tools/run_battery.py`, `src/` and product defaults unchanged.
