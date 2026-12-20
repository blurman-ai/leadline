# #237 executor rB — channel acceptance from chart soundings/isobaths (no global depth gate)

Final: `axis_prototype.py`, sha256 `1adfc9c526af7ef669a9af1609a78055faea852d3830d17c6a4497425cb6d63f`.
Start 18:39:33 UTC; final verification 19:32:59 UTC (53.4 min). Reads only `META/CONTOUR/SOUNDING`
through `_load_sources`, and `feat['z_p1']`. No DRGARE/FAIRWY/DEPARE/WALL/LAND/d_wall/d_land,
no chart/rcid literals, no per-chart overrides. Python stdlib + numpy only.

## Method (every threshold, unit, source)

1. **Ridge seed and axes** (unchanged from #236/R2): scale-space depth-ridge Hessian on `z_p1`
   with Gaussian scales `SIGMA_CELLS=(1.6,2.4,3.6,5.4,8.1,12.1)*dx`
   (`R_MIN=0.030` of `sigma^2/z_rng`, NMS `1.1*dx`; `z_rng=p95-p5` of TIN depth is the local
   chart depth scale only, never an acceptance gate). Paths resampled at `1.0*dx`, smoothed
   `PATH_SMOOTH=3` vertices; width refined 3 iterations on `0.5*dx` profile, clipped
   `[2dx, 1.15*w0]`, recenter bounded `0.75*w`. Axis gates: supported length `>=8*dx`,
   supported length `>=1.2*median(width)`.
2. **TIN per-section evidence** (contract fields, raw `z_p1` at independent-scorer offsets):
   center median at `w*[-0.25,-0.125,0,0.125,0.25]`, left/right at `-/+w*[0.75,1,1.25,1.5]`;
   `margin_m=center-max(left,right)`, `relief_m=center-min(left,right)`, `n_samples`.
   Missing group -> `insufficient` with `None` numbers. Significance threshold
   `T=max(0.02*z_rng, 0.5 + 0.01*depth)` m: 0.5 m + 1% depth is published S-57 CATZOC A1
   vertical uncertainty; `0.02*z_rng` is 2% of the local TIN depth range.
3. **Per-section source evidence** (chart soundings + isobaths):
   - `s_snd` = median nearest-neighbour spacing of chart soundings (m; local survey spacing).
     Sounding window `win = min(max(0.5*w, 1.0*s_snd), 0.6*w)` m square around the section
     (between half-width and 0.6 emitted width, never more than one local sounding spacing).
   - A sounding in the window supports the section only if its depth
     `zs >= cz - max(0.5 + 0.01*cz, 1.0*relief_m)`: the sounding must reach at least the
     shallower bank level (within CATZOC A1 + relief). Soundings on the shallow bank/basin rim
     contradict a TIN-inflated centre (flat_pit) and do not count.
   - Isobath bracket: one source contour level `L < center_z` crossing the transverse segment
     on both sides within `1.5*w` (chart contour interval/levels, width in m).
   - `supported` = source-constrained and `margin>T`; `weak` = source-constrained and
     `0<margin<=T` (weak emits no cells); `absent` = `margin<=0`; `insufficient` = missing TIN
     samples or unconstrained by chart sources. Short unconstrained gaps between supported
     sections are bridged if length `<=2.0*s_snd` (two local sounding spacings).
4. **Axis gates after evidence**:
   - **Sounding-chain gate** (`REQUIRE_SOUNDING`): at least one supported section of the axis
     must be directly supported by a consistent chart sounding (`source='sounding'`). Purely
     isobath/TIN-interpolated ridges inside a closed flat basin (flat_pit) are rejected.
   - **Longitudinal hump gate** (#236): reject if central-half centre depth exceeds both
     outer-quarter medians by `>0.50*median(relief)`.
   - **Plateau-rim gate** (`PLATEAU_FRAC=0.5`): reject if an adjacent one-sided plateau
     continuation around the longest supported run has length `>=0.5*run_len`; plateau section
     means centre `>=0.85*run median`, `margin<=0`, and the deeper flank within
     `0.05*median(relief)` of the centre (flat bottom continues on one side).
   - No `DEEP_FRAC` and no chart-wide depth quantile/percentile gate.
5. **Cells**: rectangular strips of half-width along runs of consecutive `supported` sections
   only; `_clean_cells` drops axisless components and cells outside the scorer-equivalent
   supported corridor. 0 validation errors, 0 stray cells, 0 axisless components on all runs.

## Version table

| version | change | tune cells / int | pooled P / R / IoU | corrected P / R / IoU | no-label DRGARE | AU 2281 R | controls / limits |
|---|---|---|---|---|---|---|---|
| R2 prior | R2 rule | 85,191 / 12,812 | 0.15 / 0.28 / 0.11 | 0.15 / 0.36 / 0.12 | 1,681 | 0.23 | pass; flat_pit 2 axes/1,699 cells FAIL |
| V1a | + weak cells, widened sounding window | 100,302 / 14,059 | 0.14 / 0.30 / 0.11 | 0.14 / 0.39 / 0.11 | 2,363 FAIL | 0.26 | controls pass; limits pass (flat_pit 0) |
| V1b | same, weak cells off | 88,506 / 13,151 | 0.15 / 0.28 / 0.11 | 0.15 / 0.36 / 0.12 | 2,274 FAIL | 0.24 | pass |
| V2 | R2 + plateau-rim gate only | 85,191 / 12,812 | 0.15 / 0.28 / 0.11 | 0.15 / 0.36 / 0.12 | 1,681 | 0.23 | pass; flat_pit 0 |
| V4 | + extra scales, spacing window 397 m, chain + consistency 0.5*relief | 90,164 / 14,036 | 0.16 / 0.30 / 0.11 | 0.15 / 0.39 / 0.12 | 2,312 FAIL | 0.30 | controls/limits pass |
| **final** | **6 scales, width-capped sounding window, consistency=relief, chain, plateau** | **85,966 / 13,163** | **0.15 / 0.28 / 0.11** | **0.15 / 0.36 / 0.12** | **1,681** | **0.25** | **all pass** |
| E (rejected) | final + scales 18.1,27.1 cells | 133,811 / 24,211 | 0.181 / 0.524 / 0.155 | 0.158 / 0.680 / 0.15 | 2,093 FAIL | 0.64 | controls/limits pass; no-label bar broken |

Runtime final: 61.8 s total all 11 tune charts (AU439145 22.0 s; limit ≤300 s).

## Final tune measurements (`runs/axis_eval_final_tune.json`)

| chart | cells | int | P | R | IoU | corrR | no-label DRGARE | axes | s |
|---|---|---|---|---|---|---|---|---|---|
| au439145 | 21,403 | 3,855 | 0.18 | 0.25 | 0.12 | 0.25 | 62 | 15 | 22.0 |
| au5cpt01 | 772 | 198 | 0.26 | 0.02 | 0.02 | 0.00 | 0 | 1 | 1.0 |
| au5has01 | 3,406 | 32 | 0.01 | 0.63 | 0.01 | 0.63 | 984 | 7 | 1.6 |
| gr5qqk01 | 5,959 | 123 | 0.02 | 0.38 | 0.02 | 0.38 | 0 | 8 | 3.9 |
| jp44monc | 13,299 | 0 | 0.00 | 0.00 | 0.00 | 0.00 | 320 | 12 | 7.2 |
| jp54monc | 1,225 | 0 | 0.00 | 0.00 | 0.00 | 0.00 | 0 | 5 | 2.4 |
| no3b1208 | 12,055 | 4,106 | 0.34 | 0.36 | 0.21 | 0.36 | 0 | 8 | 7.5 |
| ru5ntl01 | 7,719 | 433 | 0.06 | 0.83 | 0.06 | 0.83 | 0 | 21 | 4.6 |
| us5balad | 5,918 | 3,681 | 0.62 | 0.94 | 0.60 | 0.94 | 0 | 4 | 4.7 |
| us5balae | 6,778 | 705 | 0.10 | 0.29 | 0.08 | 0.29 | 298 | 1 | 3.7 |
| us5balaf | 7,432 | 30 | 0.00 | 0.37 | 0.00 | 0.37 | 17 | 12 | 3.3 |
| **POOLED** | **85,966** | **13,163** | **0.153** | **0.285** | **0.111** | **0.364** | **1,681/9,953** | | **61.8** |

Corrected pooled: cells/tune 35,590, int 12,965, P 0.151, R 0.364, IoU 0.119. Contract:
0 validation errors, 0 stray, 0 axisless on every chart. AU 439145 DRGARE 2281: 3,855/15,497
(0.245), AU P 0.18, 15 axes.

## Named cases (`runs/final2_cases.log`)

FAIRWY 1698 (RU5NTL01) recall **0.90** (>=0.80); FAIRWY 1697 recall 0.42.
`ru5ntl01_axis9_real_1p6m` coverage **0.92** (>=0.70), nearest candidate supported/sounding,
median margin 4.06 m. `ru5ntl01_axis1_artifact` coverage **0.00** (no soundings/isobaths; all
30 ref points unmatched). `ru5ntl01_axis21_shallow_wide` not emitted (coverage 0.00, partly
observed wide trough; insufficient/weak soundings).

US5BALAD axes 1–11 (rule decision: an axis is emitted only if it has a supported run of
`>=max(8dx,1.2*width)` and at least one consistent sounding-supported section; weak sections
emit no cells; candidate margins from case_eval):

| ref axis | candidate decision | median margin m | coverage | note |
|---|---|---|---|---|
| 0 DRGARE | keep | 5.25 | 0.91 | supported bracket/sounding |
| 1 | **accept partial** (compact shallow axis emitted, 4 axes total) | 0.82 | 0.56 | sounding-constrained, margin 0.82>T≈0.56 |
| 2 | reject (not emitted) | 0.34 | 0.00 | margin below local A1 threshold / compact gate |
| 3 | reject | 0.30 | 0.00 | below threshold |
| 4 | reject | 0.71 | 0.00 | no candidate within 2dx/0.25w; axis dropped |
| 5 | reject | 0.32 | 0.00 | below threshold |
| 6 | reject | 0.40 | 0.00 | below threshold |
| 7 | reject | 0.12 | 0.00 | below threshold |
| 8 | **accept partial** | 0.60 | 0.51 | sounding-constrained |
| 9 | accept partial (candidate axis near ref) | 0.61 | 0.56 | sounding/bracket |
| 10 | reject | 0.16 | 0.00 | below threshold |
| 11 | reject | -0.03 | 0.00 | centre not deeper than banks |

## Open controls (`runs/axis_eval_final2_controls.json`)

| control | kind | cells | axes | IoU | cov | dmean m | wr |
|---|---|---|---|---|---|---|---|
| straight_dx10 | channel | 2550 | 1 | 0.94 | 1.00 | 2.0 | 1.01 |
| rot30_dx10 | channel | 2527 | 1 | 0.84 | 1.00 | 0.9 | 1.00 |
| bend_dx10 | channel | 2973 | 1 | 0.84 | 1.00 | 1.7 | 1.01 |
| branch_dx10 | channel | 3253 | 2 | 0.80 | 1.00 / 0.97 | 4.2 / 5.4 | 1.01 / 0.97 |
| straight_dx20_wide | channel | 898 | 1 | 0.94 | 1.00 | 7.9 | 0.93 |
| basin_dx10 | basin | 0 | 0 | — | — | — | — |
| flat_dx10 | flat | 0 | 0 | — | — | — | — |

All channel targets met (cov≥0.80, dmean≤max(2dx,0.3w), wr∈[0.5,2.0], IoU≥0.40; basin/flat 0).

## Limit controls (`runs/axis_eval_final2_limits.json`)

| control | result |
|---|---|
| shallow_real_dx10 | retained: 1 axis, 823 cells, IoU 0.66 (≥0.40), cov 0.99, dmean 5.1 m, wr 0.72 |
| flat_pit_dx10 | **0 axes / 0 cells** (was 2 axes / 1,699 cells in R2) |
| pit_chain_dx10 | 0 axes / 0 cells |
| nan_strip_dx10 | 1 axis, 2,398 cells, **0 cells inside NaN strip x∈[870,930] m** |
| wall_gap_dx10 | 0 axes / 0 cells |
| quay_gap_dx10 | 0 axes / 0 cells |

## Source-support census (final, all 11 tune charts; `runs/final_census.txt`)

Counts are axis sections (`points`), split by whether the section lies inside the tune control
union (`in`) or outside (`out`).

| region | total | sounding | bracket | bridged | unconstrained/other (`none`) |
|---|---|---|---|---|---|
| inside control | 1,142 | 646 | 320 | 48 | 128 |
| outside control | 6,939 | 5,868 | 399 | 120 | 552 |

Inside control by status: supported 970 (sounding 607, bracket 315, bridged 48), weak 20,
absent 91, insufficient 61. Outside: supported 5,218 (sounding 4,716, bracket 382, bridged 120),
weak 380, absent 856, insufficient 485. Only 6.3% of sections are unconstrained (`none`) and
they emit no cells; 8.8% of inside sections are unconstrained, 8.0% outside. Where chart data
do not constrain a channel (sparse soundings and no closing isobath), the rule returns
`insufficient` (unknown), except short gaps ≤2 local sounding spacings between supported
sections are bridged; it never emits a silent success there.

## Rejected hypotheses / causes

- **Weak sections emitting cells** (V1a): us5balae +526 int but +2,598 cells, us5balad +0 int
  and +3,168 cells, no-label DRGARE 2,363 > 1,681. Rejected: weak = source-observed but below
  local A1 significance; cells stay supported-only.
- **Widening sounding window by local spacing without width cap** (V1b/V4): AU recall
  +0.01–0.07, no-label DRGARE +593–631 (new near-shore axes in no-label dredged areas 2088/2285).
  Rejected; final window is `min(max(0.5w, s_snd), 0.6w)`.
- **Sounding consistency tolerance 0.5*relief**: rejected bend control (its only sounding is
  outside box and border soundings were too shallow) and cut AU support. Final tolerance
  `1.0*relief` (sounding at least as deep as the shallower bank).
- **0.6w window without spacing floor**: rejected bend_dx10 (only deep sounding 92 m from axis
  end vs w/2=89 m). Final window floor `1.0*s_snd`.
- **Extra coarse scales (18.1, 27.1 cells)** (rejected variant E): huge recall/precision gains
  (AU R 0.64, no3b R 0.79, pooled P 0.181, corrected R 0.680, flat_pit still 0 via sounding
  chain), but no-label DRGARE 2,093 > 1,681 hard bar and runtime ~114 s; rejected because hard
  target takes precedence over stretch.
- **Raising MIN_ASPECT to ≥1.45**: would drop no3b1208 axis3 (aspect 1.38, ~900 truth cells)
  and/or compact real axes; plateau-rim + sounding-chain rules remove flat_pit without it.
- **Wider plateau rule / aspect alone**: AU ax11 (plateau frac 0.70) and compact natural axes
  exist; combined with sounding chain and exact `abs(max(flank)-centre)` plateau definition
  flat_pit is rejected without losing control channels.

## Written target status (honest)

| target | result | status |
|---|---|---|
| 1 cases: FAIRWY 1698 recall ≥0.80 | 0.90 | **met** |
| axis9_real coverage ≥0.70 | 0.92 | **met** |
| axis1_artifact coverage == 0.00 | 0.00 | **met** |
| US5BALAD axes 1–11 rule decision + margin | reported above | **met** |
| 2 open controls channel cov≥0.8, dmean, wr, IoU≥0.4; basin/flat 0 | all met (table) | **met** |
| 3 limits: shallow_real retained IoU≥0.4 | 0.66 | **met** |
| flat_pit, pit_chain, wall_gap, quay_gap 0 axes | 0 / 0 / 0 / 0 | **met** |
| nan_strip 0 cells in x∈[870,930] m | 0 | **met** |
| 4 tune no-label DRGARE ≤1,681 | 1,681 (at boundary) | **met (no margin)** |
| pooled R ≥0.28; corrected R ≥0.36 | 0.285 / 0.364 | **met** |
| contract clean every chart; runtime ≤300 s | 0 errs/stray/axisless; 61.8 s | **met** |
| stretch AU 2281 R ≥0.30 and pooled P ≥0.17 | AU R 0.25, pooled P 0.153 (variant E reaches 0.64/0.181 but breaks no-label bar) | **missed** |

## Limits / unresolved defects

- no-label DRGARE sits exactly at the 1,681 bar; any widening of source support on AU pushes it
  over (new near-shore axes in no-label DRGARE 2088/2285).
- AU439145 2281 middle remains largely unconstrained/insufficient with 6 scales; wide 400–800 m
  flat channels need coarse scales that also activate shallow natural/no-label ridges
  (au5has01, us5balae, jp44monc, AU), so recall 0.25 is capped by the no-label budget.
- Wide flat-bottom basin variants could defeat the sounding chain if a variant places a
  consistent sounding inside a flat pit; plateau-rim gate does not catch a medial-axis ridge
  generated by coarse scales (extra-scale variant rejected, so not active here).
- Bracket test is still a single transverse line at 1.5w and ignores contour orientation/topology;
  iso-date/uncertainty from S-57 CATZOC metadata is not read (sanitized chart has no CATZOC).
- No-label false cells on au5has01 (984), jp44monc (320), us5balae (298), AU (62), us5balaf (17)
  are observed natural/shallow features outside labeled controls, not triangulation-only shapes.
- Runtime 61.8 s is fine; AU 22 s.

## Ordered next checks

1. Add contour-orientation/topology evidence (parallel along-axis isobaths vs closed ring) to
   replace sounding-chain-only rejection of flat basins and allow coarse scales for wide AU
   channels without triggering no-label shallow ridges.
2. Per-section local relief threshold using local sounding spacing / CATZOC (e.g. margin >
   k*survey_accuracy + slope*dx) to raise AU/wide-channel support without the 0.6w cap.
3. Re-measure variant E with a local-retention rule that removes no-label shallow axes on
   au5has01/us5balae/AU while preserving AU wide-channel recall; target pooled P≥0.17 with
   no-label ≤1,681.
4. Audit au5has01/us5balae no-label cells (they are sounding-supported wide natural features);
   decide whether a sounding-chain density condition separates maintained fairways from natural
   channels without labels.

## Files changed

- `axis_prototype.py` — final classifier (sha above).
- `RESULTS.md` — this report.
- Diagnostics/runs: `runs/axis_diag_r2.txt`, `runs/plateau_diag.txt`, `runs/final_census.txt`,
  `runs/final_tune.log`, `runs/final2_cases.log`, `runs/axis_eval_final_*.json`,
  `runs/axis_eval_E_*.json`, `runs/S_*.log`, `runs/candidates/*`.

---

# #237 executor rC — contour-only channels, pit chains and data gaps (second iteration)

Final: `axis_prototype.py`, sha256 `9d6d99fef407c7f98af6dbb41e78f1016192a686ebb6213737fa8bf5149e43a2`.
Final verification 20:13 UTC. Reads only `META/CONTOUR/SOUNDING` through `_load_sources` and
`feat['z_p1']`; no DRGARE/FAIRWY/DEPARE/WALL/LAND/d_wall/d_land, no chart/rcid literals, no
per-chart overrides. Python stdlib + numpy only. rB's record above is retained unchanged.

## Method (all thresholds, units, class reason)

Unchanged from rB unless listed: ridge scales `SIGMA_CELLS=(1.6,2.4,3.6,5.4,8.1,12.1)*dx`, `R_MIN=0.030`,
NMS `1.1*dx`, resample `1*dx`, path smooth 3 vertices, width refinement 3 iterations on `0.5*dx`,
width cap `1.15*w0`, recentre `0.75*w`; axis length `>=8*dx` and `>=1.2*median(width)`; evidence
offsets `w*[-0.25,-0.125,0,0.125,0.25]` and flank `-/+w*[0.75,1,1.25,1.5]`; significance
`T=max(0.02*z_rng, 0.5 m + 0.01*depth)` (`z_rng=p95(z)-p5(z)`; CATZOC A1 vertical uncertainty
0.5 m + 1%); sounding consistency `zs >= cz - max(0.5+0.01*cz, 1.0*relief)`; sounding window
`min(max(0.5w, 1.0*s_snd), 0.6w)`; bracket crosses one source level `L<cz` on both flanks within
`1.5w`; unconstrained bridge `<=2.0*s_snd`; longitudinal hump `>0.50*median(relief)`; plateau-rim
`>=0.5*run_len`.

rC changes:

1. **No sounding requirement (removed `REQUIRE_SOUNDING`).** Source constraint is one consistent
   chart sounding OR a two-sided isobath bracket. Reason: a channel described by isobaths is
   already constrained by depth geometry; requiring a sounding is not a channel criterion (it
   rejected `o2_contour_channel_dx10` and the contour-only copies of straight/bend/branch/wide/
   shallow controls). `supported` = constrained and `margin>T`; `weak` = constrained and
   `0<margin<=T` (no cells); `absent` = `margin<=0`; `insufficient` = missing TIN depth or
   unconstrained (unknown, no cells).

2. **Centre-depth continuity gate (pit chain).** For an interior measured gap between two
   supported runs, where every gap section has finite TIN margin and `margin <= threshold_m`
   (not a demonstrated trough), reject the axis if the gap median centre depth is shallower than
   the smaller of the two adjacent supported-run maximum centre depths by
   `>= HUMP_FRAC * median(adjacent relief)` (`HUMP_FRAC=0.50`, metres/relief). Reason: a chain of
   separate closed pits returns its centre depth to bank level between depressions; missing or
   unconstrained depth is never treated as a bank return, so data gaps are not rejected here.

3. **Compact closed-isobath gate (single pit / basin / separate pits).** Source contour edges are
   grouped into connected components per level (degenerate zero-length edges ignored); a component
   is closed only when every vertex has degree 2. For a closed component compute the dimensionless
   isoperimetric quotient `P^2/A` (circle `4*pi = 12.57`; ellipse aspect 4 ≈ 23.4; a capsule
   channel aspect `a` has `P^2/A ≈ 4a`). Each bracket-supported section records the components
   of the left/right bracketing edges (`bracket_comp`). Reject an axis when it has bracket
   support and **every** closed contour component bracketing its supported sections has
   `P^2/A < COMPACT_RATIO = 28.0`. Reason: a closed pit/basin is surrounded by compact closed
   isobath loops; a channel is constrained by elongated isobaths along its banks. Open or
   branching contours are never used to reject an axis. No sounding is involved.

4. **Data-gap bridging (class: missing `z_p1` across a channel).** Two emitted axis fragments
   with supported/weak endpoints are joined when: gap length `<= BRIDGE_GAP_W * median(endpoint
   widths)` (`4.0`, metres/width); outward endpoint tangents and the gap chord are mutually
   aligned (`cos >= 0.8` on both ends and between tangents); and at least one interior sample of
   the chord has non-finite TIN depth (a real missing-depth gap). Bridge vertices spaced `1*dx`
   are evaluated with the same evidence/source rule; bridge sections over NaN remain
   `insufficient` (no cells), finite bridge sections can be `supported/weak/absent`. Reason: a
   missing-depth strip cuts the TIN ridge but not the through-going channel geometry; alignment
   plus missing depth separates it from branch arms or independent axes.

5. **Cells never on missing depth.** Final cells are `cells & np.isfinite(z_p1)`; cells remain
   rectangular strips around supported runs only, cleaned of axisless components and cells
   outside the scorer-equivalent supported corridor. Reason: a cell is a depth claim; no depth
   means no claim.

## Version table

| version | change | cases | controls / limits / limits2 | 11-chart cells / int | pooled P / R / IoU | corrected P / R / IoU | no-label DRGARE | runtime |
|---|---|---|---|---|---|---|---|---|
| rB final | rB rule, sounding chain | 1698 .90 / ax9 .92 / artifact 0 | open pass; limits pass; limits2 FAIL (contour 0 axes, pitchain 1 ax/565, nan 59 cells) | 85,966 / 13,163 | .153 / .285 / .111 | .151 / .364 / .119 | 1,681 | 61.8 s |
| V1 rejected | + end-closure + naive chain gate, no sounding, finite mask | open straight/wide 0 axes; branch lost arm; 1698 .01 | limits2 pass | not run | — | — | — | — |
| V2 | continuity drop + compact contour + finite cells | 1698 .90 / ax9 .92 / artifact 0 | open pass; limits pass; limits2 pass (contour 1.00/0.89, flatpit 0, pitchain 0, nan IoU .69/cov 1.00, NaN 0) | 85,967 / 13,163 | .153 / .285 / .111 | .151 / .364 / .119 | 1,681 | 67.3 s |
| **V3 final** | **+ data-gap axis bridging, zero-length contour-edge fix, docs** | **1698 .90 / ax9 .92 / artifact 0** | **open pass; limits pass; limits2 pass (contour 1.00/0.89, flatpit 0, pitchain 0, nan IoU .76/cov 1.00, NaN 0)** | **85,967 / 13,163** | **.153 / .285 / .111** | **.151 / .364 / .119** | **1,681** | **68.1 s** |

Final tune per-chart contract: 0 validation errors, 0 stray cells, 0 axisless components on all 11
charts; AU439145 22.6 s, total 68.1 s (≤300 s). Corrected pooled: cells 35,590, int 12,965.
AU439145 DRGARE 2281: 3,855/15,497 (R 0.25); AU P 0.18, 16 axes.

## Named cases (`runs/rC_final_cases.log`)

FAIRWY 1698 recall **0.90**; FAIRWY 1697 0.42; `ru5ntl01_axis9_real_1p6m` coverage **0.92**
(supported/sounding, median margin 4.06 m); `ru5ntl01_axis1_artifact` coverage **0.00**;
`ru5ntl01_axis21_shallow_wide` not emitted. US5BALAD rule decisions/margins unchanged from rB:
axis0 keep (5.25), axis1 partial accept (0.82), axis2 reject (0.34), axis3 reject (0.30), axis4
reject (0.71, no candidate), axis5 reject (0.32), axis6 reject (0.40), axis7 reject (0.12),
axis8 partial accept (0.60), axis9 partial accept (0.61), axis10 reject (0.16), axis11 reject
(−0.03).

## Open controls after final edit (`runs/rC_final_open.log`)

| control | cells | axes | IoU | coverage | dmean m | wr |
|---|---|---|---|---|---|---|
| straight_dx10 | 2550 | 1 | 0.94 | 1.00 | 2.0 | 1.01 |
| rot30_dx10 | 2527 | 1 | 0.84 | 1.00 | 0.9 | 1.00 |
| bend_dx10 | 2973 | 1 | 0.84 | 1.00 | 1.7 | 1.01 |
| branch_dx10 | 3253 | 2 | 0.80 | 1.00 / 0.97 | 4.2 / 5.4 | 1.01 / 0.97 |
| straight_dx20_wide | 898 | 1 | 0.94 | 1.00 | 7.9 | 0.93 |
| basin_dx10 | 0 | 0 | — | — | — | — |
| flat_dx10 | 0 | 0 | — | — | — | — |

## Limit controls after final edit (`runs/rC_final_limits.log`, `rC_final_limits2.log`)

| control | result |
|---|---|
| shallow_real_dx10 | 1 axis, 823 cells, IoU 0.66, cov 0.99, dmean 5.1 m, wr 0.72 (retained) |
| flat_pit_dx10 | 0 axes / 0 cells (plateau-rim gate; compact/chain ablation below) |
| pit_chain_dx10 | 0 axes / 0 cells (both continuity and compact-isobath gates independently) |
| nan_strip_dx10 | 1 axis, 2,398 cells, IoU 0.89, cov 1.00, **0 cells on NaN** (987 NaN cells) |
| wall_gap_dx10 / quay_gap_dx10 | 0 axes / 0 cells each |
| o2_contour_channel_dx10 | 1 axis, 3,039 cells, IoU 0.89, cov 1.00, dmean 4.6 m, wr 1.00 (retained) |
| o2_flatpit_snd_dx12 | 0 axes / 0 cells (compact closed-isobath gate) |
| o2_pitchain_dx12 | 0 axes / 0 cells (both continuity and compact-isobath gates) |
| o2_nanoblique_dx12 | 2 axes, 1,914 cells, IoU 0.76, cov 1.00, dmean 6.9 m, wr 0.96, **0 cells on NaN** (966 NaN cells) |

## Gate ablations / class reasons (target 6)

Ablation table (`runs/ablation_rC_v3.txt`; counts = axes/cells):

| scene | base | compact off | chain off | both off | plateau off |
|---|---|---|---|---|---|
| o2_contour_channel_dx10 | 1/3039 | 1/3039 | 1/3039 | 1/3039 | 1/3039 |
| o2_flatpit_snd_dx12 | 0/0 | 1/2873 | 0/0 | 1/2873 | 0/0 |
| o2_pitchain_dx12 | 0/0 | 0/0 | 0/0 | 1/565 | 0/0 |
| pit_chain_dx10 | 0/0 | 0/0 | 0/0 | 1/1012 | 0/0 |
| flat_pit_dx10 | 0/0 | 0/0 | 0/0 | 0/0 | 0/0 (all geo off 2/1699) |
| straight_dx10 | 1/2550 | 1/2550 | 1/2550 | 1/2550 | 1/2550 |

Each new gate is shown on at least two open scenes and for its class meaning:
- **No sounding requirement for a bracket-constrained channel**: `o2_contour_channel_dx10`
  (1.00 cov / 0.89 IoU) plus straight, bend, branch, wide and shallow controls after deleting
  every `SOUNDING` record (`runs/adversarial_rC_v3.txt`) all keep the same axes/IoU. Deleting all
  `CONTOUR` from the contour-only channel gives 0 axes (honest unknown), not a silent channel.
- **Centre-depth continuity (pit chain)**: `o2_pitchain_dx12` and `pit_chain_dx10`, different dx
  (12 vs 10) and spacing (~321 vs 300 m); each is rejected with the compact gate disabled.
- **Compact closed-isobath loops (single closed pit/basin, also separate pits)**: rejected on
  `o2_flatpit_snd_dx12`, `o2_pitchain_dx12` and `pit_chain_dx10` with the chain gate disabled;
  accepted channels have elongated closed loops (all bracket-associated loops ≥ ~32–73 P²/A on
  the open controls vs ~12.6–22.4 on the closed pits) or open contours (never rejected).
- **Data-gap bridging + finite-depth cells**: `o2_nanoblique_dx12`, `nan_strip_dx10`, plus
  perturbed NaN geometry (below). Missing depth on a bridge stays `insufficient`; cells are
  masked by finite `z_p1`.
- **Plateau-rim (flat-bottom closed depression)**: `flat_pit_dx10` still rejected when compact
  and continuity gates are disabled; flatpit_snd is rejected by the compact-loop gate.

## Adversarial checks (`runs/adversarial_rC_v3.txt`; NaN geometry rerun below)

Source-count ablations: deleting all soundings leaves every contour-only channel retained
(shallow_real IoU 0.66, straight 0.94, bend 0.84, branch 0.80, wide 0.94, o2_contour 0.89).
Deleting all contours from shallow_real retains 1 axis IoU 0.42/cov 0.99 (soundings support it);
straight keeps 1 axis via its sparse soundings with lower IoU 0.15; contour-only/bend/branch
return 0 axes honestly.

NaN geometry on `nan_strip_dx10` (channel y≈700) and `o2_nanoblique_dx12` (diagonal channel):
| scene / perturbed NaN geometry | axes | cells | IoU | cov | NaN cells |
|---|---|---|---|---|---|
| nan_strip base vertical 70 m | 1 | 2398 | 0.89 | 1.00 | 0 |
| nan_strip vertical 120 m | 1 | 2331 | 0.86 | 1.00 | 0 |
| nan_strip diagonal 70 m | 1 | 2288 | 0.84 | 1.00 | 0 |
| nan_strip diagonal 120 m | 2 | 2048 | 0.75 | 0.91 | 0 |
| nanoblique base oblique 70 m | 2 | 1914 | 0.76 | 1.00 | 0 |
| nanoblique transverse 70 m | 2 | 1608 | 0.69 | 0.98 | 0 |
| nanoblique transverse 120 m | 1 | 1712 | 0.72 | 1.00 | 0 |
| nanoblique oblique 70 m | 1 | 1704 | 0.71 | 1.00 | 0 |
| nanoblique oblique 120 m | 2 | 1459 | 0.62 | 0.74 | 0 |
| nanoblique NaN strip along channel axis (centerline missing lengthwise) | 1 | 238 | 0.11 | 1.00 | 0 |
The last row is a measured limitation: removing depth along the axis itself is not a gap across
the channel; cells stay off NaN but recall of the striped channel area is low. Oblique 120 m
across-channel gap keeps IoU ≥0.40 but coverage 0.74 <0.80.

## Source-support census (final, all 11 tune charts; `runs/final_rC_census.txt`)

Axis sections (`points`), split by inside/outside tune control union. Source counts are for
`supported+weak` sections (every such section has a source; unconstrained sections emit no cells).

| region | total | supported | weak | absent | insufficient | sounding | bracket | bridged |
|---|---|---|---|---|---|---|---|---|
| inside control | 1,142 | 970 | 20 | 91 | 61 | 622 | 320 | 48 |
| outside control | 6,956 | 5,204 | 375 | 872 | 505 | 5,047 | 412 | 120 |

Inside insufficient 61 = 25 significant unconstrained TIN ridges (no source) + 36 missing/below;
outside 505 = 142 significant unconstrained + 363 missing/below. Where chart data do not
constrain a channel (sparse soundings and no closing isobath, or missing depth), the section is
`insufficient`/unknown and emits no cells; short unconstrained gaps (`<=2*s_snd`) and aligned
missing-depth gaps (`<=4*median width`) can be bridged, otherwise nothing is silently accepted.

## Written target status (final)

| target | result | status |
|---|---|---|
| 1 cases FAIRWY 1698 ≥0.80; axis9 ≥0.70; artifact ==0; US5BALAD decisions/margins | 0.90; 0.92; 0.00; table above | met |
| 2 open controls channel cov≥0.8, dmean, wr, IoU≥0.4; basin/flat 0 | all met (table) | met |
| 3 limits shallow_real retained; flat_pit/pit_chain/wall/quay 0; nan_strip 0 NaN cells | IoU 0.66; 0;0;0;0; 0 NaN cells | met |
| 4 tune no-label DRGARE ≤1,681; pooled R≥0.28, corrected R≥0.36; contract clean; runtime ≤300 s | 1,681; 0.285/0.364; 0 errors/stray/axisless; 68.1 s | met (no-label at boundary) |
| 5 limits2 contour retained; flatpit_snd/pitchain 0; nanoblique IoU≥0.40 & 0 NaN both dirs | cov 1.00/IoU 0.89; 0/0; IoU 0.76, 0 NaN; limits 0 NaN | met |
| 6 every gate class-based, stated on ≥2 open scenes | method + ablation/adversarial tables | met |
| stretch AU 2281 R≥0.30, pooled P≥0.17 | AU R 0.25, pooled P 0.153 | missed |

## Rejected variants / causes

- **V1 end-closure + naive chain gate** rejected as candidate: both tails of every finite synthetic
  channel return to background (straight_dx10/wide became 0 axes, branch lost an arm), and sparse
  sounding gaps on FAIRWY 1698 triggered the naive gap rule (recall 0.90 → 0.01). Cause: closure
  is not what distinguishes a channel from a pit; elongation of the constraining isobath and
  relative depth drop between closed depressions are. Replaced by compact-isobath + relative-gap
  continuity gates.
- **Contour component builder before zero-length-edge fix**: one compact pit loop with two
  degenerate duplicate-point edges had vertex degree 4, was marked open, and the compact gate
  alone did not reject `o2_pitchain_dx12` (continuity gate still did). Fixed by skipping
  zero-length edges; both gates then reject it.
- **V2 without data-gap bridging**: base `o2_nanoblique_dx12` already passed (IoU 0.69, cov 1.00),
  but perturbed 120 m transverse/oblique gaps had coverage 0.74–0.79. V3 bridging raised
  transverse 120 m and oblique 70 m to cov 1.00 (IoU 0.72/0.71); oblique 120 m remains 0.74/0.62
  (recorded limitation, not hidden).
- **Pathological NaN strip along the axis** (depth removed lengthwise, not across): IoU 0.11 with
  0 NaN cells; treated as outside the gap-across-channel class but reported as a limitation.

## Limits / unresolved defects

- no-label DRGARE is exactly at the 1,681 hard bar (same as rB); any widening of source support on
  AU risks exceeding it.
- Stretch missed: AU 2281 recall 0.25 (<0.30), pooled precision 0.153 (<0.17).
- `COMPACT_RATIO=28` is a dimensionless geometric threshold placed between compact ellipse aspect
  ~4.5 and elongated channel isobath loops; a hypothetical extremely elongated closed pit
  (aspect far above 4.5) with no flat-floor rim and no chain saddle could pass the compact gate.
  Open/branching source contours are never used to reject, conservative for chains in charts with
  open contours; such pits could rely only on plateau/hump/continuity.
- Data-gap coverage falls below 0.80 for very wide (120 m) oblique gaps; bridging requires a
  missing-depth chord, aligned endpoints among already-emitted axes, and gap ≤4 median widths.
- Bracket test still only checks a transverse segment at 1.5w, and bracket-component association
  takes the first crossing edges at the chosen level; contour orientation/topology beyond shape
  quotient is not modelled.
- Runtime 68.1 s total (AU 22.6 s), within the 300 s bar.

## Ordered next checks

1. Construct closed-pit variants of aspect 4.5–6 and open-contour pit chains to test the compact
   threshold and decide whether a flat-floor/closed-end backstop is needed.
2. Generate rotated/scaled contour-only channels with open contour ends and compact innermost
   loops; verify compact gate never rejects a genuine elongated trough when contours are open.
3. Strengthen bridging for wide oblique gaps (e.g., bridge across aligned fragments when the
   chord has missing depth plus finite-cell continuation) and recheck hidden-style coverage ≥0.80.
4. Revisit bracket topology (parallel banks vs closed elongated loop) to replace the single
   transverse segment and possibly recover AU wide-channel recall within the no-label budget.

## Files changed

- `axis_prototype.py` — final classifier, sha256
  `9d6d99fef407c7f98af6dbb41e78f1016192a686ebb6213737fa8bf5149e43a2`.
- `RESULTS.md` — this rC report (rB record retained above).
- Diagnostics/runs under scratch: `runs/rC_*`, `runs/axis_eval_rC_*`, `runs/diag*_rC.txt`,
  `runs/ablation_rC_v3.txt`, `runs/adversarial_rC_v3.txt`, `runs/final_rC_census.txt`,
  `runs/measure_*.txt`, `runs/adv_charts/` (temporary chart ablations).
