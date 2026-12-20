# CRITIC_REPORT_rC — independent review of `axis_prototype.py` (sha 9d6d99fe…) for #237 rC

Reviewer: independent critic, session 237-2. 40-minute budget. Candidate read, run, and probed only
inside this scratch. Replay commands below are relative to this directory.

## Verdict: **ACCEPT_PARTIAL**

The headline numbers reproduce exactly, there is no forbidden-input leakage, and the new gates are
class-motivated and robust on the provided open suites. Accepted with the measured limitations
below (findings 1–3 are class-gap risks the promotion decision should weigh; findings 4–8 are
hygiene/circularity notes).

## Reproduced numbers (item 4)

All replays match the orchestrator logs `rC1_*.log` bit-for-bit (runtime jitter only):

| item | orchestrator | critic replay |
|---|---|---|
| pooled tune cells/int | 85,967 / 13,163 | 85,967 / 13,163 |
| pooled P / R / IoU | .15 / .28 / .11 | .15 / .28 / .11 |
| corrected P / R / IoU | .15 / .36 / .12 | .15 / .36 / .12 |
| no-label DRGARE | 1,681 / 9,953 | 1,681 / 9,953 |
| FAIRWY 1698 recall | 0.90 | 0.90 (case_eval json identical) |
| axis9_real / axis1_artifact / axis18 | 0.92 / 0.00 / 0.91 | 0.92 / 0.00 / 0.91 |
| open controls | straight .94, rot30 .84, bend .84, branch .80 (2 ax), wide .94; basin/flat 0 | identical |
| limit_controls | shallow_real IoU .66 kept; flat_pit/pit_chain/wall/quay 0; nan_strip 1 ax IoU .89 | identical |
| limit_controls2 | o2_contour 1 ax IoU .89 cov 1.00; flatpit_snd 0; pitchain 0; nanoblique 2 ax IoU .76 | identical |
| NaN cells | 0 (`nan_strip` 987 NaN, `o2_nanoblique` 966, `o2_contour` 655) | 0 everywhere |
| runtime | 68.1 s total | ~69 s; 0 validation errors/stray/axisless all 11 charts |

Replay: `python3 axis_eval.py --classifier axis_prototype.py --mode tune` (and the modes in the
brief); diff of my `critic_tune.log` vs `rC1_tune.log` shows only per-chart seconds ±0.1.

## Leakage / forbidden inputs (item 2) — clean

- `detect` reads only `feat['z_p1']`, `scene[dx,x0,y0,chart]` (grep of all `feat[`/`scene[` uses,
  lines 823–843). `_load_sources` parses META/CONTOUR/SOUNDING and **stops at any other keyword**
  (line 673–675), so DRGARE/FAIRWY/DEPARE/WALL/LAND in a real chart file are not reachable.
- No scene/chart/rcid literals (grep for `1698|439145|4.3|5.7|2281|au439145|ru5ntl…` → none), no
  per-chart overrides, no control-mask access. Only numpy+stdlib.
- No absolute-depth quantile gate. One chart-wide statistic exists: `z_rng = p95−p5` of the TIN
  (line 158) enters ridge significance `R_MIN` and section threshold `T = max(0.02·z_rng, 0.5 m +
  1%·depth)` — it scales required *relief*, never rejects a section for its own absolute depth
  (finding 4 for the residual design question).

## Findings with measurements

1. **Elongated closed depressions are emitted as channels** (false-channel direction of the
   compact-isobath gate). Probe `critic_probe.py` / `critic_probe2.py` (run:
   `python3 critic_probe2.py`): a smooth closed depression, ~900 m long —
   - halfwidth 55 m (aspect ≈6): **1 axis, 601 cells**; bracket loops P²/A = 28.8 / 33.2 ≥ 28 → not
     compact.
   - halfwidth 40 m (aspect ≈11): **1 axis, 395 cells**; loops P²/A = 35.9 / 41.7.
   - halfwidth 110 m (aspect ≈4): rejected; loops 19.7–21.7.
   The gate rejects *round* pits but structurally passes any closed depression narrower than about
   length/7, because stadium-shaped loops have P²/A ≈ 4·(L/W). Nothing else catches it: hump
   (constant-depth run), plateau-rim (V-shaped floor), continuity (single supported run) all stayed
   silent; floor soundings make every section `supported`. RESULTS flags "aspect far above 4.5" —
   measured, the true boundary is already at aspect ~5–6 for a 900 m pit, and *narrower* pits are
   *more* immune. The battery's "closed flat-bottom pit" class passed, so closed elongated
   non-flat pits appear untested; recommend the orchestrator probe its closed battery with a
   narrow-pit variant before promotion.
