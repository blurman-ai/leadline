# LEDGER — #237 source depth/isobath evidence for channel axes (replace `DEEP_FRAC`)

- Mode: **single-model investigation** (one agent owns question, candidate and check; verdict is
  **self-review**, no independent critic context was run). No `src/`, v12, `tools/run_battery.py`
  or product-default change.
- Ticket: [backlog/wip/237_channel_evidence_from_depths_and_isobaths.md](../../wip/237_channel_evidence_from_depths_and_isobaths.md).
- Start: 2026-12-21. Scratch: `tmp/landform-experiment/S237/` (ignored by git; scripts copied into
  this directory at the end). Scorer: `S236/axis_score.py` (unchanged, #236 orchestrator scorer).
  Data: the 11 allowed tune charts `F20/F18/rA/tune`, open controls `F20/axis_controls_open`,
  closed controls `S236/closed_controls`. No `heldout/` or spent-reserve access.
- Baselines: #236 final (`S236/candidate_rA/axis_prototype_final.py`, `DEEP_FRAC = 0.55`) and the
  diagnostic `axis_prototype_deep0.py` (`DEEP_FRAC = 0`).

## 2026-12-21 — evidence before the rule (diagnostic, not a candidate)

`S237/diag_axes.py` runs deep0 on all tune charts and controls and, for every emitted axis sample
(point p, tangent t, normal n, emitted width w), reads only the sanitized chart (`SOUNDING`,
`CONTOUR`): chart soundings in the centre box `|s| <= w/2, |u| <= max(w/2, 2 dx)`; source isobath
crossings of the transverse segment `|s| <= 1.5 w`; "bracket" = the same source level `L <
center_z` crosses on both sides. Output `S237/diag_axes_axis_prototype_deep0.txt`.

Observations (fraction of TIN-positive sections with a sounding-observed centre or a bracket):
- RU5NTL01 axis 1 (artifact): **0.00** (no sounding, no crossing in any section).
- RU5NTL01 axis 9 (real 1.6 m waterway): **1.00** (sounding-observed; 0.02 sections have an isobath
  crossing; bank contrast comes from the TIN, i.e. quay walls).
- RU5NTL01 axis 18 (FAIRWY 1698, 91% of samples inside): **1.00**, median margin 2.23 m.
- Synthetic channels: centre soundings rare (0.00–0.25), brackets 0.88–1.00 (the contour tongue
  is the source evidence).
- `basin_dx10` false axis: no centre sounding, bracket 0.62, median TIN margin **0.82 m** at
  `center_z` 11.65 m (it lies on the basin flank, not the bottom).
- US5BALAD shallow axes 1–11: observed (0.45–1.00) but median margins 0.12–0.82 m.
- AU439145 axes 0/2/19/23 (0.95/0/0/0.69 inside no-label DRGARE): 0.00–0.04 — dredged areas whose
  depth is carried by the DRGARE record, not by soundings, are unobserved in depths/isobaths.

Reading: "source-constrained centre" separates the named artifact from the named real shallow
channels; it does not by itself reject the basin flank or weak shelf lows. A depth-contrast
significance bar is the second, independent condition.

## Rule R1 (written before the candidate `S237/axis_prototype_237.py`)

Detector machinery = #236 final with `DEEP_FRAC` removed (no global depth quantile). Per axis
sample k (after the #236 width/recentre/evidence step):

1. **Source-constrained centre `C_k`**: at least one chart sounding in the centre box
   `|s| <= w_k/2, |u| <= a_k`, `a_k = max(w_k/2, 2 dx)`; **or** a bracket: one source isobath level
   `L < center_z_k` crosses the transverse segment on both sides within `|s| <= 1.5 w_k`.
   Dry/negative TIN flank values (walls) count as banks only through the TIN margin; they never make
   a section constrained (a section between walls with no sounding and no bracket is unconstrained).
2. **Significant contrast `S_k`**: `margin_m > T_k`, `T_k = max(Z_MARGIN_FRAC * z_rng,
   1.0 m + 0.02 * max(center_z_k, 0))`. The second term is the CATZOC A2/B depth accuracy
   (IHO S-57 Ed. 3.1 Appendix A, `M_QUAL.CATZOC`; IHO S-67): a centre-over-bank contrast below the
   accuracy of a surveyed charted depth is not evidence of a channel. This is a measurement-accuracy
   bar, not a claim about interpolation confidence.
3. **Status**: `supported` if `C_k & S_k`; `weak` if `C_k & 0 < margin <= T_k` (reported, no
   cells); `insufficient` if not `C_k` (unconstrained: treated as unknown, no cells; evidence carries
   `source='none'`) or no depth samples; `absent` if `margin <= 0`.
4. **Bridging along the axis**: a run of unconstrained sections with `margin > T` between two
   supported sections becomes `supported` (`source='bridged'`) if its length is
   `<= 2 * s_snd`, where `s_snd` is the chart median sounding nearest-neighbour distance (one missed
   observation on each side of the gap).
5. Hump, length and aspect gates of #236 apply to the R1 `supported` mask; cells only over
   supported runs (#236 contract).

Ablation, declared now: **R1-nosig** = steps 1, 3, 4 with `T_k = Z_MARGIN_FRAC * z_rng` (#236
tolerance), and `weak` also emitting cells as in #236. It isolates what the source constraint
alone does.

Predictions (check soundings): FAIRWY 1698 recall >= 0.80 under R1; RU5NTL01 axis 9 kept, axis 1
dropped under both; `basin_dx10` 0 axes under R1, still a false axis under R1-nosig; open/closed
synthetic channels pass both; pooled predicted cells below deep0 (94,877), precision between deep0
(0.17) and final (0.24) or better; no-label DRGARE below deep0 (2,457). If R1 precision falls below
0.17 the source constraint is not the missing discriminator and the ticket answer is negative.

## 2026-12-21 — R1 results (scorer `S236/axis_score.py`, logs `S237/orch_R1*_{tune,open,closed}.log`)

| run | pooled nCh | P | R | IoU | corr P/R/IoU | no-label DRGARE | AU 2281 rec | FAIRWY 1698 rec | open+closed controls |
|---|---|---|---|---|---|---|---|---|---|
| #236 final (`DEEP_FRAC` 0.55) | 62,620 | 0.24 | 0.32 | 0.16 | 0.24/0.42/0.18 | 2,005 | 0.33 | 0.01 | pass |
| deep0 (`DEEP_FRAC` 0) | 94,877 | 0.17 | 0.34 | 0.13 | 0.16/0.43/0.13 | 2,457 | 0.33 | 0.92 | basin_dx10 false axis |
| R1-nosig (source constraint only) | 95,729 | 0.14 | 0.30 | 0.11 | 0.14/0.38/0.11 | 1,770 | 0.25 | 0.92 | pass (basin 0) |
| R1 (source + CATZOC B) | 73,669 | 0.16 | 0.25 | 0.11 | 0.16/0.32/0.12 | 1,401 | 0.19 | 0.85 | pass (basin 0) |

Named cases under R1: RU5NTL01 axis 1 gone (no axis in its wedge); axis 9 kept (R1 axis 7, all
sections sounding-observed, margin 4.06 m); FAIRWY 1698 recall 0.85 (axis 17: 139/153 inside
sections supported by soundings); US5BALAD shallow axes all `weak` (margins 0.12–0.82 m < T
≈ 1.11 m) so only the DRGARE axis remains (P 0.68 / R 0.94); `basin_dx10` 0 axes already under
R1-nosig (its sections are unconstrained/short after the source step), so the basin is removed by
the source constraint, not by the bar.

Prediction check: pooled precision 0.16 < 0.17 — **the written prediction failed**. Reading: the
source constraint removes almost no volume on these charts (R1-nosig 95.7k vs deep0 94.9k cells);
outside-control cells are overwhelmingly on sounding-observed sections (RU5NTL01: 1,023/1,023
supported out-of-control sections are sounding-observed; they are the Neva branches and harbour
basins, `S237/plots/237_R1_ru5ntl01.png`). Precision against DRGARE/FAIRWY therefore measures
"dredged vs natural", which depths/isobaths do not separate (#236 critic limit 1), not "observed vs
interpolated". The DRGARE recall loss on AU439145 is an observation gap: inside 2281 the sections
are unconstrained (51) or weak (13) or absent (28) — the dredged channel carries few soundings
(`S237/plots/237_R1_au439145_2281.png`).

## 2026-12-21 — limit controls through the chart pipeline (`S237/make_limit_controls.py`)

The #236 critic synthetics fed raw grids with no chart, which a source-evidence rule rejects
trivially. Rebuilt through `grid_to_chart` + `regions_bench` (`S237/limit_controls/`):
flat pit, pit chain, NaN strip, `shallow_real_dx10` (80 m, bed 2.0 m in a 0.4 m flat, contours 1.0
and 1.5 m), and two wall-gap analogues of RU5NTL01 axis 1 (0 m contour; ENC `WALL QUAY 3`).

| scene | final | deep0 | R1-nosig | R1 |
|---|---|---|---|---|
| flat_pit (no channel) | 2 axes / 1,773 | 2 / 1,773 | 2 / 1,773 | 2 / 1,655 |
| pit_chain (no channel) | 1 / 1,590 | 1 / 1,590 | 1 / 1,590 | 1 / 950 |
| nan_strip cells in strip | 0 | 0 | 0 | 0 |
| shallow_real (channel) | IoU 0.66 | 0.66 | 0.66 | **0 axes** |
| wall_gap / quay_gap | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |

- Flat pit and pit chain remain false axes in every variant (#236 limit, not worsened; R1 fewer cells).
- The wall-gap analogues do not reproduce a TIN trough (0 m contour → flat 0 m interior;
  `regions_bench` treats the quay-walled strip as dry, z = −3), so they are uninformative; the real
  RU5NTL01 axis 1 remains the artifact control.
- **Defect found in R1:** `shallow_real_dx10` TIN margin is 0.53–0.88 m for a 1.6 m-deep channel:
  at the emitted width (~55 m) the flank window `0.75–1.5 w` still lies on the bank slope near the
  1.0 m contour, so the TIN margin is a lower bound on relief. The CATZOC A2/B bar (1.04 m at 2 m)
  rejects a real channel.

## Rule R2 (written before running it)

R1 with the significance bar lowered to the CATZOC A1 depth accuracy:
`T_k = max(Z_MARGIN_FRAC * z_rng, 0.5 m + 0.01 * max(center_z_k, 0))` (S-57 `CATZOC` A1, the best
survey category). Reason: the measured margin underestimates relief on narrow channels, and the
bar must not exceed the accuracy of the best charted depth. Everything else unchanged.
Predictions: `shallow_real_dx10` retained; basin 0; US5BALAD axes with margin > ~0.56 m return
(1, 4, 8, 9 by their #236 medians) and are reported; pooled cells between R1 and R1-nosig;
FAIRWY 1698 recall >= 0.85; RU5NTL01 axis 1 still absent (it is unconstrained, not weak).

## 2026-12-21 — R2 results (candidate `S237/axis_prototype_237.py`, sha256 `7b2cfc59...`)

R1 is the same file with `LEADLINE_ZOC_A=1.0 LEADLINE_ZOC_B=0.02`; R1-nosig adds
`LEADLINE_R1_NOSIG=1`. Logs `S237/orch_R2_{tune,open,closed,limits}.log`, JSON `S237/orch/`.

Pooled 11 tune charts: **nCh 85,191, P 0.15, R 0.28, IoU 0.11**; corrected corridor split
P 0.15 / R 0.36 / IoU 0.12; **no-label DRGARE 1,681** (final 2,005, deep0 2,457). Per chart
(`tune_table.md`):

| chart | final cells / axes / P / R / no-label | deep0 | R1 | R2 |
|---|---|---|---|---|
| au439145 | 17646 / 10 / 0.29 / 0.33 / 599 | 26346 / 24 / 0.20 / 0.33 / 713 | 17560 / 13 / 0.17 / 0.19 / 0 | 20832 / 16 / 0.17 / 0.23 / 62 |
| au5cpt01 | 0 / 0 / - / 0.00 / 0 | 953 / 1 / 0.40 / 0.03 / 0 | 0 / 0 / - / 0.00 / 0 | 742 / 1 / 0.23 / 0.02 / 0 |
| au5has01 | 3179 / 5 / 0.01 / 0.63 / 1101 | 3576 / 7 / 0.01 / 0.63 / 1101 | 3108 / 6 / 0.01 / 0.33 / 822 | 3404 / 7 / 0.01 / 0.63 / 984 |
| gr5qqk01 | 1100 / 1 / 0.00 / 0.00 / 0 | 3070 / 2 / 0.00 / 0.00 / 0 | 5959 / 8 / 0.02 / 0.38 / 0 | 5959 / 8 / 0.02 / 0.38 / 0 |
| jp44monc | 7360 / 3 / 0.00 / 0.00 / 0 | 11303 / 7 / 0.00 / 0.00 / 320 | 10896 / 10 / 0.00 / 0.00 / 320 | 13299 / 12 / 0.00 / 0.00 / 320 |
| jp54monc | 1034 / 3 / 0.00 / 0.00 / 0 | 1034 / 3 / 0.00 / 0.00 / 0 | 541 / 3 / 0.00 / 0.00 / 0 | 1225 / 5 / 0.00 / 0.00 / 0 |
| no3b1208 | 8707 / 4 / 0.55 / 0.42 / 0 | 14201 / 12 / 0.34 / 0.42 / 0 | 12036 / 8 / 0.34 / 0.36 / 0 | 12036 / 8 / 0.34 / 0.36 / 0 |
| ru5ntl01 | 5841 / 13 / 0.01 / 0.08 / 0 | 7988 / 22 / 0.05 / 0.84 / 0 | 7597 / 20 / 0.05 / 0.76 / 0 | 7716 / 21 / 0.06 / 0.83 / 0 |
| us5balad | 5386 / 1 / 0.68 / 0.94 / 0 | 8716 / 12 / 0.42 / 0.94 / 0 | 5386 / 1 / 0.68 / 0.94 / 0 | 5784 / 3 / 0.64 / 0.94 / 0 |
| us5balae | 8708 / 1 / 0.14 / 0.50 / 305 | 8896 / 2 / 0.15 / 0.55 / 305 | 4342 / 1 / 0.06 / 0.10 / 242 | 6778 / 1 / 0.10 / 0.29 / 298 |
| us5balaf | 3659 / 1 / 0.00 / 0.00 / 0 | 8794 / 15 / 0.00 / 0.43 / 18 | 6244 / 8 / 0.00 / 0.00 / 17 | 7416 / 12 / 0.00 / 0.34 / 17 |

Runtime: 146 s for the 11 charts (final 57 s); AU439145 46 s (source box/crossing queries per
section, brute force).

Controls: open `basin_dx10`/`flat_dx10` 0/0; straight/rot30/bend/branch/dx20-wide pass (axis
coverage 0.97–1.00, IoU 0.80–0.94, width ratio 0.93–1.01); closed basin/flat 0/0, bend IoU 0.80,
branch 0.78, rot45 0.80. Limit controls: `shallow_real_dx10` retained (IoU 0.66, as final);
`pit_chain_dx10` **0 axes** (final 1 / 1,590); `flat_pit_dx10` still 2 axes / 1,699 cells (final
1,773; not worsened); NaN strip 0 cells in the strip; wall/quay gaps 0 (uninformative, above).
Contract: 0 validation errors, 0 stray, 0 axisless on every chart and control.

Named cases (`case_ru5ntl01.txt`, `case_us5balad.txt`: every deep0 axis vs final/R1/R2 cells and
nearest candidate section status):
- FAIRWY 1698: recall **0.90** (399/441); FAIRWY 1697 0.42; its axis sections are sounding-observed.
- RU5NTL01 axis 9 (1.6 m waterway): kept, coverage 0.92, 24/26 nearest sections supported by
  soundings. Shallow neighbours 2, 12, 13, 14, 20 (2.2–4.1 m, sounding-observed) also kept.
- RU5NTL01 axis 1 (artifact): **no candidate axis in its wedge** under R1 and R2 (all its sections
  are unconstrained: no sounding in the centre box and no bracketing isobath).
- RU5NTL01 axis 21 (2.2 m, margin 0.81 m, width 559 m, 43% observed): dropped by R1/R2.
- US5BALAD shallow axes 1–11 (centre 5.4–6.5 m, `T` = 0.55–0.57 m under R2): axis 1 (median
  margin 0.82 m) and axis 8 (0.60 m) partly retained (coverage 0.56 / 0.49, the rest `weak`);
  axes 2, 3, 4, 5, 6, 7, 9, 10, 11 rejected as `weak`/`absent` (margins −0.03–0.71 m; axis 3
  0.30 m, axis 5 0.32 m). They are source-observed (axis 3: 54% of sections; axis 5: 93%), so
  they are rejected for insignificant relief, not for missing data.
- `basin_dx10`: 0 axes without `DEEP_FRAC`.

All tune charts, R2 section census (`status_R2_all.txt`): inside controls 948 supported sections
(482 sounding / 406 bracket / 60 bridged), 66 unconstrained; outside controls 5,178 supported
(4,559 sounding / 488 bracket / 131 bridged), 227 unconstrained. Visual check
(`S237/plots/237_R2_*.png`): outside-control axes are Neva branches and harbour basins
(RU5NTL01), a submarine valley (JP44MONC), tidal creeks/contour tongues (US5BALAF).

## Verdict (self-review)

1. **Replacement for `DEEP_FRAC`: R2** — per-section source constraint (chart sounding in the centre
   box, or the same isobath level shallower than the centre crossing both flanks; bridging only
   across gaps <= 2 median sounding spacings) plus a depth-contrast bar equal to the CATZOC A1
   accuracy. It keeps FAIRWY 1698 (0.90) and the real shallow RU5NTL01 waterways, rejects the
   RU5NTL01 axis-1 interpolation wedge, removes `basin_dx10` and the pit chain, keeps all channel
   controls, and lowers no-label DRGARE 2,005 → 1,681.
2. **It does not restore control precision.** Pooled precision 0.15 (final 0.24, deep0 0.17).
   The global gate removed mostly observed natural shallow channels, not interpolation artifacts:
   on the emitted R2 axes only 293 of 6,789 TIN-positive sections (4%) are unconstrained, and
   whole unconstrained axes are rare: 5 of 106 deep0 tune axes have no constrained section
   (RU5NTL01 1; US5BALAE 1, 35% inside DRGARE; AU439145 0, 19, 23, two of them inside no-label
   DRGARE). Precision against DRGARE/FAIRWY measures
   maintained-vs-natural, which depths/isobaths cannot separate (#236 critic limit 1). It is the
   wrong yardstick for "observed vs triangulation-dependent".
3. **Where the chart does not constrain a channel:** sections with no sounding within
   `w/2 × max(w/2, 2dx)` and no bracketing isobath — typically dredged areas whose depth is carried
   by the DRGARE record (AU439145 2281 middle: 35 unconstrained, 28 absent, 9 unconstrained-weak
   sections) and channels shallower than the shallowest contour between walls. R2 marks them
   `insufficient`, emits no cells, and keeps them in the evidence (`source='none'`). The cost is
   AU439145 recall 0.33 → 0.23 and US5BALAE 0.50 → 0.29 (a ~1 m dredged cut near the A1 bar).
4. **Instrument finding:** the #236 TIN margin at the emitted width underestimates relief on
   narrow channels (`shallow_real_dx10`: 0.53–0.88 m measured for 1.6 m true), so any absolute bar
   must stay at or below the best survey accuracy; CATZOC A2/B (R1) removed a real channel.
5. **Status:** better research candidate than #236 final for the author's stated goal (real
   shallow channels kept, interpolation artifacts rejected), with lower DRGARE precision. Not
   promoted; v12, `tools/run_battery.py`, `src/` and the product default are unchanged. A #161-style
   promotion would need an independent critic, a non-DRGARE truth for natural channels, and a
   triangulation-invariance check, which this ticket did not run.

Open limits carried forward: `flat_pit_dx10` false axes (2 / 1,699); A1 bar fixed in depth units
without the chart's CATZOC (not in the depth/isobath interface); bracket test uses the transverse
line only; runtime ×2.5; R1 → R2 bar change was made after seeing the `shallow_real` defect (its
rule was written before R2 ran, but the tune charts had been seen under R1).

## Replay

Scripts are in `backlog/glm/237/scripts/` and expect to sit in `tmp/landform-experiment/S237/`
(copy them there; they resolve `../S236`, `../F20`). From `tmp/landform-experiment`:

```
python3 S236/axis_score.py --classifier S237/axis_prototype_237.py --mode tune --tag R2_tune --out S237/orch
python3 S236/axis_score.py --classifier S237/axis_prototype_237.py --mode controls --tag R2_open --out S237/orch
python3 S236/axis_score.py --classifier S237/axis_prototype_237.py --mode controls --controls S236/closed_controls --tag R2_closed --out S237/orch
python3 S237/make_limit_controls.py   # builds S237/limit_controls (needs build/labs/grid_to_chart, regions_bench)
python3 S236/axis_score.py --classifier S237/axis_prototype_237.py --mode controls --controls S237/limit_controls --tag R2_limits --out S237/orch
LEADLINE_ZOC_A=1.0 LEADLINE_ZOC_B=0.02 python3 S236/axis_score.py ... --tag R1_tune     # R1
LEADLINE_ZOC_A=1.0 LEADLINE_ZOC_B=0.02 LEADLINE_R1_NOSIG=1 python3 S236/axis_score.py ... # R1-nosig
(cd S237 && python3 diag_axes.py)                 # deep0 per-axis source evidence
(cd S237 && python3 case_table.py ru5ntl01 us5balad)
(cd S237 && python3 diag_status.py axis_prototype_237.py au439145,ru5ntl01)
python3 S237/tune_table.py
```

Note: the R1 runs used the file before the default bar changed (`ZOC_A`/`ZOC_B` were constants
1.0/0.02 then); the env overrides reproduce them.

## Session 237-2 (2026-12-21) — multi-role research, author request

Author (2026-12-21): run the research properly, executor on DeepSeek Flash from the second
OpenCode account. Mode switched to **multi-role**: orchestrator = this agent (rule, closed battery,
verification, verdict); executor rB = bb child thread, provider `acp-opencode-2`, model
`opencode-go/deepseek-v4.1-flash`, open scratch `tmp/landform-experiment/F21`
(`S237/prepare_f21.py`); critic later in a separate context.

- Open scratch: sanitized tune charts/TSVs/control masks (from `F20/F18`), open controls, the
  session-1 limit controls (now open), scorer copy `axis_eval.py` (= `S236/axis_score.py`),
  `case_eval.py` + `cases.json` (#236 deep0 reference axes for RU5NTL01 1/9/18/21 and US5BALAD
  0–11), prior candidates (#236 final, deep0, R2) and `PRIOR_R2.md` (open results only).
  Rule/targets: `F21/AXIS_RULE_237.md` (copy `S237/f21_src/`), written before any rB candidate.
- Closed battery (orchestrator only): `S236/closed_controls` (5) + new `S237/closed2`
  (`make_closed2.py`: flat pit rx 600/ry 200 rotated 30° dx 12; 3-pit chain dx 15; shallow bent
  channel 100 m / 1.6 m relief dx 12; shallow sparse-sounding channel 70 m / 1.5 m dx 10; 75 m NaN
  strip across a 200 m channel dx 15). Calibration before rB: #236 final and R2 both FAIL flat pit
  (1 axis / 2,054 cells) and pit chain (final 2 / 685, R2 1 / 263); both PASS the shallow channels
  (IoU 0.73–0.74), NaN strip (IoU 0.84) — the battery separates the known defect classes.
- Written targets (hard): 1698 recall >= 0.80; RU axis 9 coverage >= 0.70; RU axis 1 coverage 0;
  US5BALAD 1–11 decided and margins reported; open/closed channel controls pass and basin/flat 0;
  flat pit and pit chain 0 axes; shallow channels retained; NaN strip 0 cells; no-label DRGARE
  <= 1,681; pooled recall >= 0.28, corrected >= 0.36; contract clean; runtime <= 300 s. Stretch:
  AU 2281 recall >= 0.30, pooled precision >= 0.17, no global depth gate.
- Executor prompt: `S237/prompt_executor_rB.md`; budget 60 min, external stop at ~65 min.

## 2026-12-21 — rB result and orchestrator verification (`S237/orch/rB1_*.log`)

Executor `thr_5i8heetvf6` (DeepSeek V4.1 Flash, ~55 min) → `F21/axis_prototype.py` sha256
`1adfc9c5...` (`S237/cand/axis_prototype_rB1.py`), record `F21/RESULTS.md`. Method: R2 + sounding
window `min(max(0.5w, s_snd), 0.6w)` with a depth-consistency test, plateau-rim gate (flat-pit rim
continuation), sounding-chain gate (axis needs >= 1 sounding-supported section).

Orchestrator rerun reproduces every open number: pooled 85,966 cells, P 0.15 / R 0.28 / IoU 0.11,
corrected R 0.36, no-label 1,681 (exactly at the bar), AU 2281 R 0.25, runtime 62 s; 1698 0.90; RU
axis 9 0.92; axis 1 0.00; US5BALAD 1/8/9 partly kept (margins 0.82/0.60/0.61 m), others rejected;
open controls and open limit controls all pass (flat pit 0). Source audit: only `np.percentile` for
`z_rng` (the #236 margin tolerance, not an axis gate).

Closed battery: **closed_bend_dx12 0 axes (FAIL; R2 passed)**; c2_flatpit 0 (PASS);
c2_pitchain 1 axis / 263 cells (FAIL, as R2); c2_nanstrip 8 cells on NaN (FAIL, as R2); other
channel, shallow, basin/flat PASS.

Diagnosis by ablation (`REQUIRE_SOUNDING=False` / `PLATEAU_FRAC=99`): the sounding-chain gate alone
kills closed_bend (a contour-tongue channel without a centre sounding); the same gate is what
removes c2_flatpit (no sounding inside the pit) — the plateau-rim gate fixes the open flat pit but
not c2_flatpit. On the tune charts the sounding gate changes only 217 cells. Verdict: the flat-pit
fix on closed data is coincidental and the gate removes a valid class (isobath-only channels).

Reproduced on new open controls `F21/limit_controls2` (`S237/make_open2.py`): contour-only bent
channel (rB1 0 axes, R2 IoU 0.89), 4-pit chain (rB1 and R2 1 axis / 565 cells), oblique NaN strip
(rB1 59, R2 163 cells on NaN), flat pit with floor soundings (rB1 0, R2 1 axis / 2,873 cells).
Executor rC task: `F21/AXIS_RULE_237_rC.md` (closed per-class PASS/FAIL only, targets 5–6).

## 2026-12-21 — rC result and orchestrator verification (`S237/orch/rC1_*.log`)

Executor `thr_z4khnsgmzk` (DeepSeek V4.1 Flash, fresh context from artifacts, ~33 min) →
`F21/axis_prototype.py` sha256 `9d6d99fe...` (`S237/cand/axis_prototype_rC1.py`). Changes vs rB:
sounding-chain gate removed (support = consistent sounding OR two-sided isobath bracket);
pit-chain centre-depth continuity gate; compact closed-isobath-loop gate; NaN-aligned bridging with
cells masked by finite `z_p1`.

Orchestrator rerun: tune pooled 85,967 cells, P 0.15 / R 0.28 / IoU 0.11, corrected R 0.36,
no-label 1,681, AU 2281 R 0.25, contract clean; cases 1698 0.90 / axis 9 0.92 / axis 1 0.00;
open, limit and limits2 controls all pass, 0 cells on NaN. Closed battery (S236 closed + closed2):
**all classes PASS** (closed_bend IoU 0.80; c2_pitchain 0; c2_flatpit 0; c2_nanstrip 0 NaN cells).

Fresh transfer check `S237/closed3` (`make_closed3.py`, built after rC finished, run once on
R2/rB/rC): contour-only straight channel dx 15 — rC PASS (rB FAIL); 5-pit curved chain — rC PASS
(R2, rB FAIL); shallow channel between drying banks — all PASS; **high-aspect flat pit rx 900 / ry
150 m — rC FAIL** (1 axis, 3,938 cells; also R2, rB). Battery defect found and fixed: the first
`c3_nan120_dx10` build ran the NaN band almost along the channel (0 axes for every candidate);
rebuilt crossing at right angle → all PASS, 0 NaN cells. Critic `thr_vpzij7g3bb`
(`opencode-go/qwen3.8-flash`, scratch `F21_critic`, prompt `S237/prompt_critic_rC.md`) launched.

## 2026-12-21 — critic and session-2 verdict

Critic `thr_vpzij7g3bb` (Qwen 3.8 Flash, separate scratch, did not see the reasoning):
**ACCEPT_PARTIAL** (`session2/CRITIC_REPORT_rC.md`). It reproduced every headline number
bit-for-bit and found no leakage: the parser stops at any record other than META/CONTOUR/SOUNDING;
the only chart-wide statistic, `z_rng`, scales the relief bar and never gates by absolute depth.
Findings, checked against orchestrator measurements:
1. Elongated closed depressions pass as channels. Critic probes: 900 m long at aspect about 6 gave
   1 axis / 601 cells, at aspect about 11 gave 395 cells. The compact-loop gate (`P²/A <= 28`)
   rejects only loops wider than about length/7. **Confirmed independently** by the orchestrator's
   fresh `c3_flatpit_long_dx10` FAIL (1 axis / 3,938 cells). Open defect.
2. `COMPACT_RATIO` 28: at −25 % the `o2_flatpit_snd` control leaks; a channel probe shaped like a
   dumbbell sits at 29.6, only 1.6 above the deletion line. Other knobs at ±25 % leave every control
   unchanged.
3. No-label DRGARE sits exactly on the 1,681 bar: rC was tune-neutral, so the coupling is real.
4. The source census uses the gate's own labels (circular). The case references are #236-deep0
   axes. Only the mask-based FAIRWY recall is independent.
5. Hygiene: a dead `REQUIRE_SOUNDING = True` flag; unused arguments; bridging over the chart-wide
   median sounding spacing is untested on sparse charts; the NaN bridge extrapolates axis geometry,
   but cells stay masked.

**Verdict (multi-role).** rC (`session2/axis_prototype_rC_final.py`, sha `9d6d99fe...`) is the #237
research candidate. Compared with self-review R2 it keeps every tune number and named-case decision
and now also passes:
- contour-only channels;
- pit chains (closed and fresh);
- round, sounded and closed flat pits;
- the closed data-gap class.

Open: elongated closed depressions (aspect above about 5–6) are still emitted. The stretch targets
(AU 2281 recall >= 0.30, P >= 0.17) are missed. The no-label count has zero slack. Not promoted:
v12, `tools/run_battery.py`, `src/` and defaults are unchanged. Next check: a closedness
criterion based on topology rather than shape (for example, whether the bracketing isobath level
encloses the axis ends: an open tongue versus a closed ring at any aspect), tested on the elongated
pit and on a real channel inside a closed deeper contour. It needs a fresh closed variant before
any #161-style promotion.
