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

## 2026-12-21 — session 237-2 is NOT protocol-compliant (author correction)

The author noted that the research loop was not followed. Checked against `docs/RESEARCH_LOOP.md`:
1. Executors ran as plain bb threads, not through `scripts/research/run_executor_opencode.sh`.
   There was no bwrap isolation and no in-sandbox closed-zone check; `S236/closed_controls` and
   `S237/closed2/3` were physically readable.
2. There is no harness-written `results.tsv`; the executor reports and orchestrator reruns were the
   record.
3. One run per prompt variant; the protocol needs a series of 3–5 runs judged on median and spread.
4. The battery was not validated: no mutation set and no truth-mask pass before verdicts. The
   `closed3` NaN-band construction error is the kind of defect that validation would catch.
5. Orchestrator leak: the rC prompt carried mechanisms learned from closed failures ("a sounding
   requirement cannot be a channel criterion where isobaths constrain", "centre-depth continuity",
   "no cells on NaN"), not just per-class PASS/FAIL.
6. The orchestrator both defined the classes and generated the closed synthetic truth (circular
   pattern 5); a separate agent should generate it from a written specification.
7. There was no final blind set kept unseen by the orchestrator and run once.

Consequence: the session 237-2 results (rB, rC, critic) are **exploration only**. The claim
"rC is the research candidate" is withdrawn. Session 237-3 repeats the study under the protocol.
The second-account credential is the OpenCode Go profile `sergey.naguala` in
`~/.opencode-template-clean`, the launcher default.

## Session 237-3 (2026-12-21) — protocol run, written before results

Author: the main failure was stopping at "next step I would" with an open defect; the orchestrator
continues while budget remains. Open defects at entry:
- elongated closed depressions are emitted (closed3, critic);
- stretch targets missed;
- no-label DRGARE has zero slack.

- Critic findings turned into open controls `F21/limit_controls3` (`S237/make_open3.py`). rC and R2
  both emit 1 axis on `o3_closed_smooth_a6` (602 cells) and `o3_flat_long_snd` (851). Both pass the
  aspect 4/11 depressions and both positive guards: a channel with a closed over-deepened pocket
  (IoU 0.87) and a channel into a basin (0.62).
- Closed battery v2 is generated by a separate agent (`thr_tdgjsj4gcm`, Qwen 3.8 Max) from the
  written spec `S237/CLASS_SPEC_237.md` into `S237/battery_v2/{closed,final_blind}`. The
  orchestrator validates `closed/` with a truth/mutation set before any verdict. The orchestrator
  does not open `final_blind/` until a single final run.
- Executor series rD1–rD3: three parallel runs of the same prompt (`S237/prompt_executor_rD.md`,
  addendum `AXIS_RULE_237_rD.md`: per-class verdict only, no mechanism). They run through
  `scripts/research/run_executor_opencode.sh` (bwrap sandbox, in-sandbox control check OK,
  `opencode-go/deepseek-v4.1-flash`, credential template `~/.opencode-template-clean` = OpenCode Go
  account, harness `runs/results.tsv`, 3,600 s kill). Each run starts from rC in its own scratch
  `tmp/landform-experiment/F23/rD{1,2,3}`.
- Decision rule (written now): score every run with `S237/verify_candidate.sh` plus
  `limit_controls3` and the closed battery v2. Compare the series on median and spread. Choose the
  run that meets all hard targets with the fewest closed-class failures; ties go to higher pooled
  recall at no-label <= 1,681. If no run removes the elongated-depression class without regressions,
  the next round gets only the per-class verdict and the series repeats. After a winner, run
  `final_blind/` once, then a critic in a fresh context.

## 2026-12-21 — closed battery v2 validated (`S237/battery_v2`, generator `thr_tdgjsj4gcm`)

24 closed scenes (3 per class P1–P4, N1–N4) and 16 final-blind scenes (unopened). The generator's own
validator passes all 40 scenes. Orchestrator judge `S237/battery_v2_judge.py`, scene rule written
in its header:
- `--selftest`: the truth oracle passes all 8 classes; the shift, thin, empty and stray mutations
  are caught in every positive class; `false_axis` is caught in every negative class; `nan_fill`
  is caught in P4. 0 selftest failures.
- Calibration: #236 final fails N2, N3, N4 and P1–P4; R2 fails N2, N3, N4 and P1–P4; rC fails N2,
  N3 and P1–P4 (N1 and N4 pass).
- Positive failures are shared by every candidate, so the cause was checked per scene rather than
  assumed to be the battery: branch arms are missed (coverage 0.06 / 0.34 / 0.53 on the second axis
  of `p11`, `p22`, `p42`); a wide gentle isobath-only channel (`p23`: w 183 m, side slope 0.08)
  gets width ratio 2.1 and IoU 0.31; a 70 m channel on dx 20 (`p32`) gets IoU 0.37. These are
  detector limits within the written classes, not battery defects.

## 2026-12-21 — rD series result (3 runs, same prompt, start rC)

