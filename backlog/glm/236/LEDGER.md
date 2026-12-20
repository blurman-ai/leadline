# LEDGER — #236 channel axis from depths and isobaths only

- Mode: **multi-role research** (orchestrator owns question, rule, verification, verdict; separate
  bb child executor writes the candidate in an open scratch; independent bb child critic audits the
  stable result). No `src/` or product-default change.
- Ticket: [backlog/wip/236_channel_axis_terrain_only.md](../../wip/236_channel_axis_terrain_only.md).
- Start: 2026-12-20; multi-role session 236-1. Orchestrator thread `thr_yvcym79rua`.
- Open scratch: `tmp/landform-experiment/F20` (copy of open tune charts/TSVs/control masks + F19
  reference; charts sanitized to `META`/`CONTOUR`/`SOUNDING` only, no DEPARE/WALL/LAND).
  Orchestrator instruments: `tmp/landform-experiment/S236/`. Closed controls:
  `tmp/landform-experiment/S236/closed_controls` (never copied to executor/critic scratch).
- Baseline research prototype remains v12 = `F17/rA14/prototype.py`, sha256 `ac56c08a...`;
  `tools/run_battery.py` default unchanged. F19 chart-1 v0: AU439145 precision 0.61 / recall 0.70 /
  IoU 0.48, small DRGARE 692/693/1606 missed, in-sample terrain-feature logistic + mask closing.

## Rule (written before any candidate)

### Question and output contract

Using only chart depths and isobaths (TIN P1 depth `z_p1`, contour/isobath-derived fields and
soundings), can a channel be represented axis-first on real ENC charts: an ordered centreline
(axis), a full corridor width in metres at each axis point, cross-section depth evidence at each
point, and corridor cells derived only from those axes? The candidate owns the method, thresholds,
and axis/width definition, but must state them mathematically in `axis_prototype.py` / `RESULTS.md`.
DRGARE/FAIRWY masks are evaluation/control truth only: never detector input, feature, candidate,
label, or output control; no chart DEPARE (including `zmin == zmax` records), WALL or LAND geometry.

`axis_prototype.py` in the scratch exposes `detect(feat, scene) -> result`:

- `feat`: dict of 2-D arrays `(ny, nx)` from a `regions_bench` TSV, with `d_wall` and `d_land`
  removed. Allowed fields are terrain/isobath/sounding fields (`z_p1`, `grad_mag`, curvature,
  corridor/feature/flow/merge fields, contour skeleton/chain/bracket fields, sounding
  density/plane RMS, coordinates `i,j,x,y`). `scene`: `ny, nx, dx, x0, y0, chart, name`; `chart` is
  a sanitized `.chart` containing only `META`, `CONTOUR`, `SOUNDING`.
- `result['axes']`: list of axis dicts. Each has `points` (ordered `N x 2` world `x,y` metres,
  `N >= 2`), `width_m` (length `N`, finite positive full corridor width in metres), and `evidence`
  (length `N`, one dict per point with required keys `status`, `margin_m`, `center_z`, `left_z`,
  `right_z`, `relief_m`, `n_samples`).
- `result['cells']`: bool array `(ny, nx)`, union of corridors around emitted axes only. Every
  predicted cell must lie within the corridor implied by an axis sample (`width_m/2` plus grid
  tolerance); cells over `absent`/`insufficient` sections must not be emitted; every connected
  component of `cells` must belong to an axis (axisless components = 0).
- `status` in `supported | weak | absent | insufficient`; `margin_m = center_z - max(left_z, right_z)`
  (positive only when the axis is deeper than BOTH flanks); `relief_m = center_z - min(left_z,
  right_z)`; missing/too-few depth samples are `insufficient`, never silent success. Candidate
  thresholds must be in chart-data units (dx, sounding spacing, depth range/dx) and documented; no
  scene/chart/rcid literals or per-chart overrides.
- Parameters must generalize: no constants fitted to an individual chart or control. Report
  rejected variants and causes; keep one evolving `axis_prototype.py` and `RESULTS.md`.

### Written targets and bars (not a promotion decision)

Primary open chart **AU439145** (control DRGARE 692/693/1606/2281; 2281 = 15,497 cells, 14.3 km x
434 m, `tune` union 15,706 cells; baseline terrain-only v12 recall 0.08, and old terrain-only
detector 0.13/0.08/0.05; F19 v0 in-sample .70/.61/.48):