2. **COMPACT_RATIO=28 has <25% margin on the pit side, ample margin on the channel side.** Probe
   `critic_sens.py` (run: `python3 critic_sens.py`): COMPACT_RATIO=21 → `o2_flatpit_snd_dx12` emits
   1 axis / 2,873 cells (record's own loop range 12.6–22.4 straddles the threshold); =35 → all open
   channels and all six control suites unchanged (my P1 dumbbell channel sat at P²/A=29.6, only
   1.6 above 28 — a real channel between large close basins is within +25% of deletion, consistent
   with finding 1's regime boundary). All other perturbed knobs (±25% `SND_WIN`, −25% `BRACKET_W`,
   +25% `HUMP_FRAC`, −25% `Z_MARGIN_FRAC`) leave every open/limit/limit2 scene's axes and cells
   identical — named-case results are not knife-edge on those.
3. **No-label DRGARE = 1,681 is exactly the bar with zero margin**, and the rC edits were chosen to
   be tune-neutral (cells 85,966→85,967, pooled metrics unchanged from rB). This is consistent and
   honest, but means target 4 cannot improve without breaking the bar, and any future widening of
   support (e.g. the −25% zmargin variant, which converts weak→supported and emits cells) pushes
   over. Recorded by the candidate; flagged here as a hard coupling of the candidate to the bar
   derived from R2's own run.
4. **Chart-wide `z_rng` acts as a significance floor** (`T ≥ 0.02·z_rng`, and `R_MIN` normalizes by
   it). Not a gate on absolute depth, but in a chart whose overall depth range is large, a fully
   observed real channel whose local TIN margin is below 2% of the chart range degrades to
   `weak`/no cells. The A1 term (0.5 m + 1% depth) is documented; the 0.02·z_rng floor is a
   scale-derived constant with no published source — inherited from #236/R2, unchanged.
5. **Dead/misleading constants**: `REQUIRE_SOUNDING = True` (line 71) is defined but referenced
   nowhere — rC removed the sounding-chain gate but left the flag claiming it is on, contradicting
   the docstring and RESULTS change #1. `_section_source` accepts `left_z`/`right_z` and never uses
   them (lines 693–697). Contract fields and validation are otherwise clean (0 errors reproduced).
6. **Census circularity**: the reported per-section "observed by soundings / by isobath geometry"
   census is the gate's own internal status labels, not an independent measurement — it can show
   96% support for a wrong axis (finding 1's probe axis was `supported/sounding` on 44 of 58
   sections). Independent evidence remains the mask-based FAIRWY/DRGARE recall and the case labels.
   Also, `case_eval.py` reference axes are #236-deep0 candidate axes (self-declared in the file
   header), so coverage measures agreement with a prior candidate; FAIRWY recall (mask-based)
   carries the non-circular weight and reproduces at 0.90.
7. **In-path `bridged` cells use the chart-wide median sounding spacing** `s_snd` (BRIDGE_SND=2.0):
   on a sparse-sounding chart, `2·s_snd` can be long, converting an unobserved TIN wedge interior
   between two supported banks into `supported/bridged` **with cells**. The named artifact
   (`ru5ntl01_axis1`) stays 0.00, so this did not fire on the known wedge; untested by any open
   control. Inherited from R2.
8. **Cross-axis NaN bridging joins any two aligned fragments** (BRIDGE_GAP_COS=0.8, gap ≤4 widths)
   into one axis polyline across unknown terrain, even between two *different* channels that happen
   to face each other across a gap. Cells stay off NaN (nan_check 0 reproduced) and bridge sections
   over NaN are `insufficient`, so the claim stays honest, but the emitted `points` geometry is an
   extrapolation the chart does not constrain.

## Counterexample probes — outcomes (item 1 semantics)

| probe | truth | result |
|---|---|---|
| P1 dumbbell: straight channel 400 m between two r=130 basins, all soundings | channel | kept (1 axis, 929 cells; loop P²/A 29.6 — 1.6 above the deletion line, see finding 2) |
| P1b short dumbbell (basins r=150, 120 m apart) | channel | kept (bracket components merged/open at these levels; compact gate did not fire) |
| P2 closed elongated pit (aspect ~5.5–6) | not a channel | **false axis emitted** (finding 1) |
| P3 real channel with 4.2 m sill between 9 m lobes | channel | kept (continuity gate requires a measured *bank-level return*; a sill that is still a trough does not trigger it — matches class meaning) |
| P4 channel with compact closed pothole loop mid-axis (13.4) | channel | kept ("every-loop-compact" semantics protects it) |
| channel inside a closed deeper contour / dredged with no soundings | — | protected if any bracket loop is open; deleted only when *all* bracket loops are closed & compact (then it is topographically a pit at ≤28 P²/A); a dredged channel whose evidence is DEPARE-only returns `insufficient` by design (DEPARE forbidden) — honest unknown, not silent success. |

## Overfitting assessment (item 5)

rC's own gate ablation (RESULTS) is credible and consistent with my independent
COMPACT_RATIO/−25% runs: compact and continuity gates each alone reject both pit-chain scenes;
compact alone rejects `o2_flatpit_snd`; plateau alone rejects `flat_pit`; no open channel loses an
axis when either gate is disabled. The candidate did not tune thresholds *on* the open limits2
scenes to gain metrics (metrics are unchanged vs rB); the risk is the reverse — the gates are
placed with the *minimum* change that keeps rB's 1,681 cells, leaving the class boundaries of
findings 1–2 inside the untested middle ground.

## Limits of this review

Closed battery results are the orchestrator's; my probe grid was dx=10 m, smooth analytic fields
(not true TIN triangulation wedges), and the P1b dumbbell loops degenerated to open components,
so the compact-gate channel-deletion direction is bracketed (kept at 29.6, deleted <28) rather than
demonstrated end-to-end on a real chart. Tune-mode pooled numbers reproduced; per-axis US5BALAD
decisions reproduced from case_eval exactly.

## Verdict

**ACCEPT_PARTIAL** — method and measurements stand; promote only with (a) the elongated-closed-pit
gap (finding 1) either probed on the orchestrator's closed battery variants or recorded as a
measured class limit, (b) the zero-margin no-label bar (finding 3) and COMPACT_RATIO sensitivity
(finding 2) carried forward as known fragilities, and (c) the dead `REQUIRE_SOUNDING` constant
removed (finding 5).