All three runs exited 0 within 23–28 min (harness `runs/results.tsv`). Orchestrator checks:
`verify_candidate.sh`, `limit_controls3`, closed battery v2 (`battery_v2_judge.py`).

| run | sha | source audit | cases / limits 1–2 / NaN | lc3 negatives | no-label | pooled R / corr. R | v2 classes failed | v2 positive scenes failed |
|---|---|---|---|---|---|---|---|---|
| rC (baseline) | 9d6d99fe | clean | met | 2 axes | 1,681 | 0.28 / 0.36 | N2 N3 P1–P4 | 5 |
| rD1 | a0acd39b | clean | met | 0 | 1,681 | 0.285 / 0.364 | P1–P4 | 6 (adds `p41`) |
| rD2 | f4bb9b1f | clean | met; loses US5BALAD shallow axes 8, 9 | 0 | 1,681 | 0.28 / 0.36 | P1–P4 | 9 |
| rD3 | 29a543b2 | clean | met | 0 | 1,681 | 0.28 / 0.36 | N2 N3 P1–P4 | 5 |

Series: median 4 failed classes (spread 4–6). rD1 and rD2 remove N2 and N3; rD3 does not on the
closed set although it passes the open lc3 probes.

- rD1 adds one gate: an axis whose bracketing isobaths are all closed loops is rejected when the
  width at 10 % from each end of its longest supported run is < 0.80 of the median centre width
  (lens planform). Ablation (`LENS_END_MIN = 0`) on the closed set: N2/N3 come back (n21, n23,
  n31) and `p41` is restored. So the gate is what removes N2/N3 and what loses `p41`.
- Orchestrator instrumentation on `p41` (closed, not passed to executors): the supported run is
  cut at the missing-depth band (56 of 104 sections). End width is 140.8 m against a bar of 142.3 m
  (0.80 × 177.9). The decision depends on one noisy width sample, 1 % from the threshold.
- Open reproduction (`S237/make_open4.py` → `F21/limit_controls4`, 15 scenes: enclosed channels,
  level surround, low relief, irregular banks, missing-depth band). The exact `p41` margin flip did
  not reproduce. Two real defects did reproduce on open data:
  - rD2 loses every enclosed low-relief channel on a level surround (`o4_flat_low_*`, 0 cells);
  - every candidate (rC, rD1–3) recovers only half of `o4_enclosed_low_gap_dx17` (coverage 0.51,
    IoU 0.35).
- Decision (rule above): rD1 meets all open hard targets and has the fewest failed classes, with
  higher recall than rD2. It is not accepted as the winner because it regresses one P4 scene. The
  series repeats from rD1.

## Round rE (written before results)

- Three runs of `S237/prompt_executor_rE.md` + `AXIS_RULE_237_rE.md`, same launcher, model and
  account, scratches `F24/rE{1,2,3}`, starting from rD1. Executors get only the v2 per-class
  verdict (P4 marked "one scene more than before") and `limit_controls4`. New targets:
  - 9: `limit_controls4` retained, with 0 cells on NaN;
  - 10: every gate added after rC keeps a 10 % margin on all open scenes and is stable under a
    ±10 % threshold move;
  - 11: improve P1–P4 without losing N1–N4.
- Decision rule: same checks plus `limit_controls4`. A winner must:
  - meet targets 1–10;
  - pass N1–N4 on closed v2;
  - have no closed v2 positive scene that passes for rC but fails for it.

  Among the runs that qualify, pick the one with the fewest failed positive scenes, then the higher
  pooled recall. With a winner, run `final_blind/` once, then a critic in a fresh context. With no
  winner, repeat the series from the best run with the new verdict.

## 2026-12-21 — rE series result (3 runs, start rD1)

All exited 0 within 31–36 min. Orchestrator scoring: `S237/score_round.sh` (verify + lc3 + lc4 +
closed v2).

| run | sha | open targets 1–9 | v2 classes failed | v2 positive scenes failed | vs rC positive set |
|---|---|---|---|---|---|
| rE1 | f4628e3c | met | N3 P1–P4 | 5 | same set |
| **rE2** | **9e4f2dc3** | **met** | **P1–P4** | **5** | **same set (p41 restored)** |
| rE3 | 876dc1a4 | met | N2 N3 P1–P4 | 5 | same set |

Pooled metrics are the same for all runs: P 0.15, R 0.28, corrected R 0.36, no-label 1,681, AU 2281
R 0.25.

- rE2 replaces rD1's along-axis width taper with the planform of each bracketing closed contour
  loop: the loop width at 10 % from each end along its principal axis, divided by the central
  width. The axis is rejected only if every loop has a ratio < 0.75. The pit-chain continuity
  rule now counts only sections with margin <= 0 as saddles. Because the gate measures the contour
  itself, it no longer depends on where a missing-depth band cuts the supported run.