1. Emit a clean axis-first result with corridor overlap `precision >= 0.35`, `recall >= 0.35`,
   `IoU >= 0.20` on the AU439145 tune union (stretch `0.50/0.50`; report 2281 and each small
   feature separately, small-feature misses are reported, not hidden). Hard anti-flood floor:
   precision >= 0.25.
2. At least 50% of emitted axis length inside the AU439145 tune control is independently
   supported (center deeper than both flanks by more than `max(0.25 m, 0.02 * chart z_p5-z_p95)`
   at the emitted width); report independent support inside vs outside control, gaps
   (`unsupported_inside_m`), extensions (`supported_outside_m`, `unsupported_outside_m`), median
   `margin_m`, and control chord centre offset/width ratio. Do not claim an axis where the depth
   profile does not support it; an honest break/unsupported section is a valid answer.
3. All 11 allowed tune charts are measured and reported per chart and pooled (original and
   corrected corridor-valid split): precision/recall/IoU, no-label DRGARE predicted cells <=
   terrain-only v12 baseline 827 total (and no-label split is not a target), runtime per chart.
4. Open synthetic controls in `F20/axis_controls_open` (`straight_dx10`, `rot30_dx10`,
   `bend_dx10`, `branch_dx10`, `straight_dx20_wide`, `basin_dx10`, `flat_dx10`): for every truth
   axis, control-centerline coverage >= 0.80 within `max(2*dx, 0.25*truth_width)`, mean centre
   distance <= `max(2*dx, 0.3*truth_width)`, median width ratio in [0.5, 2.0], mask IoU >= 0.40;
   no-channel `basin_dx10`/`flat_dx10` emit 0 cells and 0 axes. Controls are diagnostic; closed
   synthetic variants (orchestrator-only, different dx/rotation/bend/branch) are the independent
   transfer check and must pass the same class of checks.
5. Contract: validation errors = 0, stray cells from axis = 0, axisless components = 0; no
   forbidden-input reads (source check + run with control masks absent and sanitized charts).
   Open regression status: v12, `tools/run_battery.py`, `src/` untouched; F17 closed rule preserved
   (no promotion/default change from this ticket). Report if any target is missed; negative/partial
   measured answers are acceptable and recorded.

### Rival explanations and predictions (before running)

- **R1 (isobath/TIN trough + continuity):** candidate axes from depth/isobath valley or
  skeleton/ridge fields plus both-flank profile evidence recover DRGARE 2281 on most of its length,
  with breaks where the axis lacks depth support (expected middle section around y ≈ 65.5–69.1 km,
  where cross-profiles show little centre-vs-flank trough).
- **R2 (mask-only sufficiency):** a terrain-only per-cell mask plus post-hoc skeleton is enough;
  if axis-first emits fewer supported cells or loses connectivity vs the F19 v0 cell mask, method
  failure rather than absent depth contrast is indicated.
- **R3 (control outline leak):** any candidate reading masks/DEPARE/rcid strings or tuned to
  control outlines gets rejected by source/absence checks and fails synthetic rotation/dx controls.
- **R4 (basin/no-channel false axis):** local ridge/depth-anomaly detectors emit axes in broad
  basin/flat controls unless width/profile evidence is bounded on both sides; expected first
  failure to watch on `basin`/`flat`.
- Expect narrow/fragmented axes or unsupported middle sections on sparse charts; controls should
  show whether the machinery works when a channel and depth contrast exist before judging transfer.

## 2026-12-20 — instruments, rule written, executor launched

- Open scratch `F20` prepared from open `F18/rA` tune charts/TSVs/control masks + `F19` reference;
  all charts in the scratch sanitized to `META`/`CONTOUR`/`SOUNDING` only; `d_wall`/`d_land` removed
  by the scorer interface. No heldout/S226/reserve/closed material copied.
- Open controls `F20/axis_controls_open` and closed controls `S236/closed_controls` generated by the
  orchestrator (`F20/axis_eval.py` = open scorer; `S236/axis_score.py` = orchestrator copy): analytic
  channel axes/widths for straight, rotated, bend, branch and dx/width variants plus basin/flat
  no-channel controls; charts sanitized; truth masks/axes only for scoring.
- Rule and targets written in this ledger and `F20/AXIS_RULE.md` before any candidate.
- Executor rA launched as bb child thread `thr_qfns5m3a2g` (`acp-opencode-2`,
  `opencode-go/deepseek-v4.1-flash`, open environment path `F20`, prompt
  `S236/prompt_executor_rA.md`), wall-clock stop scheduled for 2026-12-20 ~16:35 MSK.
- Scorer self-test/mutation set (`S236/test_axis_score.py`) run on closed controls: truth-derived
  axes pass (coverage 1.00, width ratio 1.00, no-channel 0), shifted axis caught (coverage 0.00,
  mean distance 95 m), quarter-width thin axis caught (width ratio 0.25, section support 0.01),
  no-axis cell blob caught (stray cells > 0), basin false axis caught (cells > 0); failures 0.

## 2026-12-20 — executor rA result and orchestrator verification

- Executor `thr_qfns5m3a2g` (open scratch `F20`, 31 min first run + 10 min hardening) produced
  `F20/axis_prototype.py` sha256 `a44dbe90c45d93cd27d87d71b1a54ae9bc2027ab11e39bbcb721faf2cec82128`
  (`S236/candidate_rA/axis_prototype_final.py`); `F20/RESULTS.md` is the method/version record.
- Method (uses only `z_p1` and `dx/x0/y0`; stdlib + numpy, no I/O): scale-space Gaussian-Hessian
  depth-ridge response (`sigma = k*dx`, line factor suppresses round basins), non-max suppression,
  graph-diameter path decomposition into ordered axes, half-depth flank-crossing width refinement
  (growth capped 1.15*w0), bank-crossing recentre, raw-depth per-section evidence/status
  (`margin_m = center - max(left,right)`, `supported/weak/absent/insufficient`), axis gates
  (supported length >=8dx, >=1.2*median width, depth-range gate `p50+0.55*(p95-p50)`, longitudinal
  hump gate `hump <= 0.50*median relief`), rectangular corridor strips around supported runs only,
  boundary clip to supported-axis corridor and axisless-component cleanup.
- Orchestrator independent scorer (`S236/axis_score.py`, control masks masked to finite/wet cells)
  reproduced all executor open numbers: AU439145 nCh 17,646, intersection 5,157, P 0.29, R 0.33,
  IoU 0.18; per feature 2281 5,142/15,497 (0.33), 1606 15/71 (0.21), 693/692 0; 10 axes; 15 s.
  Written 0.35/0.35/0.20 target missed (precision hard floor 0.25 met). AU section evidence:
  83.2% of emitted axis length inside control independently supported (5,534/6,648 m; median
  margin +2.54 m); outside extension 11,244 m supported / 6,518 m unsupported; control chord
  centre offset median 125 m, width ratio median 1.05 (p10 0.61, p90 2.50); candidate-vs-independent
  section-margin correlation 0.998 over 1,244 sections inside/outside; validation errors 0, stray
  cells 0, axisless components 0, cells over unsupported-axis 0. Full 11-chart tune (valid-mask
  union): nCh 62,620, original tune 46,228 / int 14,936 / P 0.24 / R 0.32 / IoU 0.16; corrected
  tune 35,590 / P 0.24 / R 0.42 / IoU 0.18; no-label DRGARE predicted 2,005/9,953 (target <=827
  missed; 1,101 au5has01 + 599 AU + 305 us5balae; baseline terrain-only v12 was 827). Only
  AU439145 (P/R 0.29/0.33), NO3B1208 (0.55/0.42), US5BALAD (0.68/0.94), US5BALAE (0.14/0.51) carry
  overlap; other 7 charts zero/near zero; small 692/693 missed. Per-chart geometry stray=0,
  axisless=0, over-unsupported=0 on all 11; no validation errors.
- Open synthetic controls (`F20/axis_controls_open`): all targets met; channel controls
  straight/rot30/bend/branch/wide-dx20 have axis coverage 0.97-1.00, mean centre distance 0.9-7.9 m,
  width ratio 0.93-1.01, mask IoU 0.77-0.94; basin/flat 0 axes / 0 cells; stray/axisless 0.
- Closed synthetic controls (orchestrator-only `S236/closed_controls`, generated before the
  candidate; not visible to executor): first pass found a real transfer failure — channel bend/
  branch/rot45-dx15 passed (coverage 0.94-1.00, dmean 2.9-7.9 m, width ratio 0.95-0.97, IoU
  0.78-0.80), flat passed, but `closed_basin_dx12` emitted 1 false axis / 2,747 cells (length
  1,343 m, 90% profile-supported) — an elongated smooth basin is not a channel. Per protocol only
  the per-class FAIL summary was sent to the executor; it reproduced broad/elliptical basin false
  axes on open constructed controls (ratio 2.1-9.9 vs channels/AU <=0.04) and added the hump gate.
  Recheck on the frozen closed set: all 5 closed controls pass (basin/flat 0/0; channels unchanged:
  bend IoU 0.80, branch 0.78, rot45-dx15 0.80; stray/axisless/over-unsupported 0), and open controls
  remain passing.