- Orchestrator replay of target 10 matches its claim: with `LENS_SHAPE_MIN` at 0.675 and 0.825,
  outputs on lc3, lc4, limits, limits2, closed and closed2 are byte-identical (md5 of per-scene
  cells/axes) and the closed v2 verdict is unchanged. lc4 has 0 cells on NaN.
- Decision: rE2 meets every written condition (targets 1–10, N1–N4 PASS, no positive scene lost
  against rC). Winner, frozen as `S237/cand/winner_rE2.py` (sha `9e4f2dc3…`).

## 2026-12-21 01:54 MSK — final blind run (once), `S237/battery_v2/final_blind`

Log: `S237/orch/FINAL_BLIND_once.log`. rC was run alongside as a reference, after the winner was
frozen.

| | N1 | N2 | N3 | N4 | P1 | P2 | P3 | P4 |
|---|---|---|---|---|---|---|---|---|
| rE2 | PASS | PASS | PASS | PASS | FAIL | FAIL | PASS | FAIL |
| rC | PASS | PASS | PASS | PASS | FAIL | FAIL | PASS | FAIL |

The two are identical scene by scene: p11 and p12 fail centre/coverage, p22 fails centre/coverage,
p41 fails all, p42 fails stray. The blind negatives were not hard enough to separate the two
versions, so the blind set neither confirms nor refutes the N2/N3 gain seen on closed v2. The
positive failures are the shared detector limits found at calibration (branch arms, coverage
across gaps). rE2 loses nothing against rC on blind data.

Critic in a fresh context: `thr_rkxev4j9zg` (Qwen 3.8 Flash, acp-opencode-2, scratch
`F24_critic`, prompt `S237/prompt_critic_rE.md`).

## 2026-12-21 — critic on rE2 (`thr_rkxev4j9zg`, report `F24_critic/CRITIC_REPORT_rE.md`)

Verdict ACCEPT_PARTIAL.
- The critic reproduced all headline numbers, all 45 open scenes and the ±10 % invariance. At
  −25 % the lens threshold leaks two open negatives, which matches the stated −17.2 % margin.
- No leakage. Caveat: the chart-wide p95−p5 enters the supported/weak bar through `0.02·z_rng`, so
  "never an acceptance gate" is imprecise. This is pre-rC.
- F3: closed flat-bottom pits with parallel sides (rectangle, capsule) are emitted as channels.
  This is pre-existing in rC/rD1.
- F4: the rE continuity change (`margin <= 0`) emits a pair of narrow pits joined by an isthmus
  0.3 m below bank. rC rejects it. New regression.
- F5: an enclosed spindle "waterway" 180×22 m and a stubby closed basin are rejected.
  Orchestrator: by `CLASS_SPEC_237.md` these are N3 (smooth closed elongated, aspect 3–10) and N2
  (closed pit, aspect 1–10). A channel must be open at least at one end. Correct behaviour, not a
  defect.

Orchestrator error found while sorting F3: the round-rE open set `limit_controls4` labelled
channels closed at both ends as channels. By the class definition those are closed depressions.
Target 9 therefore pushed the executors towards "a parallel-sided closed loop is a channel", which
is the root of F3 in rE2. Fix:
- `S237/make_open4.py` is regenerated with the first end of every channel leaving the scene (v1
  kept as `make_open4_v1_closed_both_ends.py`); rE2 passes the corrected set;
- the new `S237/make_open5.py` → `F21/limit_controls5` reproduces F3 and F4 on open data:
  - `o5_rect_pit_a5`, `o5_capsule_pit_a7` and `o5_rect_pit_a9` are emitted by rC, rD1 and rE2;
  - `o5_pitpair_narrow_a/b` are emitted by rE2 only;
  - the guard `o5_dredged_open_dx10` (flat-floored, open at one end) is kept by all.

## Round rF (written before results)

- Three runs of `S237/prompt_executor_rF.md` + `AXIS_RULE_237_rF.md`, scratches `F25/rF{1,2,3}`,
  starting from rE2. Executors get:
  - the class definitions from the spec (no parameters, no scenes);
  - the lc4 correction;
  - the per-class v2 verdict;
  - the critic defects at class level;
  - target 12 (lc5 negatives 0, guard kept) and target 13 (gates follow the class definitions; no
    decision on a quantity below the CATZOC A1 floor).
- The final blind v2 is spent. A new blind set `S237/battery_v3/final_blind2` (24 scenes, harder
  corners within the same spec) is generated by a separate agent (`thr_gadbdpuyd2`, Qwen 3.8 Max).
  The orchestrator does not open it before the single final run. The executor sandbox masks all
  of `tmp/`.
- Decision rule: targets 1–10, 12 and 13 are met on open data; closed v2 N1–N4 PASS; no closed v2
  positive scene lost against rC. Among the runs that qualify, pick the fewest failed positive
  scenes, then the higher pooled recall. Then run `final_blind2` once and a fresh critic. With no
  winner, repeat from the best run.

## 2026-12-21 — final_blind2 generated (`thr_gadbdpuyd2`); defect found in battery v2 P2

- The new blind set `S237/battery_v3/final_blind2` has 24 scenes, seed 23731. The generator's
  validator reports 24/24 PASS, including the new checks "open at least at one end" and
  "length >= 6 w". The orchestrator has not opened it.
- The generator found a bug in the inherited `snd_drop` predicate of `make_battery_v2.py`: both
  `seg_dist` arguments got `pt[:, 0:1]`, so the distance was measured to (x, x). The orchestrator
  checked battery v2: every P2 scene keeps soundings near the axis (closed p21/p22/p23: 2–4 within
  1 w; final_blind p21/p22: up to 11 within 1 w). The v2 validator inherited the same bug and passed
  them. So v2 "P2" scenes are sparse-sounding channels, not isobath-only. They are still valid
  positives (the channel and the truth are correct), so the no-regression-vs-rC rule is
  unaffected. Only the class name P2 in the v2 verdicts is imprecise. Fixed in v3.

## 2026-12-21 — rF result; synthetic sets found inconsistent with the class spec

rF1–3 (start rE2) all exited 0 within 44–52 min. All three remove every `limit_controls5` false axis.
On the old sets:
- rF1 loses `closed_rot45` and fails N2/N3 on v2;
- rF2 loses the `closed_branch` arm and v2 `p43`;
- rF3 loses `c2_shallow_bend` and the `closed_branch` arm. Its new gate rejects closed
  parallel-sided loops up to aspect 16, beyond the spec's 10.

Root cause, found while tracing these: an end-openness audit (the end and 1 w beyond it, from the
TSV) shows that every pre-spec channel control is closed at both ends. That covers the open set,
limits 1–2, closed, closed2 and closed3, most with aspect 6–10 and a flat bed. By
`CLASS_SPEC_237.md` those shapes are N2 closed flat pits. The positives of closed battery v2 are
closed at both ends too: the v2 generator did not enforce "open at least at one end". So the
targets contradicted each other, and an executor could only trade one set against the other.

Correction (orchestrator decision, following the written spec; the author may override):
- `S237/regen_onesided.py` regenerates the pre-spec sets as `*_os`. The first end of every main
  channel leaves the scene; branch arms are unchanged (open through the junction). All no-channel
  TSVs are byte-identical (md5 checked).
- The v3 generator (`thr_gadbdpuyd2`) built a spec-consistent closed iteration set
  `S237/battery_v3/closed_v3` (seed 23741, 24 scenes; its validator checks openness, length >= 6 w
  and the P2 sounding rule).
- Judge rule change (`battery_v2_judge.py`, v1 kept): `stray` = cells outside the axis corridor
  only. A corridor fragment cut off by an oblique NaN band made the truth oracle fail on
  `closed_v3/p41`. The selftest is now 0 failures on closed_v3 and on v2/closed. In closed_v3/p21
  the P2 `nan_fill` failure is legitimate: there are NaN cells outside the triangulation.

Re-scoring on the consistent sets (`S237/score_os.sh`: open_os, limits_os, limits2_os, lc3–lc6,
closed_os, closed2_os, closed3_os = 65 scenes; then closed_v3):

| version | open/closed synthetic fails (65) | closed_v3 failed classes | closed_v3 positive fails |
|---|---|---|---|
| rC | 8 | N2 N3 N4 P1–P4 | p11 p22 p31 p42 p43 |
| rD1 | 7 | N2 N4 P1–P4 | same 5 |
| rE2 | 6 | N2 N4 P1–P4 | same 5 |
| rF1 | 1 | N2 N3 N4 P1–P4 | 7 |
| **rF2** | **1** (`c3_flatpit_long`, all versions) | **N2 N4 P1–P4 (3 neg scenes)** | **same 5** |
| rF3 | 2 | N2 N4 P1–P4 (4 neg scenes) | same 5 |

rF2 is the best under the corrected evaluation. On closed_v3 every version still fails N2 (large
rectangle / capsule pits, 1.7–1.8 km, dx 17–19) and N4 (a widely spaced 3-pit chain). Open
analogues were added to `limit_controls6` (`S237/make_open6.py`): `o6_bigpit_rect/capsule` reproduce
the N2 failure for rC and rF2. The wide-chain analogue does not reproduce. Open N2/N4 defects
remain, so no winner yet.

## Round rG (written before results)

- Three runs of `S237/prompt_executor_rG.md` + `AXIS_RULE_237_rG.md`, scratches `F26/rG{1,2,3}`,
  starting from rF2. Executors get the regenerated open sets under their old names, `lc6`, and the
  closed_v3 per-class verdict.
- Decision rule:
  - open targets 1–10 and 12–14 met on the consistent sets (`score_os.sh` + cases + tune);
  - closed_v3 N1–N4 PASS;
  - no closed_v3 positive scene that passes for rC fails.

  Among the runs that qualify, pick the fewest failed closed_v3 scenes, then the higher pooled
  recall. If none qualifies, pick the best on (closed_v3 negative fails, then the open fails) and
  repeat. A final winner runs `battery_v3/final_blind2` once, then a fresh critic.