- Input/integrity audit: only new prototype/RESULTS/eval JSONs written in F20; tune manifest,
  TSVs and control inputs unchanged and identical to pre-run source; chart inputs sanitized
  `META/CONTOUR/SOUNDING` only; candidate source imports only stdlib + numpy, has no file/IO or
  control-mask/geometry reads, no chart/rcid literals; v12 (`F17/rA14/prototype.py` sha
  `ac56c08a...`) and `tools/run_battery.py` untouched; open regression status unchanged (no product
  or v12 edit; F17 closed rule preserved). Scorer self-test/mutation log
  `S236/test_axis_score.log`: truth-derived controls pass and shifted axis / quarter-width /
  wider-axis / basin false axis / axisless cell blob are caught; failures 0.
- Limits: depth-only ridge axis cannot separate maintained DRGARE/FAIRWY channels from natural
  deeper channels/lateral extensions; width cap under/over-estimates wide/narrow sections (p10-p90
  ratio 0.61-2.50); depth-range gate rejects shallow dredged channels relative to a deep chart;
  small/shallow features below scale/resolution are missed; no-label DRGARE budget missed.
  Recommendation: **do not replace v12 from #236 alone** (no promotion/default change); keep as a
  research prototype/candidate with limits, next checks in `F20/RESULTS.md`.

## 2026-12-20 — independent critic rA: ACCEPT_PARTIAL; adjudication

- Critic `thr_c89uh87526` (`opencode-go/qwen3.8-flash`, separate scratch `F20_critic`, report
  `S236/critic_reports/CRITIC_REPORT_rA.md`) independently verified candidate hash, source/clean
  interface, determinism, input integrity, target honesty, and reproduced all open numbers with
  the final scorer. Verdict **ACCEPT_PARTIAL**, no leakage found.
- Confirmed findings (orchestrator reran `critic_synth.py`, log `S236/critic_synth_orch_rerun.txt`):
  * The "independent support" metric is width-relative and uses the same profile offsets as the
    candidate evidence; candidate/scorer margin correlation is 0.998 (841/843 supported agree).
    With fixed flanks ±60–100 m support on AU drops 0.68 -> 0.07; 6/10 AU axes saturate at the
    width cap 556.6 m. High width-relative support is scorer-formula consistency at the emitted
    width, not independent proof of a dredged channel; JP charts can show 0.89–0.99 support with
    zero DRGARE overlap.
  * False axes remain for a closed flat-bottomed pit (rx 800 / ry 250 m, gentle rim) -> 1 axis,
    1,010 cells, and for a chain of four separate round pits -> 1 axis, 1,481 cells. The v7 hump
    gate assumes a longitudinal depth maximum; flat-floored basins/dredged pits have none, and
    near-rim sections look trough-like at 0.75–1.5w. Pit chains need separation on unsupported
    inter-pit valleys.
  * A 60 m all-NaN strip across a channel is crossed silently (insufficient=0, cells over the
    hole): profile group medians use whatever finite samples remain; the contract's "few finite
    samples" wording lacked a minimum-count/contiguity rule.
  * Axis centring offset vs AU control chord median 125 m at width ~556 m on asymmetric wide
    sections: the emitted line is a depth-ridge line, not always corridor centreline.
  * Width censoring at max scale (AU >~500 m, general caps) and small/shallow cuts below
    scale-space/DEEP_FRAC gates are transfer boundaries; the open control suite lacked flat-bottom
    pits, pit chains, NaN gap bands and shallow cuts (the cases that failed).
  * Cosmetic: `F20/RESULTS.md` has one stale v6 2281 count 5150 vs final 5142; total numbers right.
- Adjudication: none of the open/closed measured claims is retracted; the verdict and limits are
  recorded on the ticket and in DECISIONS/STATUS. The candidate is **not promoted**; v12 remains
  research prototype, `tools/run_battery.py` default and `src/` unchanged. Open next checks:
  closedness/rim gate for flat-bottom pits, pit-chain split, minimum finite samples + contiguity
  (no silent gap crossing), censored-width reporting, fixed-offset support alongside width-relative
  support in the scorer, then add those synthetics to the battery before another promotion attempt.