## 2026-12-21 04:30 MSK — rG result; closed_v3 positives also not open

rG1–3 (start rF2) all exited 0 within 41–47 min. All keep:
- tune P 0.15, R 0.28, corrected R 0.36, no-label 1,681;
- FAIRWY 1698 recall 0.90, axis9 0.92, artifact 0;
- 0 NaN cells;
- 1 of 71 open/closed synthetic scenes failing (the shared `c3_flatpit_long`).

| run | sha | closed_v3 failed classes | closed_v3 positive scenes failed |
|---|---|---|---|
| rG1 | 7d3f7725 | P1–P4 (N1–N4 PASS) | p11 p12 p22 p31 p42 p43 |
| rG2 | 0ddf0439 | P1–P4 (N1–N4 PASS) | same 6 |
| rG3 | 19666044 | N2 P1–P4 | 7 |

rG1 and rG2 are the first versions to pass every closed_v3 negative class. Both lose `p12`, which
rC and rF2 keep.

Tracing `p12` showed that closed_v3 positives are not open either. The v2/v3 recipe ends the
channel in an `end_basin` Gaussian of only 0.4–0.6 × relief, combined by max. Depth along the axis
beyond the "open" end decreases: p12 goes 17.9 → 16.6 → 14.5 → 12.3 m over 2 w. So the channel
ends in shallower water and its floor contour closes. The generator's openness check accepted
this. A rule that correctly rejects closed flat pits must also reject such positives, which
explains `p12` and part of the shared positive failures.

- Open analogue attempt `S237/make_open7.py` → `F21/limit_controls7` (channel into a basin that
  is deeper than the channel floor): every version keeps these, as the spec says it should.
- The generator (`thr_gadbdpuyd2`) is asked to:
  - make positives open by construction (the axis leaves the grid, or ends in water >= floor depth
    for 2 w);
  - strengthen the validator;
  - rebuild `closed_v3` with a new seed;
  - build a new blind set `final_blind3`. `final_blind2` stays unopened and is superseded, since it
    was built with the same flawed recipe.
- The rG verdicts are re-run on the rebuilt closed_v3 before any decision.

## 2026-12-21 04:40 MSK — closed_v3 rebuilt; rG1 selected; final_blind3 once

- The generator rebuilt `closed_v3` (seed 23751) and the new `final_blind3` (seed 23753). Every
  positive is open by construction: the axis leaves the grid, or ends in a basin of 1.5–1.8 ×
  relief. The validator now enforces the openness rule (24/24 + 24/24).
  - The orchestrator's own TSV audit agrees: every closed_v3 positive has exactly one open end.
  - Judge selftest: 0 failures.
- Rebuilt closed_v3:

| version | failed classes | negative scenes failed | positive scenes failed |
|---|---|---|---|
| rC | N2 N3 N4 P1–P4 | 8 | 7 (p11 p13 p21 p22 p23 p33 p41) |
| rD1 | N2 N3 N4 P1–P4 | 6 | 7 (same) |
| rE2 | N2 N4 P1 P2 P4 | 5 | 5 |
| rF2 | N2 N4 P1 P2 P4 | 3 | 5 |
| rF3 | N2 N4 P1 P2 P4 | 4 | 5 |
| **rG1** | **P1 P2 P4** | **0** | **5 (p13 p21 p22 p23 p41), all failed by rC too** |
| rG2 | P1 P2 P4 | 0 | 5 (same) |
| rG3 | N3 P1–P4 | 1 | 6 |

- Decision (rule written before the rG results):
  - rG1 and rG2 meet the open targets (1 of 71 synthetic open/closed fails, shared by every version;
    cases, tune and NaN unchanged);
  - both pass closed_v3 N1–N4 and lose no positive scene against rC;
  - they tie on recall and on the open sets, so rG1 is taken by run order.

  Frozen as `S237/cand/winner_rG1.py` (sha `7d3f7725…`). rG1 adds no new numeric threshold: its
  changes reuse the existing significance bar T (CATZOC A1), so there is no new constant to perturb
  by ±10 %.
- rG1's changes, relative to rF2:
  - a loss of margin counts as a closed channel wall only if the centre depth also rises to the
    bank level of the supported end (within T). At an end that opens into equal-depth water the
    banks deepen instead;
  - pit-chain continuity counts a section as a bank return if its margin <= 0, or if both margin
    and relief are within T;
  - the end-wall test no longer requires every component loop to be closed.

### Final blind run (once), `S237/battery_v3/final_blind3`, 04:37 MSK

Log `S237/orch/FINAL_BLIND3_once.log`. rC was run alongside as a reference after rG1 was frozen.

| | N1 | N2 | N3 | N4 | P1 | P2 | P3 | P4 | negative scenes failed | positive scenes failed |
|---|---|---|---|---|---|---|---|---|---|---|
| rG1 | PASS | PASS | PASS | FAIL | FAIL | FAIL | FAIL | FAIL | 1 (`n42` chain) | 5 |
| rC | PASS | FAIL | FAIL | FAIL | FAIL | FAIL | FAIL | FAIL | 6 | 5 (same scenes) |

On blind data, false channels on closed depressions and pit chains drop from 6 scenes to 1, and
no positive scene is lost. Positive failures are shared with rC: wide or coarse-grid channels,
shallow narrow channels and a gap channel. These are detector-coverage limits that predate #237.

Critic in a fresh context: `thr_su84y9eijz` (Qwen 3.8 Flash, scratch `F26_critic`, prompt
`S237/prompt_critic_rG.md`).

## 2026-12-21 05:15 MSK — critic on rG1 (`thr_su84y9eijz`, `session3/critic/CRITIC_REPORT_rG.md`)

Verdict ACCEPT_PARTIAL.
- Every headline number reproduces.
- ±10 % on all 8 gate constants, and ±25 % on aspect/lens/compact, give bit-identical outputs on
  59 scenes.
- No leakage.
- The equal-depth-water end test, NaN-band ends, branch arms and coarse grids all held up under
  attack.

Findings:
- **F1 (major).** Closed-depression rejection acts only when bracketing isobaths enclose the
  feature (`br_all_closed`). A flat pit that no isobath encloses is emitted (aspect 3.5 → 1 axis;
  aspect 8 → 2 axes). Every battery pit had an enclosing loop, because the spec required >= 2
  levels to cut the feature.
- **F6.** On the 11 real tune charts, ablating any post-rC gate changes nothing: tune output is
  bit-identical. The gains of rounds rD–rG are synthetic-only.
- **F5.** `0.02·z_rng` in T is a live acceptance knob. ×2.5 drops pooled recall to 0.2765 < 0.28.
- **F7.** The `GAP_SIG_FRAC` disjunct decides no open scene. **F2.** `REQUIRE_SOUNDING` is dead code.
- **Stale logs.** The `rG1_open/limits.log` handed to the critic were made by `verify_candidate.sh`
  on the pre-regeneration sets. Fixed: `verify_candidate.sh` now uses the `*_os` sets, and the rG1
  re-log `rG1v_*` matches the critic's replay. The rG1 decision used `score_os.sh` on the
  consistent sets and is unaffected.

Orchestrator follow-up:
- `S237/make_open8.py` → `F21/limit_controls8`: contour interval coarser than the feature relief.
  - F1 reproduces partly: the capsule pit is emitted by rC and rG1; the rectangle pits are not.
  - New finding: two sounding-only channels (relief 3–3.5 m, normal soundings, no isobath within
    2 w) are **lost by every version, rC included**.
  - Control experiment: the same channel with 2 m contour levels is found (IoU 0.57–0.70); with
    the coarse levels it is lost, at either tilt.

  Channels shown only by soundings are common on real charts. The spec had no such class.
- Spec extended (`CLASS_SPEC_237.md`, v1 kept):
  - new positive class P5 sounding-only channel;
  - N2 must include no-isobath pits;
  - the >= 2 levels rule is waived for those.

  The generator is asked for `closed_v4` and `final_blind4` (P1–P5, N1–N4, 27 scenes each).
- Round rH: three runs from rG1, scratches `F27/rH{1,2,3}`, addendum `AXIS_RULE_237_rH.md`.
  Executors get:
  - the class extension;
  - the closed_v3 per-class verdict;
  - the critic findings at class level;
  - `limit_controls7`, `limit_controls8`;
  - targets 16 (lc7/lc8) and 17 (per-chart real-tune effect of every change).

  Decision rule as for rG, on closed_v4 instead of closed_v3. A winner runs `final_blind4` once,
  then a critic.

### 2026-12-21 05:20–05:50 MSK: OpenCode Go limit, battery v4 completed by the orchestrator

- **OpenCode Go 5-hour limit hit at ~05:25** (HTTP 429, retry after ~2 h 14 min).
  - The generator thread (thr_gadbdpuyd2) stopped mid-build: `closed_v4` had 13/27 scenes and no
    `final_blind4`.
  - rH2 exited after 673 s with `axis_prototype.py` unchanged. rH1/rH3 were stalled and killed.
  - No rH result exists; all three scratches were reset (runs/ cleared, prototype = rG1).
- **The orchestrator ran the generator's own `make_battery_v3.py`** with three mechanical bug
  fixes. The pre-fix copy is `make_battery_v3_pre_orchfix.py`. No recipe parameter, class mix or
  seed was changed.
  1. P5: the push of the axis toward the deep edge used the corner-projection slack. A rotated
     axis could leave the grid, giving an empty channel mask and a crash. The shift is now capped
     so both endpoints stay `keep` inside the grid.
  2. P5 / N2 no-isobath: a level set with fewer than 2 levels is rejected and redrawn, because
     `grid_to_chart` needs ≥ 2 levels.
  3. `write_set` now runs the set validator on every built scene and redraws on failure. One P1
     was not open at either end and was redrawn.
  - Scene names after p13 differ from the interrupted build because redraws consume RNG.
- **closed_v4** (seed 23761):
  - 27 scenes, validator 27/27 PASS.
  - Judge selftest: truth oracle PASS for all 9 classes; every mutation detected; 0 selftest
    failures.
- **final_blind4** (seed 23763):
  - 27 scenes, built blind.
  - The orchestrator saw only the validator summary (0 failures) and the selftest line
    (0 failures). Not opened, not scored.
- **References on closed_v4** (per scene, orchestrator only):

  | | rC | rG1 |
  |---|---|---|
  | failing negative scenes | 6 (2 N2, 3 N3, 1 N4) | 1 (n21, N2) |
  | positive fails (same 7 scenes) | p11, p13, p32, p42, p51, p52, p53 | same |
  | class verdict FAIL | N2, N3, N4, P1, P3, P4, P5 | N2, P1, P3, P4, P5 |

  All P5 scenes are lost by both versions, which confirms the lc8 finding on an independent set.
- **Open/consistent sets with lc7/lc8** (`score_os.sh`, 79 scenes): rC 59 ok, rG1 74 ok.
  rG1's fails:
  - lc7 `o7_ch_into_basin3`: mincov 0.76;
  - lc8 capsule pit emitted;
  - both lc8 sounding-only channels lost (0 cells);
  - closed3_os `c3_flatpit_long`: 3,938 cells.
- The rH addendum's closed verdict table was replaced by the closed_v4 verdict for rG1 before any
  rH run. Relaunch of rH1–3 (run ids `S237_rH{1,2,3}b`) is scheduled on Legion at 07:50 MSK
  (`S237/orch/launch_rHb.sh`).

### 2026-12-21 07:50–09:00 MSK: round rH result, rI plan

- **rH1–3 relaunched at 07:50** (run ids `S237_rH{1,2,3}b`).
  - rH1: exit 0 after 2,311 s, sha `ed29ba4a`.
  - rH2: exit 0 after 2,537 s, sha `d90b5064`.
  - rH3: timeout (exit 124), prototype unchanged (= rG1).
- **Orchestrator scoring** (`S237/orch/os4_*`, `cv4_*`, `ver_*`):

  | | open/consistent sets (79) | closed_v4 class FAIL | closed_v4 failing scenes | tune |
  |---|---|---|---|---|
  | rC | 59 ok | N2 N3 N4 P1 P3 P4 P5 | 6 neg + 7 pos | (ref) |
  | rG1 | 74 ok | N2 P1 P3 P4 P5 | 1 neg + 7 pos | DRGARE 1,681, R .2847 |
  | rH1 | 76 ok | N2 P1 P3 P4 P5 | n21 + 8 pos (loses p33, which rC passes) | DRGARE 1,616, R .2847 |
  | rH2 | 77 ok | P1 P3 P4 P5 | 0 neg + 7 pos (the rC set) | tune bit-identical to rG1 |

  rH2 remaining open fails:
  - lc8 `o8_channel_noiso2` (curved sounding-only channel, cov 0.04);
  - closed3_os `c3_flatpit_long`.
- **`c3_flatpit_long` is spec-inconsistent and is excluded from now on.**
  - The ellipse (semi-axis 900 m at 70°) leaves the grid at both ends, y −46…1646 m on a 1,600 m
    grid.
  - By the class definition this is a feature that leaves the scene, about 5.7 widths long, so
    the label is ambiguous. Every version fails it; no decision used it.
- **Decision rule:** rH1 is disqualified: it loses p33 and fails N2. rH2 meets the closed
  conditions:
  - N1–N4 PASS;
  - no rC-passed positive lost;
  - fewest failed scenes.

  Open target 16 is only partly met (the curved lc8 channel). **No strict winner; rH2 is the
  best run.**
- **Open reproduction of the closed P5 failure:** `S237/make_open9.py` → `F21/limit_controls9`.
  - Built with the generator's own P5/N2 recipes at seed 23771 (not used by any closed or blind
    set): 6 P5 + 3 N2. Judge selftest 0 failures.
  - rC, rG1 and rH2 all fail all six P5 scenes. rH2 finds each channel as one axis, but:
    - the centre is 30–80 m off, toward the deep side of the tilted background;
    - coverage is 0.04–0.45 and the width ratio 1.9–3.6.

    rH2's sounding-only rule fits the lc8 straight channel only.
  - Room on both sides of the axis is ≥ 1.5 widths at mid-length in every lc9 and closed_v4 P5
    scene, so the scenes are fair.
- **Round rI**, launched 08:59: three runs from rH2, scratches `F28/rI{1,2,3}`, addendum
  `AXIS_RULE_237_rI.md`. Executors get:
  - the closed_v4 verdict of rH2 per class;
  - lc9 (manifest without params.json);
  - target 18;
  - target 16 still open on the curved lc8 channel.

  The RESULTS.md given to executors is rG base + rH2 section + rH1 section ("not selected").
  Decision rule as for rH.

### 2026-12-21 09:00–09:50 MSK: round rI result, rJ plan

- **rI1–3 finished.**

  | run | time | exit | sha |
  |---|---|---|---|
  | rI1 | 1,821 s | 0 | `8be55a83` |
  | rI2 | 1,785 s | 0 | `ba593172` |
  | rI3 | 2,426 s | 0 | `0a03cbef` |

  On real charts, every rI run is bit-identical to rG1: DRGARE no-label 1,681, R .28, corrected
  R .36, FAIRWY 1698 R .90.

  | run | open/consistent (79) | lc9 | closed_v4 FAIL classes | closed_v4 failing scenes |
  |---|---|---|---|---|
  | rI1 | 75 ok, loses `c2_shallow_bend`, `c3_shallow_drying` | PASS | P1 P4 P5 | 4 |
  | rI2 | 77 ok | PASS | P1 P3 P4 P5 | 5 |
  | rI3 | 77 ok | PASS | P1 P4 P5 | 4 (p11, p13, p42, p51) |

  rI1 is disqualified on the open sets. **rI3 is the best run.** Its remaining failures:
  - closed_v4 positives are a strict subset of rC's;
  - N1–N4 PASS;
  - p51 fails on IoU only;
  - target 16 is still open: the lc8 curved channel `o8_channel_noiso2` is lost.

  No strict winner.
- **Open reproduction of the target 16 failure:** `S237/make_open10.py` → `F21/limit_controls10`.
  - 4 bent sounding-only channels and 2 bent closed troughs. The levels are checked at build
    time: no level within 2 w of a channel axis or within 1 w of a trough.
  - rH2, rI2 and rI3 emit the chord of every bend: axis 120–420 m from the centreline, coverage
    0.02–0.12. rC finds nothing, and emits the smooth trough.
  - The judge selftest cannot run on lc10: the manifest has no class field (IndexError). lc10 is
    scored with `axis_score` (cov ≥ 0.8, IoU ≥ 0.4, negatives 0/0), like the other limit sets.
- **Round rJ**, launched 09:48: three runs from rI3, scratches `F29/rJ{1,2,3}`, addendum
  `AXIS_RULE_237_rJ.md`. Executors get:
  - the closed_v4 verdict of rI3 per class;
  - lc10;
  - target 19.

  RESULTS.md = rH base + rI3 section + rI1/rI2 sections ("not selected").

### 2026-12-21 10:00–10:45 MSK: round rJ, budget stop, final_blind4 once, acceptance

- **rJ2** (exit 0, 1,432 s) accepted no code change and reported a measured negative. The curved
  sounding-only targets are under-determined by the chart.
- **Orchestrator check** (`/tmp/sndcheck.py`, soundings within 0.35 w of the axis):
  - lc8 and lc10 bent channels have 2–4 bed soundings over about 14 widths. `grid_to_chart`
    sounding selection is shoal-biased, so even `--sounding-step 1` gives 4.
  - The generator's lc9 P5 scenes have 13–30.
  - **Orchestrator error:** the lc8 `o8_channel_noiso2` and lc10 bent-channel positives are
    withdrawn from targets 16 and 19 as under-observed. The lc10 troughs stay as negatives.
- **New open defect.** On `make_open10b.py` (lc10b, sounding step 1), rI3 emits the bent closed
  smooth trough (1 axis / 676 cells). The step-3 version is rejected.
- **The author stopped paid runs.** The OpenCode monthly budget was spent overnight.
  - rJ1 and rJ3 were killed mid-run; no result.
  - No further executors or critic.
- **Decision.** After the withdrawal, rI3 meets every valid open target: 1–10, 12–14, 16 on its
  valid scenes, 17 and 18. On closed_v4:
  - N1–N4 PASS;
  - its positive fails are a subset of rC's;
  - it has the fewest failed scenes.

  **rI3 is the session-3 winner.** Frozen as `S237/cand/winner_rI3.py`, sha `0a03cbef...`.
- **final_blind4, run once** (`S237/orch/FINAL_BLIND4_once.log`), winner and rC reference:

  | | rI3 | rC |
  |---|---|---|
  | class FAIL | P1 P3 P4 P5 | N2 N3 N4 P1 P3 P4 P5 |
  | no-channel scenes with a false axis | 0 of 12 | 5 of 12 |
  | positive scenes failed | 6 of 15: p11, p31, p32, p41, p42, p51 (centre only) | 8 of 15 |

  Every rI3 positive fail is also an rC fail. The blind set confirms the closed-set result: closed
  depressions are fixed and no channel class regressed. Positive classes P1, P3, P4 and P5 remain
  partly lost.
- **No independent critic on rI3** (budget). The rG critic finding F6 still holds: on the 11 real
  tune charts every post-rC change is bit-identical (P .15, R .28, corrected R .36, no-label
  DRGARE 1,681, FAIRWY 1698 R .90).
- **Accepted as the #237 research candidate, not promoted.** `src/`, v12, `tools/run_battery.py`
  and product defaults are unchanged.
