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

---

# #237 executor rD — enclosed-hollow planform gate (session 237-3)

Final: `axis_prototype.py`, sha256 `a0acd39bfd361c9fb8ee3a63bdd01aab2f076ac8cebd07826e742b0ff1b3aabc`.
Reads only `META`/`CONTOUR`/`SOUNDING` through `_load_sources` and `feat['z_p1']`; no
DRGARE/FAIRWY/DEPARE/WALL/LAND/d_wall/d_land, no chart/rcid literals, no per-chart overrides;
Python stdlib + numpy only. rB/rC records above are retained unchanged.

## Method (all thresholds, units, class reason)

Unchanged from rC (see rC section above for sources and units): ridge scales
`(1.6,2.4,3.6,5.4,8.1,12.1)*dx`, `R_MIN=0.030`, NMS `1.1*dx`, resample `1*dx`, path smooth 3
vertices, width refinement 3 iterations on `0.5*dx` (cap `1.15*w0`, recentre `0.75*w`), axis
length `>=8*dx` and `>=1.2*median(width)`; TIN evidence offsets `w*[-0.25,-0.125,0,0.125,0.25]`
and flanks `-/+w*[0.75,1,1.25,1.5]`; significance `T=max(0.02*z_rng, 0.5 m+0.01*depth)` (CATZOC
A1 0.5 m + 1% depth; `z_rng=p95(z)-p5(z)` is the local TIN depth scale only); sounding window
`min(max(0.5w,1.0*s_snd),0.6w)` m with local spacing `s_snd` (median nearest-neighbour chart
sounding spacing, m), sounding consistency `zs >= cz - max(0.5+0.01*cz,1.0*relief)` m; isobath
bracket crosses one source level `L<cz` on both flanks within `1.5w`; unconstrained bridge
`<=2.0*s_snd`; longitudinal hump `>0.50*median(relief)`; plateau-rim `>=0.5*run_len` and
`>=0.85*run_median_centre`; pit-chain continuity gap return `>=0.50*median(relief)`; closed
isobath component `P^2/A<28.0` (dimensionless quotient; circle `4*pi`); data-gap bridge
`<=4.0*median(width)` with aligned tangents (`cos>=0.8`) and missing `z_p1` on the chord.

New in rD (the only rule change):

- **Enclosed-hollow planform gate.** Two data-unit-free geometric thresholds:
  `LENS_END_FRAC=0.10` (fraction of the longest supported run length, dimensionless) and
  `LENS_END_MIN=0.80` (ratio of end width to run-centre width, dimensionless). For an axis with
  at least one bracket-supported section where **every** contour component bracketing its
  supported sections is a closed loop (an enclosed hollow with no open outlet isobath), take the
  longest supported run `[ra,rb]` of length `nrun>=6` vertices; let `wc` be the median emitted
  width in the central half `[ra+nrun/4, rb-nrun/4]`, and `wl`, `wr` the 3-vertex median emitted
  widths at `LENS_END_FRAC` of the run from each end. Reject the axis when
  `min(wl,wr) < LENS_END_MIN*wc`. Class reason: a channel has near-parallel banks, so its
  navigable width stays roughly constant up to its ends (a stadium/parallel-sided trough, end/
  centre ratio `~0.95–1.0` even for aspect 4); a closed depression — smooth bowl or flat-floored
  elongated pit — has a lens/spindle (elliptical) planform whose width tapers at both ends
  (ellipse width at 10% from the chord end is `sin(acos(0.9)) ≈ 0.44` of full width; over the
  supported run with the A1 depth cut it measures `0.63–0.74` on the open controls). The emitted
  width is the TIN half-depth crossing width (depth geometry only), so the gate requires both
  source evidence of a fully enclosed contour hollow and the lens planform. Open-contour channels
  and parallel-sided enclosed troughs are not rejected (`br_all_closed=False` or ratio `>=0.8`).

## Version table

| version | change | cases | controls open / limits 1–3 | NaN check | 11-chart cells / int | pooled P / R / IoU | corrected P / R / IoU | no-label DRGARE | AU 2281 R | runtime |
|---|---|---|---|---|---|---|---|---|---|---|
| rC final | rC rule | 1698 .90 / ax9 .92 / artifact 0 | pass / pass,pass,pass | limits 0 (987); limits2 0/0 | 85,967 / 13,163 | .153 / .285 / .111 | .151 / .364 / .119 | 1,681 | 0.25 | 68.1 s |
| rD base (rC code, limits3) | none | — | open pass / limits pass, limits2 pass; **limits3 FAIL** (`a6` 1 ax / 602 cells; `flat_long` 1 ax / 851 cells) | 0 / 0 | — | — | — | — | — | — |
| **rD final** | **+ enclosed-hollow planform gate (LENS_END_FRAC .10, LENS_END_MIN .80)** | **1698 .90 / ax9 .92 / artifact 0** | **open pass / limits pass; limits2 pass; limits3 pass (a4/a6/a11/flat_long 0)** | **limits 0/987; limits2 0/655 + 0/966** | **85,632 / 13,163** | **.1537 / .2847 / .1109** | **.1514 / .3643 / .1198** | **1,681** | **0.249** | **85.3 s** |

Per-chart contract on all 11 tune charts: 0 validation errors, 0 stray cells, 0 axisless
components; AU439145 33.5 s, total 85.3 s (≤300 s). Corrected pooled: cells 35,590, int 12,965.
AU439145 DRGARE 2281: 3,855/15,497 (R 0.249), AU P 0.181, 15 axes. The new gate removed one
no-label axis on jp44monc (rC 12 -> 11 axes) and 335 unsupported-by-truth cells with no
intersection change (13,163 both); all hard bars unchanged.

## Named cases (`runs/v1_cases.log`)

FAIRWY 1698 recall **0.90** (>=0.80; case axis18 coverage 0.91); FAIRWY 1697 0.42;
`ru5ntl01_axis9_real_1p6m` coverage **0.92** (>=0.70; supported/sounding, median margin 4.06 m);
`ru5ntl01_axis1_artifact` coverage **0.00**; `ru5ntl01_axis21_shallow_wide` not emitted
(coverage 0.00, insufficient/weak). US5BALAD rule decisions/margins unchanged: axis0 keep
(5.25), axis1 partial accept (0.82), axis2 reject (0.34), axis3 reject (0.30), axis4 reject
(0.71, no candidate), axis5 reject (0.32), axis6 reject (0.40), axis7 reject (0.12), axis8
partial accept (0.60), axis9 partial accept (0.61), axis10 reject (0.16), axis11 reject
(−0.03).

## Open controls (`runs/axis_eval_v1_o.json`)

| control | cells | axes | IoU | coverage | dmean m | wr |
|---|---|---|---|---|---|---|
| straight_dx10 | 2550 | 1 | 0.94 | 1.00 | 2.0 | 1.01 |
| rot30_dx10 | 2527 | 1 | 0.84 | 1.00 | 0.9 | 1.00 |
| bend_dx10 | 2973 | 1 | 0.84 | 1.00 | 1.7 | 1.01 |
| branch_dx10 | 3253 | 2 | 0.80 | 1.00 / 0.97 | 4.2 / 5.4 | 1.01 / 0.97 |
| straight_dx20_wide | 898 | 1 | 0.94 | 1.00 | 7.9 | 0.93 |
| basin_dx10 | 0 | 0 | — | — | — | — |
| flat_dx10 | 0 | 0 | — | — | — | — |

## Limit controls (`runs/axis_eval_v1_1.json`, `v1_2.json`, `v1_3.json`)

| control | result |
|---|---|
| shallow_real_dx10 | 1 axis, 823 cells, IoU 0.66 (≥0.40), cov 0.99, dmean 5.1 m, wr 0.72 |
| flat_pit_dx10 / pit_chain_dx10 / wall_gap_dx10 / quay_gap_dx10 | 0 axes / 0 cells each |
| nan_strip_dx10 | 1 axis, 2,398 cells, IoU 0.89, cov 1.00, **0 cells on NaN** (987 NaN cells) |
| o2_contour_channel_dx10 | 1 axis, 3,039 cells, IoU 0.89, cov 1.00, dmean 4.6 m, wr 1.00 |
| o2_flatpit_snd_dx12 / o2_pitchain_dx12 | 0 axes / 0 cells each |
| o2_nanoblique_dx12 | 2 axes, 1,914 cells, IoU 0.76, cov 1.00, dmean 6.9 m, wr 0.96, **0 cells on NaN** (966 NaN cells); contour NaN 0/655 |
| o3_closed_smooth_a4_dx10 | **0 axes / 0 cells** (hump + compact on the base; planform also lens) |
| o3_closed_smooth_a6_dx10 | **0 axes / 0 cells** (new planform gate; base emitted 1 axis / 602 cells) |
| o3_closed_smooth_a11_dx10 | **0 axes / 0 cells** (hump on the base; planform also lens) |
| o3_flat_long_snd_dx12 | **0 axes / 0 cells** (new planform gate; base emitted 1 axis / 851 cells) |
| o3_channel_pocket_dx10 | **retained**: 1 axis, 2,630 cells, IoU 0.87, cov 0.93, dmean 10.4 m, wr 0.92 |
| o3_channel_to_basin_dx12 | **retained**: 1 axis, 2,052 cells, IoU 0.62, cov 1.00, dmean 4.9 m, wr 0.94 |

## Planform-gate class evidence (must hold on ≥2 open scenes)

Measured on the emitted axes before the gate (`min(wl,wr)/wc` at 10% of the longest supported
run; `all_closed` = every bracketing contour of supported sections is a closed loop):

| open scene | class | all_closed | end/centre width ratio | decision by planform gate |
|---|---|---|---|---|
| o3_flat_long_snd_dx12 | closed flat-floored pit | yes | 0.63 | reject |
| o3_closed_smooth_a6_dx10 | closed smooth depression (aspect 6) | yes | 0.74 | reject |
| straight_dx10 | channel (enclosed parallel banks) | yes | 0.99 | keep |
| straight_dx20_wide | channel (wide, aspect ~6) | no (open contour present) | 1.00 | keep |
| bend_dx10 | channel | yes | 0.98 | keep |
| branch_dx10 arm | channel arm | yes | 0.88 | keep |
| shallow_real_dx10 | shallow narrow channel | yes | 0.92 | keep |
| o2_contour_channel_dx10 | contour-only channel | yes | 0.99 | keep |
| o3_channel_pocket_dx10 | channel with closed over-deepened pocket | no | 1.03 | keep |
| o3_channel_to_basin_dx12 | channel entering closed basin | no | 0.99 | keep |

Rejected hypotheses / causes:
- **Raising `COMPACT_RATIO` above ~38** to catch aspect 6–11 closed pits was rejected: the open
  positive `straight_dx20_wide` channel has closed bracket loops with `P^2/A` 34.3–37.4, and
  `o3_flat_long_snd_dx12` has 36.0–38.4 — the two ranges overlap, so an isoperimetric-quotient
  threshold cannot separate them; elongation quotient itself conflates aspect with planform.
- **Rejecting any axis enclosed by closed isobaths** was rejected: the open positive controls
  `straight_dx10`, `bend_dx10`, `branch_dx10`, `rot30_dx10`, `shallow_real_dx10` and
  `o2_contour_channel_dx10` all have all-closed bracket loops (their synthetic troughs are finite
  and rounded at both ends), yet are channels; their banks are parallel-sided while the pits are
  lens-shaped. Only the conjunction of closed enclosure and lens taper rejects the pits.
- **Lowering `HUMP_FRAC` to ~0.40** would catch `a6`/`a11` smooth bowls by longitudinal depth
  hump, but not the flat-floored `flat_long` pit (constant depth along its floor gives zero
  hump); rejected as insufficient for the class.

## Source-support census (final, all 11 tune charts; `runs/v1_census.txt`)

Axis sections (`points`), split by whether the section lies inside the tune control union (all
masks with `label == 'tune'`) or outside. Source counts are for `supported+weak` sections (every
such section has a source).

| region | total | supported | weak | absent | insufficient | sounding | bracket | bridged | unconstrained & significant |
|---|---|---|---|---|---|---|---|---|---|
| inside control | 1,142 | 970 | 20 | 91 | 61 | 622 | 320 | 48 | 73 |
| outside control | 6,895 | 5,145 | 375 | 872 | 503 | 5,018 | 388 | 114 | 254 |

Where chart data do not constrain a channel (no consistent sounding in the width/spacing window
and no closing isobath bracket), the rule returns `insufficient` (unknown, no cells); short
unconstrained gaps `<=2.0*s_snd` m between supported sections are bridged, and aligned
missing-depth gaps `<=4.0*median(width)` m are bridged only when `z_p1` is non-finite on the
chord (bridge sections over NaN stay `insufficient` and cells are always masked to finite
`z_p1`). No section is silently accepted.

## Written target status

| target | result | status |
|---|---|---|
| 1 cases FAIRWY 1698 ≥0.80; axis9 ≥0.70; artifact ==0; US5BALAD decisions/margins | 0.90; 0.92; 0.00; table above | met |
| 2 open controls channel cov≥0.8, dmean, wr, IoU≥0.4; basin/flat 0 | all met | met |
| 3 limits shallow_real retained; flat_pit/pit_chain/wall/quay 0; nan_strip 0 NaN | IoU 0.66; 0/0/0/0; 0/987 | met |
| 4 tune no-label DRGARE ≤1,681; pooled R≥0.28, corrected R≥0.36; contract clean; runtime ≤300 s | 1,681; 0.285/0.364; 0 errors/stray/axisless; 85.3 s | met |
| 5 limits2 contour retained; flatpit_snd/pitchain 0; nanoblique IoU≥0.40 & 0 NaN both dirs | cov 1.00/IoU 0.89; 0/0; IoU 0.76, 0/966 NaN; limits 0/987 | met |
| 6 every gate class-based, stated on ≥2 open scenes | method + planform table above | met |
| 7 limits3 every `o3_closed_*` and `o3_flat_long_snd_dx12` 0 axes; both positive guards retained (cov≥0.80, IoU≥0.40) | 4× 0 axes/0 cells; pocket cov 0.93/IoU 0.87; channel_to_basin cov 1.00/IoU 0.62 | met |
| 8 no earlier hard target regressed; no-label DRGARE ≤1,681 | all earlier targets met; 1,681 | met |
| stretch AU 2281 R≥0.30, pooled P≥0.17 | AU R 0.249, pooled P 0.1537 | missed (unchanged from rB/rC) |

## Limits / unresolved defects

- Stretch remains missed: AU439145 2281 recall 0.249 (<0.30) and pooled precision 0.154
  (<0.17); the new gate changed no intersection counts and no-label DRGARE stays exactly at the
  1,681 bar.
- The planform gate uses emitted width along the axis (`LENS_END_FRAC=0.10`,
  `LENS_END_MIN=0.80`). It requires closed bracketing isobaths; a hypothetical enclosed lens
  depression described only by soundings (no contour bracketing any supported section) would not
  be rejected by this gate (it would rely on hump/plateau/chain gates). A genuine channel whose
  banks taper strongly (end width <0.80 of centre) while fully enclosed by closed isobaths would
  be rejected; on all open controls the minimum positive ratio was 0.88 (branch arm).
- Very shallow smooth depressions whose supported run is cut very close to the crest by the A1
  significance threshold could shorten the run enough to raise the measured 10% width ratio
  above 0.80; the open a4/a6/a11 probes are rejected with margin (0.63–0.74, plus hump/compact).
- Bracket test remains a single transverse segment at `<=1.5w`; contour topology beyond closed
  loop shape and planform taper is not modelled. no-label DRGARE remains at the 1,681 boundary.
- Runtime 85.3 s total (AU439145 33.5 s), within the 300 s bar.

## Files changed

- `axis_prototype.py` — final classifier, sha256
  `a0acd39bfd361c9fb8ee3a63bdd01aab2f076ac8cebd07826e742b0ff1b3aabc`.
- `RESULTS.md` — this rD section (rB/rC retained).
- Diagnostics/runs: `runs/v1_*.json`, `runs/v1_cases.log`, `runs/v1_tune.log`,
  `runs/v1_census.txt`, `runs/axis_eval_base3.json`.

---

# #237 executor rE — contour-loop planform gate and bank-level pit-chain continuity (session 237-3)

Final: `axis_prototype.py`, sha256 `9e4f2dc301c3e9d8b543362aba39bf5548570c6e5d67c5c84ef0b732238bfa59`.
Started 22:09 UTC; final verification 22:39 UTC (30 min). Reads only `META`/`CONTOUR`/`SOUNDING` through
`_load_sources` and `feat['z_p1']`; no DRGARE/FAIRWY/DEPARE/WALL/LAND/d_wall/d_land, no chart/rcid
literals, no per-chart overrides; Python stdlib + numpy only. rB/rC/rD records retained unchanged.

## Method (every threshold, unit, class reason)

Unchanged from rD/rC/rB unless listed: ridge scales `SIGMA_CELLS=(1.6,2.4,3.6,5.4,8.1,12.1)*dx`,
`HP_EXP=2.0`, `R_MIN=0.030`, NMS `1.1*dx`, resample `1.0*dx` (`DX_FRAC`), path smoothing
`PATH_SMOOTH=3` vertices; width refinement `WIDTH_ITERS=3`, step `0.5*dx`, search `2.2*w`,
cap `min(1.15*w0, 0.25*min(grid))` (`WIDTH_GROW`, `WIDTH_MAX_GRID`), recentre `0.75*w`
(`RECENTER_MAX`); axis length `>=8*dx` (`MIN_AXIS_LEN_DX`) and `>=1.2*median(width)` (`MIN_ASPECT`);
TIN evidence offsets `w*[-0.25,-0.125,0,0.125,0.25]` and flanks `-/+w*[0.75,1,1.25,1.5]`;
significance `T=max(0.02*z_rng, 0.5 m + 0.01*depth)` (`Z_MARGIN_FRAC=0.02`, CATZOC A1
`ZOC_A=0.5 m`, `ZOC_B=0.01`); `z_rng=p95(z)-p5(z)` is the local TIN depth scale only, never an
acceptance gate; sounding spacing `s_snd` = median nearest-neighbour spacing (m); sounding window
`min(max(0.5*w, 1.0*s_snd), 0.6*w)` m (`SND_ALONG=1.0`, `SND_WIN=0.6`); sounding consistency
`zs >= cz - max(0.5+0.01*cz, 1.0*relief)` (`SND_CONSIST_RELIEF=1.0`); isobath bracket crosses one
source level `L<cz` on both flanks within `1.5*w` (`BRACKET_W=1.5`); unconstrained bridge
`<=2.0*s_snd` (`BRIDGE_SND=2.0`); weak sections emit no cells (`INCLUDE_WEAK=False`);
`REQUIRE_SOUNDING` is unused since rC (no sounding requirement for a bracket-constrained channel);
longitudinal hump `>0.50*median(relief)` (`HUMP_FRAC=0.50`); plateau-rim `>=0.5*run_len`
(`PLATEAU_FRAC=0.5`, centre `>=0.85*run median`, one flank within `0.05*median(relief)`);
compact closed-isobath gate `P^2/A<28.0` (dimensionless; circle `4*pi`); data-gap bridge
`<=4.0*median(width)` (`BRIDGE_GAP_W`), aligned tangents `cos>=0.8` (`BRIDGE_GAP_COS`), chord
contains missing `z_p1`; cells are rectangular strips around supported runs only, cleaned of
axisless components and outside the supported corridor, and always masked to finite `z_p1`.

Changes in rE:

1. **Contour-loop planform gate replaces the rD emitted-width planform gate.** For every closed
   source contour component, walk the loop polygon (existing exact contour vertices, rounded only
   for endpoint matching), project onto its principal (long) axis, and intersect the loop with
   transverse lines at `LENS_END_FRAC=0.10` of the loop length from each end and at the centre.
   Store `lens_ratio = min(width_left_end, width_right_end) / width_centre` (dimensionless; `None`
   if not measurable). Reject an axis only when **every** contour component bracketing its
   supported sections is a closed loop and **every** such loop has `lens_ratio <
   LENS_SHAPE_MIN=0.75`. Thresholds/units: `LENS_END_FRAC=0.10` (fraction of loop length,
   dimensionless) and `LENS_SHAPE_MIN=0.75` (end/centre width ratio, dimensionless). Class reason:
   a channel's constraining isobaths run along parallel banks, so its enclosing contour loops are
   stadium/capsule-shaped (or curved tubes around bends/branches) and keep nearly full width at 10%
   from both ends; a closed smooth depression or flat-floored elongated pit has a lens/spindle
   planform whose every contour loop is ellipse-like and tapers broadly toward both ends. A
   channel that also has a compact deep pocket loop is protected by its outer elongated loop
   (rejection requires **all** bracketing loops lens-like), and open/branching contours are never
   rejected. Using the source loop geometry removes the dependence on noisy emitted widths along
   truncated supported runs (which caused the rD closed P1–P4 failures and had <10% margin on open
   positives).
2. **Pit-chain continuity gate uses an actual bank-level return.** The interior measured gap
   between supported lobes must have finite TIN evidence with `margin_m <= 0.0` (a non-trough
   section; previously any section with `margin_m <= threshold_m`, including a weak but still
   positive-centre trough section, counted). Reject the axis if the gap median centre is shallower
   than the smaller adjacent lobe maximum by `>= HUMP_FRAC*median(adjacent relief)` (`HUMP_FRAC=0.50`,
   metres/relief). Reason: a separate-pit chain has a real saddle/return to bank level between
   depressions; a weak section (`0 < margin <= T`) is still a continuous positive trough inside one
   channel, not a bank return. Missing/unconstrained depth is never treated as a bank return.
   On `o4_enclosed_low_gap_dx17` the old condition had rejected the right channel fragment across
   a weak positive-centre pass (base rD: 1 axis / 273 cells, cov 0.51, IoU 0.35); the corrected
   condition keeps both fragments (2 axes / 693 cells, cov 1.00, IoU 0.66, 0 cells on NaN).

## Version table

| version | change | cases | controls open | limits 1–4 | NaN check | decision-margin table | 11-chart cells / int | pooled P / R / IoU | corrected P / R / IoU | no-label DRGARE | AU 2281 R | runtime |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| rD final | rD emitted-width planform gate | 1698 .90 / ax9 .92 / artifact 0 | pass | 1–3 pass; **4 FAIL** (`o4_enclosed_low_gap_dx17` cov .51, IoU .35, 1 axis/273 cells) | 0 on limits1/2 | not met: emitted-width ratios .875 (branch arm) / .85 (low gap) <10% from .80 | 85,632 / 13,163 | .1537 / .2847 / .1109 | .1514 / .3643 / .1198 | 1,681 | 0.249 | 85.3 s |
| **rE final** | **contour-loop planform gate (LENS_END_FRAC .10, LENS_SHAPE_MIN .75) + bank-level continuity (`margin<=0`)** | **1698 .90 / ax9 .92 / artifact 0** | **pass** | **1 pass; 2 pass; 3 pass; 4 pass (all 15 scenes cov≥.94, IoU≥.66, 0 NaN)** | **limits1 0/987; limits2 0/655 + 0/966; limits4 0 on all 13 NaN scenes (908–1421 NaN cells each)** | **met: positive 0.9436 (+25.8%), negative 0.6213 (-17.2%); ±10% on LENS_SHAPE_MIN, LENS_END_FRAC, HUMP_FRAC identical on all 5 control sets** | **85,848 / 13,163** | **.1533 / .2847 / .1107** | **.1510 / .3643 / .1195** | **1,681 / 9,953** | **0.245** | **118.6 s concurrent / 79.4 s isolated** |

Final verification used `runs/axis_eval_final_tune.json`, `axis_eval_final_open/lim1..lim4.json`,
`final_rE_cases.log`, `final_rE_nan.log`. Contract clean on all 11 tune charts: 0 validation errors,
0 stray cells, 0 cells over unsupported axis, 0 axisless components; AU439145 32.1 s, total 118.6 s
in the concurrent run (79.4 s in the isolated same-rule run; both ≤300 s). Corrected pooled:
cells/tune 35,590, int 12,965. AU439145 DRGARE 2281: 3,855/15,497 (R 0.245), AU P 0.181, 15 axes.

Per-chart final tune (cells / intersection / P / R / IoU / corrected R / axes / s): au439145
21,285/3,855/.181/.245/.116/.245/15/32.1; au5cpt01 772/198/.256/.018/.017/.000/1/1.4;
au5has01 3,406/32/.009/.627/.009/.627/7/4.9; gr5qqk01 5,959/123/.021/.381/.020/.381/8/5.0;
jp44monc 13,299/0/.000/.000/.000/.000/12/13.1; jp54monc 1,225/0/.000/.000/.000/.000/5/3.0;
no3b1208 12,055/4,106/.341/.359/.212/.359/8/9.6; ru5ntl01 7,719/433/.056/.830/.055/.830/21/5.6;
us5balad 5,918/3,681/.622/.940/.598/.940/4/9.5; us5balae 6,778/705/.104/.292/.083/.292/1/16.1;
us5balaf 7,432/30/.004/.366/.004/.366/12/18.2. The only tune delta vs rD is +216 cells on
jp44monc (12 axes vs 11) from replacing the noisy emitted-width taper test with exact contour-loop
planform; intersection counts, no-label DRGARE (still 1,681) and all recall bars are unchanged.

## Named cases (`runs/final_rE_cases.log`)

FAIRWY 1698 recall **0.90** (≥0.80; case axis18 coverage 0.91); FAIRWY 1697 recall 0.42;
`ru5ntl01_axis9_real_1p6m` coverage **0.92** (≥0.70; supported/sounding, median margin 4.06 m);
`ru5ntl01_axis1_artifact` coverage **0.00**; `ru5ntl01_axis21_shallow_wide` not emitted (coverage
0.00, insufficient/weak). US5BALAD rule decisions/margins unchanged from rD: axis0 keep (5.25);
axis1 partial accept (0.82); axis2 reject (0.34); axis3 reject (0.30); axis4 reject/no candidate
(0.71); axis5 reject (0.32); axis6 reject (0.40); axis7 reject (0.12); axis8 partial accept (0.60);
axis9 partial accept (0.61); axis10 reject (0.16); axis11 reject (−0.03). Total axes 4, cells
5,918, contract clean.

## Open controls (`runs/rE_final_open.log`)

All channel targets met (cov≥0.80, dmean≤max(2dx,0.3w), wr∈[0.5,2.0], IoU≥0.40):
straight_dx10 1 ax/2,550 cells IoU .94 cov1.00 dmean2.0m wr1.01; rot30_dx10 1/2,527 .84 1.00
0.9m 1.00; bend_dx10 1/2,973 .84 1.00 1.7m 1.01; branch_dx10 2/3,253 .80, ax0 cov1.00 dmean4.2
wr1.01 / ax1 cov0.97 dmean5.4 wr0.97; straight_dx20_wide 1/898 .94 1.00 7.9m 0.93.
basin_dx10 and flat_dx10: 0 cells / 0 axes.

## Limit controls 1–4 (`runs/rE_final_lim1..lim4.log`)

| set | control | result |
|---|---|---|
| 1 | shallow_real_dx10 | retained: 1 axis, 823 cells, IoU 0.66 (≥0.40), cov 0.99, dmean 5.1m, wr 0.72 |
| 1 | flat_pit_dx10 / pit_chain_dx10 / wall_gap_dx10 / quay_gap_dx10 | 0 axes / 0 cells each |
| 1 | nan_strip_dx10 | 1 axis, 2,398 cells, IoU 0.89, cov 1.00, **0 cells on NaN** (987 NaN cells) |
| 2 | o2_contour_channel_dx10 | 1 axis, 3,039 cells, IoU 0.89, cov 1.00, dmean 4.6m, wr 1.00 |
| 2 | o2_flatpit_snd_dx12 / o2_pitchain_dx12 | 0 axes / 0 cells each |
| 2 | o2_nanoblique_dx12 | 2 axes, 1,914 cells, IoU 0.76, cov 1.00, dmean 6.9m, wr 0.96, **0 on NaN** (966) |
| 3 | o3_closed_smooth_a4/a6/a11_dx10, o3_flat_long_snd_dx12 | 0 axes / 0 cells each |
| 3 | o3_channel_pocket_dx10 / o3_channel_to_basin_dx12 | retained: 1 axis/2,630 cells IoU 0.87 cov 0.93; 1 axis/2,052 cells IoU 0.62 cov 1.00 |
| 4 | all 15 channel scenes (`o4_enclosed_*`, `o4_flat_low_*`, `o4_rough_gap_s0..s5`) | retained: every scene cov ≥0.94, IoU ≥0.66 (min .66 on `o4_enclosed_low_gap_dx17`), 0 cells on NaN (13 NaN scenes, 908–1421 NaN cells each); no channel dropped |

## Target 10 decision-margin table and ±10% invariance (`runs/t10.log`, `runs/t10_variants.log`)

Only the contour-loop planform gate thresholds were added/changed after rC. Its decision statistic
per candidate axis with all-closed bracketing loops is the maximum `lens_ratio` among those loops
(reject iff max < threshold, i.e. every bracketing loop is lens-like); statistics measured on all
open scenes with earlier gates disabled so negatives rejected by earlier gates are also covered
(`runs/t10.log`).

| gate / threshold | unit | closest open accepted scene | value | margin from threshold | closest open rejected scene | value | margin from threshold | threshold ±10% (all 5 control sets) |
|---|---|---|---|---|---|---|---|---|
| contour-loop planform `LENS_SHAPE_MIN=0.75` | dimensionless end/centre loop width ratio | `branch_dx10` ax1 | 0.9436 | +25.8% above (0.9436/0.75−1) | `pit_chain_dx10` ax0 | 0.6213 | −17.2% below (1−0.6213/0.75) | 0.675 and 0.825: results identical (0 changed axes/cells) |
| contour-loop sampling position `LENS_END_FRAC=0.10` | fraction of loop length | — (no decision boundary at this value) | — | Lipschitz-stable ratio across open scenes | — | — | — | 0.09 and 0.11: results identical |
| continuity `HUMP_FRAC=0.50` (rC gate, condition refined to `margin<=0`) | metres / local relief | — | — | pit-chain open scenes still reject with compact/planform gates too | — | — | — | 0.45 and 0.55: results identical |

All open scene outputs (axis counts, cell counts, cell hashes, axis lengths, errors) are identical
under every ±10% perturbation on all 45 scenes across `axis_controls_open`, `limit_controls`,
`limit_controls2`, `limit_controls3`, `limit_controls4`.

## Gate class evidence on ≥2 open scenes (`runs/ablation_rE.txt`)

Planform gate disabled (`LENS_SHAPE_MIN=-1`) while all other gates active:

| scene | class | base axes/cells | planform-off axes/cells | decision by contour-loop planform |
|---|---|---|---|---|
| o3_closed_smooth_a6_dx10 | closed smooth depression (aspect 6) | 0/0 | 1/602 | reject (all 3 loops lens 0.595–0.600) |
| o3_flat_long_snd_dx12 | closed flat-floored elongated pit with floor soundings | 0/0 | 1/851 | reject (all 3 loops lens 0.564–0.593) |
| straight_dx10 | channel (enclosed parallel banks) | 1/2,550 | 1/2,550 | keep (outer loops 0.97–0.98; inner loop ignored because not all loops lens) |
| bend_dx10 | bent channel | 1/2,973 | 1/2,973 | keep (loops >1.2 at loop ends; curved tube) |
| branch_dx10 | branching channel | 2/3,253 | 2/3,253 | keep (outer tube loops 0.94–0.95; junction loop low but all not lens) |
| o2_contour_channel_dx10 | isobath-only bent channel, no soundings | 1/3,039 | 1/3,039 | keep (loop ratio >1.3) |
| o4_enclosed_low_gap_dx17 | low-relief enclosed channel crossed by NaN band | 2/693 | 2/693 | continuity fix keeps both fragments; planform not triggered (open bracketing contour) |
| o3_channel_pocket_dx10 / o3_channel_to_basin_dx12 | positive guards | 1/2,630; 1/2,052 | same | keep |
| flat_pit_dx10 / pit_chain_dx10 / o2_pitchain_dx12 / o2_flatpit_snd_dx12 | closed pits/chains | 0/0 | 0/0 | still rejected by plateau-rim, compact, continuity gates (all loops lens 0.564–0.621) |

Ablation/class evidence for the two other rC/rD gates is retained in rC/rD RESULTS; the rE change
was replacing the brittle emitted-width planform measurement with exact closed-contour geometry and
the continuity gate's bank-level condition.

## Source-support census (final, all 11 tune charts; `runs/final_rE_census.txt`)

Axis sections (`points`), split by whether the section lies inside the tune control union (all masks
with `label == 'tune'`) or outside. Source counts are for `supported+weak` sections (every such
section has a source). `uncon_sig` counts sections with `unconstrained=True` (unconstrained TIN
significant centre; includes bridged sections before their status was upgraded).

| region | total | supported | weak | absent | insufficient | sounding | bracket | bridged | other | uncon_sig | ins_missing | ins_uncon_sig | ins_uncon_nonsig |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| inside control | 1,142 | 970 | 20 | 91 | 61 | 622 | 320 | 48 | 0 | 73 | 23 | 25 | 13 |
| outside control | 6,945 | 5,187 | 380 | 875 | 503 | 5,065 | 388 | 114 | 0 | 254 | 338 | 140 | 25 |

Where chart data do not constrain a channel (no consistent sounding in the width/spacing window and
no closing isobath bracket, or missing TIN depth), the rule returns `insufficient` (unknown, no
cells); short unconstrained gaps `<=2.0*s_snd` m between supported sections are bridged; aligned
supported/weak fragments across missing-depth chords `<=4.0*median(width)` m are joined as one axis
and re-evaluated, with bridge sections over NaN staying `insufficient` and all cells masked to finite
`z_p1`. No section is silently accepted. Inside the tune control union, 25 significant unconstrained
TIN sections and 23 missing-depth sections remain unconstrained (insufficient, no cells).

## Rejected variants / causes

- **Keeping the rD emitted-width planform gate** (`LENS_END_MIN=0.80`): rejected as candidate
  because it failed target 10 (open positive margins: branch arm .875 = 9.4% above .80, low-gap
  enclosed channel .85 = 6.25% above, both <10%), and its failures on the closed battery were
  emitted-width taper of genuine closed-loop channels (P1–P4 classes), not lens depressions. It
  measured width on truncated/noisy supported runs rather than the source loop planform.
- **Raising `LENS_SHAPE_MIN` above ~0.94** to catch rounded contours: rejected; open positive
  `branch_dx10` outer-loop statistic .9436 and `o4_flat_low` .9458 would be lost, while all open
  lens negatives are already ≤.6213. Threshold .75 sits in the wide class gap with both margins
  ≥17%.
- **Treating any small lens-like inner loop as rejection**: rejected; channels with a deep closed
  pocket (`straight_dx10` level-20 loop .54, `branch_dx10` junction loop .22, `o3_channel_pocket`,
  `o4_enclosed_gap` compact loops) have outer elongated/channel loops. Reject only when every
  bracketing closed loop is lens-like, so a channel with a pocket is kept while a depression whose
  every contour level is lens-shaped is rejected.
- **Continuing to count weak positive-centre gap sections in the pit-chain continuity gate**
  (rD behavior): rejected; on `o4_enclosed_low_gap_dx17` the weak gap between supported runs 29–72
  and 77–84 is still a positive-centre trough (margin >0) inside one channel, so rejection dropped
  half the channel. Requiring `margin<=0` fixes it (target 9) while pit chains remain rejected by
  continuity/compact/planform and no other open result changes.
- **Stretch variants not attempted**: no widenings added because no-label DRGARE is exactly at the
  1,681 hard bar; changing source support to chase AU 2281 recall or pooled precision risks the
  hard target and hidden P-class channels. Stretch remains a measured miss (AU R .245, pooled P
  .1533).

## Written target status

| target | result | status |
|---|---|---|
| 1 cases FAIRWY 1698 ≥0.80; axis9 ≥0.70; artifact ==0; US5BALAD decisions/margins | 0.90; 0.92; 0.00; decisions/margins table unchanged | met |
| 2 open controls channel cov≥0.8, dmean, wr, IoU≥0.4; basin/flat 0 | all met (table) | met |
| 3 limits1 shallow_real retained IoU≥0.4; flat_pit/pit_chain/wall/quay 0; nan_strip 0 NaN | IoU 0.66; 0/0/0/0; 0/987 | met |
| 4 tune no-label DRGARE ≤1,681; pooled R≥0.28, corrected R≥0.36; contract clean; runtime ≤300 s | 1,681; .2847 / .3643; 0 errors/stray/axisless; 118.6 s concurrent (79.4 s isolated) | met (no-label at boundary) |
| 5 limits2 contour retained; flatpit_snd/pitchain 0; nanoblique IoU≥0.40 & 0 NaN both dirs | cov 1.00/IoU 0.89; 0/0; IoU 0.76, 0/966 NaN; limits 0/987 | met |
| 6 every gate class-based, stated on ≥2 open scenes | method + ablation/class evidence table | met |
| 7 limits3 every `o3_closed_*` and `o3_flat_long_snd_dx12` 0 axes; both positive guards retained | 4× 0/0; pocket IoU 0.87/cov 0.93; channel_to_basin IoU 0.62/cov 1.00 | met |
| 8 no earlier hard target regressed; no-label DRGARE ≤1,681 | all earlier met; 1,681 | met |
| 9 limits4 every scene channel cov≥0.80, IoU≥0.40, 0 cells on NaN | all 15: min cov 0.94, min IoU 0.66, 0 NaN everywhere | met |
| 10 post-rC gate margins ≥10% and ±10% threshold invariance on all open scenes | pos .9436 (+25.8%), neg .6213 (−17.2%); LENS_SHAPE_MIN/LENS_END_FRAC/HUMP_FRAC ±10% identical on all 45 scenes | met |
| 11 P1–P4 improve without losing N1–N4 | open proxies: all positive open channel classes retained, limits4 gap/low-relief/enclosed fixed, all N open controls still 0; closed battery unavailable to this executor | open proxies met; closed verdict pending |
| stretch AU 2281 R≥0.30, pooled P≥0.17 | AU R 0.245, pooled P 0.1533 | missed |

## Limits / unresolved defects

- Hard bar no-label DRGARE is exactly 1,681/9,953 (at the boundary, no margin); any widening of
  source support on AU/near-shore charts risks exceeding it.
- Stretch remains missed: AU439145 2281 recall 0.245 (<0.30, 3,855/15,497) and pooled precision
  0.1533 (<0.17). No stretch variant was attempted this round to protect hard target 4 and the
  hidden P-class behavior.
- The contour-loop planform gate requires closed bracketing contours; a closed depression described
  only by soundings (no bracketing contour) or with open contours relies on the hump/plateau/chain
  gates, and a channel with only open contours is never rejected by planform. A very stubby
  capsule-shaped enclosed channel (aspect <~1.6) could have a 10%-from-end loop width ratio below
  .75 and would be rejected if every bracketing loop is closed; the present gate refuses to compare
  loop aspect/width beyond this shape ratio.
- On `o4_enclosed_low_gap_dx17` two axis fragments are emitted around the missing-depth band rather
  than one merged axis (cells 693, IoU 0.66, coverage 1.00); the geometry/metres are retained within
  target, but a single connected cells component is not guaranteed in a wide NaN strip.
- jp44monc emits 12 axes / 13,299 cells (vs rD 11 axes / 13,083; +216 cells) because exact contour
  loop planform keeps an axis whose emitted width tapered; intersections, no-label DRGARE and
  contract metrics are unchanged.
- Runtime 118.6 s in the final concurrent run (79.4 s isolated, AU439145 32.1 s), well under 300 s.
- Decision-margin and ±10% invariance were verified on all open control sets; closed synthetic
  hidden variants are not visible to this executor.

Final `axis_prototype.py` sha256: `9e4f2dc301c3e9d8b543362aba39bf5548570c6e5d67c5c84ef0b732238bfa59`.

# #237 executor rF — closed-depression outlet/aspect gate, significance-level continuity and open-end-guarded planform (session 237-3)

Final: `axis_prototype.py`, sha256 `760b05122ed2fb51a850c994473ac6a29cca086405d64d12232ba7bf83b8f084`.
Started 23:23 UTC; final verification 00:12 UTC. Reads only `META`/`CONTOUR`/`SOUNDING` through
`_load_sources` and `feat['z_p1']`; no DRGARE/FAIRWY/DEPARE/WALL/LAND/d_wall/d_land, no chart/rcid
literals, no per-chart overrides, no global depth quantile; Python stdlib + numpy only. rB–rE records
retained unchanged.

## Method (every new/changed threshold, unit, class reason; rE method stays for the rest)

1. **Continuity bank-return gate refined to the significance floor (`GAP_SIG_FRAC=1.0`).**
   In an interior measured gap between two supported trough runs, a section is a bank-level return
   iff BOTH `margin_m <= T` (centre vs higher bank) AND `|relief_m| <= T` (centre vs lower bank),
   where `T = max(0.02*z_rng, ZOC_A + ZOC_B*depth) = max(0.02*z_rng, 0.5 m + 1% depth)` (S-57
   CATZOC A1 vertical uncertainty; `GAP_SIG_FRAC=1.0`, dimensionless). Pit chain rims / pit-pair
   isthmuses sit at bank level on both sides (`o5_pitpair_narrow_a/b` relief 0.15 m vs T=0.56 m),
   so the chain gate rejects them (`min(peaks) - gap_z >= HUMP_FRAC*median(adjacent relief)`,
   `HUMP_FRAC=0.50`, unchanged). A low-relief continuous channel can have a weak margin with one
   higher bank while still having significant relief (`o4_onesided_low_gap/nogap` gap relief
   0.93–1.09 m > T=0.64 m), so it is not a bank return and is kept. Missing/unconstrained gap
   sections never count as a return. This replaces rE's `margin<=0` condition (which let a
   sub-significance isthmus count as a trough) and removes the rE continuity regression on
   low-relief asymmetric channels (target 13: no decision on < T).
2. **TIN end-closure probe `_axis_end_closed`.** Along the outward tangent from the endpoints of
   the supported run, probe `CLOSED_END_REACH_W=4.0` widths in `CLOSED_END_STEP_W=0.25`-width
   steps (data units: emitted width). An end is closed iff the probe stays in the grid, has finite
   `z_p1`, and the centre margin over both flanks drops to `<= T` (same CATZOC A1 significance)
   before the reach ends; an end is open if it leaves the scene, meets missing depth (unknown is
   never assumed closed), or keeps `margin > T` for the whole reach (connects to deeper/equal
   water). Only the supported-run endpoints are tested, not unsupported ridge-path tails.
3. **Enclosed closed-depression gate (new; class definition of channel vs closed pits).**
   Class truth: a channel is open at least at one end; closed flat-bottom pits (aspect 1–10, any
   outline) and smooth closed elongated depressions (aspect 3–10) are not channels. Reject an axis
   iff ALL of: (a) every bracketing contour loop and every contour component in the chart is a
   closed loop (no open outlet isobath), (b) the TIN trough is closed at both supported-run ends
   by the probe in (2) (threshold `T`), and (c) supported-run aspect `sup_len / max(median width,
   dx)` `<= CLOSED_PIT_ASPECT_MAX = 14.0` (dimensionless; 40% above the class negative bound 10
   for measured-length margin; channel definition is length >= 6 x width). Rejecting on (a)+(b)+
   (c) rejects flat-bottom rectangular/capsule pits (`o5_rect_pit_a5/a9`, `o5_capsule_pit_a7`,
   aspects 4.02/8.53/6.61) and is also true for both `o5_pitpair_narrow` scenes (10.52/10.98),
   while keeping `shallow_real_dx10` (enclosed real long channel, aspect 25.52 > 14), every axis
   with any open outlet isobath or open TIN end (`o5_dredged_open`, all `o4_onesided_*`,
   `o2_contour_channel`), and the legacy finite-bank open controls whose charts contain open
   background isobaths.
4. **Planform gate (rE, `LENS_SHAPE_MIN=0.75`, `LENS_END_FRAC=0.10`) guarded by the TIN-closed
   condition.** The rC verdict passed P1–P4; the lens planform gate added in rD/rE regressed
   P1–P4 while fixing N3 (`o3_closed_smooth_a6` etc.). The planform rejection now fires only when
   the lens-like enclosed hollow is ALSO closed at both supported-run ends (TIN probe in (2));
   an open-ended channel (boundary, deeper/equal water or missing depth at an end) can never be
   rejected by planform. Enclosed smooth depressions stay rejected (`o3_closed_smooth_a6` ends
   closed; `o3_flat_long_snd_dx12` ends closed). This directly targets the rE closed-battery
   P1–P4 failure class without losing N1–N3.
5. Unchanged from rE: ridge/width/path, significance T and evidence fields, source support
   (sounding window/consistency, isobath bracket), weak=no cells, plateau-rim, hump, compact
   `P^2/A<28`, lens planform statistic, data-gap bridge, cell rasterization/cleaning and
   `cells & isfinite(z_p1)`. Cells remain masked to finite `z_p1` (0 cells on NaN by construction).

## Version table

| version | change | cases | controls open | limits 1–5 | NaN check | decision-margin / ±10% | 11-chart cells / int | pooled P / R / IoU | corrected P / R / IoU | no-label DRGARE | AU 2281 R | runtime |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| rE final | rE contour planform + margin<=0 continuity | 1698 .90 / ax9 .92 / artifact 0 | pass | 1–4 pass; 5 not yet existing | 0 on limits1/2 | rE table | 85,848 / 13,163 | .1533/.2847/.1107 | .1510/.3643/.1195 | 1,681 | .245 | 118.6 s |
| rF v1 | continuity `margin<=T` only | unchanged | **FAIL limits4** low_gap IoU .34, low_nogap .11 | 5: pitpairs fixed; 3 rect/capsule pits still emitted | — | — | — | — | — | — | — | — |
| rF v2 | + closed-depression gate; continuity `margin,relief<=T` | unchanged | pass | 5: all 7 no-channel 0/0, dredged_open retained IoU .74 | 0 on limits1/2 | — | 85,848 / 13,163 | .1533/.2847/.1107 | .1510/.3643/.1195 | 1,681 | .249 | 70 s |
| rF v3 | planform guarded using raw axis ends | unchanged | **FAIL limits3** `o3_closed_smooth_a6` 1 ax/602 (raw tail reached boundary) | pass | — | — | — | — | — | — | — | — |
| **rF final** | **planform guard + closed gate use supported-run ends; `CLOSED_PIT_ASPECT_MAX=14`** | **1698 .90 / ax9 .92 / artifact 0** | **pass all** | **1 pass; 2 pass; 3 pass; 4 pass (all 15, min cov .94, min IoU .61); 5 pass (7 no-channel 0/0, dredged_open cov .94 IoU .74)** | **0 on limits1 (0/987), 2 (0/655 and 0/966), 4 (all 12 NaN scenes), and cells masked finite everywhere** | **met: closed gate −21.6% / +82.3%; continuity −74% / +17%; planform −17.2% / +25.8%; ±10% identical hash on all 6 control dirs; tune identical** | **85,848 / 13,163** | **.1533 / .2847 / .1107** | **.1510 / .3643 / .1195** | **1,681 / 9,953** | **0.249 (3,855/15,497)** | **129.8 s sum under 9-way load (≤300; isolated ~70 s)** |

Final verification: `runs/axis_eval_v5_*.json`, `runs/rF_v5_tune.json`, `runs/rF_final_cases.log`,
`runs/v5_allopen.log`, `runs/invar_final.log`, `runs/margin.py`. Contract clean on all 11 tune
charts (`errors=[]`, `validation_ok=True`, 0 stray cells, 0 axisless components). Per-chart final
tune (cells / int / axes / s): au439145 21,285/3,855/15/78.5 (contended); au5cpt01 772/198/1/1.0; au5has01
3,406/32/7/1.6; gr5qqk01 5,959/123/8/4.1; jp44monc 13,299/0/12/7.6; jp54monc 1,225/0/5/2.4;
no3b1208 12,055/4,106/8/8.1; ru5ntl01 7,719/433/21/5.0; us5balad 5,918/3,681/4/5.0; us5balae
6,778/705/1/4.2; us5balaf 7,432/30/12/4.4. Tune metrics are identical to rE: cells 85,848, intersections 13,163, pooled recall, corrected
recall and no-label DRGARE 1,681/9,953 (hard bar exactly). The closed-end guard's reach threshold
was raised from 2.0 to 4.0 widths after the +-10% check showed one au439145 axis flipped between
reach 2.0 and 2.2 (see rejected variants); 2.2-6.0 widths form an identical-decision plateau.



## Named cases (`runs/rF_final_cases.log`)

FAIRWY 1698 recall **0.90** (>=0.80; axis18 coverage 0.91); FAIRWY 1697 recall 0.42;
`ru5ntl01_axis9_real_1p6m` coverage **0.92** (>=0.70; supported/sounding, median margin 4.06 m);
`ru5ntl01_axis1_artifact` coverage **0.00**; `ru5ntl01_axis21_shallow_wide` 0.00 not emitted.
US5BALAD decisions/margins unchanged from rE (axis0 keep 5.25; axis1 partial accept 0.82; axis2
reject 0.34; axis3 0.30; axis4 0.71/no candidate; axis5 0.32; axis6 0.40; axis7 0.12; axis8
partial accept 0.60; axis9 partial accept 0.61; axis10 0.16; axis11 −0.03); 4 axes, 5,918 cells,
contract clean.

## Open controls, limit controls 1–5 (`runs/v5_allopen.log`)

- axis_controls_open: straight_dx10 1/2,550 IoU .94 cov 1.00 dmean 2.0 wr 1.01; rot30 1/2,527 .84
  1.00 0.9 1.00; bend 1/2,973 .84 1.00 1.7 1.01; branch 2/3,253 .80 cov1.00/0.97; wide 1/898 .94
  1.00 7.9 0.93; basin/flat 0/0.
- limits1: shallow_real retained 1 axis/823 IoU .66 cov .99 wr .72; flat_pit/pit_chain/wall_gap/
  quay_gap 0/0; nan_strip 1/2,398 IoU .89, 0 cells on NaN (987).
- limits2: o2_contour 1/3,039 IoU .89 cov 1.00; flatpit_snd/pitchain 0/0; nanoblique 2/1,914
  IoU .76 cov 1.00, 0 cells on NaN (966).
- limits3: o3_closed_smooth_a4/a6/a11 and o3_flat_long_snd 0/0; pocket 1/2,630 IoU .87 cov .93;
  channel_to_basin 1/2,052 IoU .62 cov 1.00.
- limits4 (corrected one-sided): all 15 retained, min cov 0.94, min IoU 0.61
  (`o4_onesided_low_gap_dx17`, 3 axes), 0 cells on NaN in all 12 NaN scenes.
- limits5: o5_rect_pit_a5/a9, o5_capsule_pit_a7, o5_pitchain_rect/round, o5_pitpair_narrow_a/b
  all 0 axes / 0 cells; o5_dredged_open retained 1 axis/951 cells IoU .74 cov .94 dmean 6.2 wr 1.00.

## Target 10 decision-margin table and ±10% invariance

| gate / threshold | unit | closest open accepted scene | value | margin | closest open rejected scene | value | margin | threshold ±10% |
|---|---|---|---|---|---|---|---|---|
| closed-depression aspect `CLOSED_PIT_ASPECT_MAX=14.0` (all chart loops closed + both supported ends TIN-closed) | dimensionless supported length / median width | `shallow_real_dx10` | 25.52 | +82.3% above | `o5_pitpair_narrow_b_dx10` | 10.98 | −21.6% below | 12.6 / 15.4: identical outputs (hash `9065056bab57d41c` on all 45 control scenes and tune metrics identical) |
| closed-depression end probe `CLOSED_END_REACH_W=4.0` | emitted widths | — no boundary in open scenes (walls met ≤1.0w; boundary/deeper/NaN detected at first step) | — | Lipschitz-stable | — | — | — | 3.6 / 4.4: identical hash |
| continuity bank return `GAP_SIG_FRAC=1.0` (bound `1.0*T`, T = 0.5 m + 1% depth) | max(margin,|relief|)/T | `o4_onesided_low_nogap_dx17` gap | 1.17 | +17.0% above | `o5_pitpair_narrow_a_dx10` gap | 0.26 | −74% below | 0.9 / 1.1: identical hash (tune identical) |
| closed-end significance uses same `T` (fixed CATZOC A1, not tunable) | m | `o4_onesided_low_gap_dx17` gap relief 0.93 m | 1.45*T | +45% | pit-pair relief 0.15 m | 0.26*T | −74% | covered by gap ±10% |
| rE planform `LENS_SHAPE_MIN=0.75` (now TIN-closed guard) | end/centre loop width | `branch_dx10` ax1 | 0.9436 | +25.8% above | `pit_chain_dx10` ax0 | 0.6213 | −17.2% below | 0.675 / 0.825: identical (rE and v5 guard does not change open decisions) |
| rC hump `HUMP_FRAC=0.50` | relief | — | — | — | — | — | — | 0.45 / 0.55: identical hash |

All open scene outputs (axis counts, point/width geometry, evidence status/margin, cell arrays)
are bit-identical under every ±10% perturbation of `CLOSED_PIT_ASPECT_MAX`, `CLOSED_END_REACH_W`,
`GAP_SIG_FRAC`, `HUMP_FRAC` across all 45 scenes in the six control directories
(`axis_controls_open`, `limit_controls`..`limit_controls5`; hash `9065056bab57d41c`; tune
variants identical on reach/aspect/gap ±10%).

## Gate class evidence on ≥2 open scenes (`runs/margin.py`, `runs/ablate.py`, `runs/v5_allopen.log`)

| gate | class-based rule | rejected open scenes (≥2) | kept open scenes (≥2) |
|---|---|---|---|
| closed-depression gate | all chart isobaths closed, both supported ends TIN-closed within T, aspect ≤14 | o5_rect_pit_a5 (aspect 4.02), o5_capsule_pit_a7 (6.61), o5_rect_pit_a9 (8.53), o5_pitpair_narrow_a/b (10.52/10.98) — all ends True,True, allclosed True | shallow_real (all conditions true except aspect 25.52); o5_dredged_open & o4_onesided_* (open isobaths/TIN end); legacy straight/bend (open background isobaths, lens loops non-rejecting) |
| continuity bank-return | gap sections with margin and relief both ≤ T counted as bank-level saddle between trough lobes (≥0.5 relief drop) | o5_pitpair_narrow_a/b (gap ratio 0.26*T vs T; rE emitted them) | o4_onesided_low_gap/nogap (gap relief 0.93–1.09 m = 1.17–1.7*T; kept with IoU .61/.68) |
| planform TIN-closed guard | lens-loop enclosed hollow rejected only if both supported ends TIN-closed | o3_closed_smooth_a6 (ends True,True → 0 axes; with guard removed would be 1 ax/602 cells) | branch_dx10 ax1 (lens ratio .9436, closed ends, kept because loops not all lens); o3_channel_pocket / o2_contour (open outlet loops) |

## Ablation of open negatives (gate necessity; `runs/ablate.py` on v2 + v5 checks)

Disabling compact (`COMPACT_RATIO=0`) still rejects all 17 no-channel open scenes (covered by
lens/closed-depression/continuity); disabling lens emits only `o3_closed_smooth_a6` (602 cells);
disabling hump/plateau emits none on these controls; disabling the closed-depression gate emits the
three parallel-sided flat pits (`o5_rect_pit_a5/a9`, `o5_capsule_pit_a7`: 245/452/256 cells).
Disabling the continuity bank-return check emits both pit-pair scenes.

## Source-support census (final, all 11 tune charts; `runs/final_rF_census.txt`)

| region | total | supported | weak | absent | insufficient | sounding | bracket | bridged | other | uncon_sig | ins_missing | ins_uncon_sig | ins_uncon_nonsig |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| inside control | 1,142 | 970 | 20 | 91 | 61 | 622 | 320 | 48 | 0 | 73 | 23 | 25 | 13 |
| outside control | 7,006 | 5,246 | 380 | 875 | 505 | 5,094 | 412 | 120 | 0 | 262 | 338 | 142 | 25 |

Final census recomputed with the final rule (`runs/final_rF_census.txt`, all 11 tune charts; the
outside-control total is +61 sections vs rE from the 15th au439145 axis kept by the open-end
planform guard). Where chart data do not constrain a channel: no consistent sounding in the
width/spacing window and no closing isobath bracket -> `insufficient` (unknown, no cells); short
unconstrained gaps <= 2.0*s_snd are bridged; aligned fragments across missing-depth chords
<= 4 median widths are joined and bridge sections over NaN stay `insufficient`, all cells masked
to finite `z_p1`. Inside the tune control union, 25 significant unconstrained TIN sections and 23
missing-depth sections remain `insufficient` (no cells). No section is silently accepted.

## Rejected variants / causes

- **Continuity gate `margin<=T` without the relief condition** (v1): rejected; it treated a weak
  section of a low-relief asymmetric channel as bank return and dropped the main fragments of
  `o4_onesided_low_gap_dx17` and `o4_onesided_low_nogap_dx17` (IoU 0.34 and 0.11 < 0.40, coverage
  0.50/0.20). Including `|relief|<=T` keeps both (IoU 0.61/0.68) while rejecting both pit pairs.
- **Planform TIN-closed guard on raw axis endpoints** (v3): rejected; the raw ridge path of
  `o3_closed_smooth_a6_dx10` ends near the scene boundary, so the guard marked it open and the
  lens planform gate no longer rejected it (1 axis/602 cells, target 7 fail). Fixed by probing
  the endpoints of the supported run instead; supports are interior with closed ends (all 6
  `o3`/limits3 negatives back to 0/0).
- **`CLOSED_PIT_ASPECT_MAX=12` with reach 2.0**: rejected before finalising; `o5_pitpair_narrow_b`
  aspect 10.98 was only 8.5% below 12 (<10% margin, target 10), and `CLOSED_END_REACH_W=2.0`
  flipped one au439145 axis between reach 2.0 (kept, +335 cells) and 2.2 (dropped): target 10
  ±10% invariance failed on the tune chart. Raised to aspect 14 (closest rejected 10.98, −21.6%,
  closest accepted 25.52, +82.3%) and reach 4.0 (plateau 2.2–6.0; 3.6/4.4 identical on all
  scenes and tune).
- **Bank-level flood-fill openness gate (threshold = median bank depth)**: rejected; on the
  tilted-plane legacy controls the connection to the boundary depended on a background plane only
  0.11 m deeper than the median bank, smaller than the significance floor T≈0.68 m (target 13);
  replaced by the significance-based TIN end probe at supported-run ends plus closed-isobath
  topology.
- **Stretch variants not attempted**: no source-support widening; no-label DRGARE is exactly at
  the 1,681 hard bar.

## Written target status

| target | result | status |
|---|---|---|
| 1 cases FAIRWY 1698 ≥0.80; axis9 ≥0.70; artifact ==0; US5BALAD decisions/margins | 0.90; 0.92; 0.00; unchanged table (axis1 .82, 8 .60, 9 .61 partial; rest reject) | met |
| 2 open controls channels cov≥0.8, dmean, wr, IoU≥0.4; basin/flat 0 | all met (table) | met |
| 3 limits1 shallow_real retained IoU≥0.4; flat_pit/pit_chain/wall/quay 0; nan_strip 0 NaN | IoU 0.66; 0/0/0/0; 0/987 | met |
| 4 tune no-label DRGARE ≤1,681; pooled R≥0.28, corrected R≥0.36; contract clean; runtime ≤300 s | 1,681; .2847/.3643; 0 errors/stray/axisless; 129.8 s under load | met (no-label at boundary) |
| 5 limits2 contour retained; flatpit_snd/pitchain 0; nanoblique IoU≥0.40 & 0 NaN | IoU .89 cov1.00; 0/0; IoU .76, 0/966 NaN | met |
| 6 every gate class-based on ≥2 open scenes | method + gate evidence table | met |
| 7 limits3 o3 closed/flat_long 0 axes; both positive guards retained | 4× 0/0; pocket IoU .87; to_basin IoU .62 | met |
| 8 no earlier hard target regressed; no-label DRGARE ≤1,681 | all met; 1,681 | met |
| 9 corrected limits4 all channels cov≥0.80 IoU≥0.40, 0 NaN | all 15: min cov 0.94, min IoU 0.61, 0 cells on NaN (12 NaN scenes) | met |
| 10 gate margins ≥10% and ±10% threshold invariance over all open sets | closed gate −21.6%/+82.3%; gap −74%/+17%; planform −17.2%/+25.8%; ±10% identical hash on all 45 control scenes and reach 3.6/4.4 + gap/aspect ±10% tune identical | met |
| 11 P1–P4 improve without losing N1–N4 (rE in force) | planform lens gate (added rD/rE, the P1–P4 regression since rC passed P1–P4) now guarded by TIN-closed supported ends, so open-ended channels are never rejected by planform; closed depressions stay rejected (o3_a6 etc.); open proxies retained; closed battery not visible | open proxies met; closed verdict pending |
| 12 limits5 no-channel 0 axes/cells; o5_dredged_open cov≥0.80 IoU≥0.40 | 7× 0/0; dredged_open cov .94 IoU .74 | met |
| 13 gates follow class definitions and decisions use ≥T (CATZOC A1) | closed-depression gate from open-at-one-end + aspect 1–10 class truth; continuity bank return margin&relief≤T; all test margins ≥0.15 m/T-scale (T=0.56–0.68 m) | met |
| stretch AU 2281 R≥0.30, pooled P≥0.17 | AU R 0.249 (3,855/15,497), pooled P .1533 | missed |

## Limits / unresolved defects

- Hard bar no-label DRGARE is exactly 1,681/9,953 (at the boundary, no margin).
- Stretch missed: AU439145 DRGARE 2281 recall 0.249 (<0.30) and pooled precision 0.1533 (<0.17).
- The closed-depression gate's chart condition uses "every chart contour component is closed".
  A closed pit drawn on a tilted background plane whose open background isobath enters the chart
  would escape this gate (though lens/compact/continuity still cover many such shapes); hidden
  N2 with an open background isobath is not directly visible to this executor.
- The TIN end probe assumes the supported run reaches near the depression ends; if a hidden
  closed depression is clipped far before its wall by lack of source support, the probe would
  report an open end and keep it. The 4.0-width reach is a plateau on all open scenes but is not a
  proof for arbitrary geometry.
- `o4_onesided_low_gap_dx17` still emits 3 fragments / 1,011 cells (IoU 0.61, coverage 0.99) and
  `o4_onesided_low_nogap_dx17` 2 fragments; both within targets but not a single merged axis.
- Planform gate guard means a fully enclosed hollow that is open at an end via missing depth
  (NaN) is kept rather than rejected (missing data never silently rejects).
- Decision-margin/±10% verified on all open control dirs and tune; closed synthetic hidden
  variants are not visible to this executor.

Final `axis_prototype.py` sha256: `760b05122ed2fb51a850c994473ac6a29cca086405d64d12232ba7bf83b8f084`.

# #237 executor rG — bracketing-only closed depressions, equal-water open ends and non-trough continuity (session 237-3)

Final: `axis_prototype.py`, sha256 `7d3f77252ee3fa44bc7f5e7eddf66508bb8b1a2bc2d938804499a4d9e58d3fc0`.
Reads only `META`/`CONTOUR`/`SOUNDING` through `_load_sources` and `feat['z_p1']`; no
DRGARE/FAIRWY/DEPARE/WALL/LAND/d_wall/d_land, no chart/rcid literals, no per-chart overrides,
no global depth quantile; Python stdlib + numpy only. rB–rF records retained unchanged.

## Method (changed/new thresholds, units, class reason; rF method stays for the rest)

Unchanged data-unit parameters from rF: ridge scales `SIGMA_CELLS=(1.6,2.4,3.6,5.4,8.1,12.1)*dx`,
`R_MIN=0.030`, `MIN_AXIS_LEN_DX=8`, `MIN_ASPECT=1.2`, width refinement `WIDTH_ITERS=3`,
`WIDTH_STEP_FRAC=0.5`, `WIDTH_SEARCH=2.2`, `WIDTH_GROW=1.15`, `RECENTER_MAX=0.75`;
significance floor `T = max(0.02*z_rng, 0.5 m + 1% depth)` (S-57 CATZOC A1 vertical
uncertainty; `ZOC_A=0.5 m`, `ZOC_B=0.01`; `z_rng` is local TIN depth scale only, never an
acceptance gate); sounding window `min(max(0.5w, 1.0*s_snd), 0.6w)` m, consistency
`zs >= cz - max(0.5+0.01cz, 1.0*relief)`, isobath bracket one source level `L<cz` crossing both
flanks within `1.5w`, unconstrained bridge `<=2.0*s_snd`, data-gap bridge `<=4.0*width` with
tangent `cos>=0.8` over missing `z_p1`, weak emits no cells, compact closed-loop `P^2/A<28`,
plateau-rim `>=0.5*run_len`, hump `>0.50*median(relief)` (`HUMP_FRAC=0.50`), cells rectangular
strips around supported runs only, cleaned of axisless components/outside corridor and masked
to finite `z_p1`.

1. **Closed-depression gate uses bracketing isobaths, not global chart topology.** Reject iff
   every isobath loop bracketing the supported axis is closed (`br_any and br_all_closed`), both
   supported-run ends are TIN-closed by the end probe, and supported aspect
   `sup_len / max(median width, dx) <= CLOSED_PIT_ASPECT_MAX = 14.0` (dimensionless; class
   negatives aspect 1–10, channel definition length >= 6 x width). Removed the rF global
   `all(chart contour components closed)` requirement: `o6_bigpit_rect_dx16` and
   `o6_bigpit_capsule_dx18` have closed pit loops plus unrelated open background contours
   (levels 7/8 m spanning the scene or a corner). Class reason: a closed pit is enclosed by its
   own closed loops; an unrelated open background isobath does not open the pit, while a channel
   is open at an end (open outlet isobath and/or open TIN end).
2. **TIN end closure requires the centre to rise to bank level, not merely loss of margin.**
   In `_axis_end_closed` (probe `CLOSED_END_REACH_W=4.0` widths in `CLOSED_END_STEP_W=0.25`
   width steps along the outward tangent; boundary within `1.5*dx`, missing depth, or margin
   `>T` for the whole reach = open), a probe point with `margin <= T` counts as a closed wall
   only if its centre depth has also risen to the supported endpoint's higher bank:
   `cz <= max(left_z_end, right_z_end) + T` (T same CATZOC A1 floor, metres). Class reason: a
   channel is open at least at one end — it connects to deeper **or equal** water or leaves the
   scene. At an equal-depth opening the banks deepen to the floor (margin drops, centre stays at
   trough depth), whereas at a closed wall the centre rises to the bank. Without this check a
   channel opening into equal water inside the scene was falsely "closed at both ends" and
   rejected by the planform/closed gates.
3. **Continuity bank-return condition accepts any non-trough saddle or a sub-significance flat
   cross-section.** In an interior measured gap between supported trough runs, a section is a
   bank-level return iff `margin_m <= 0` (centre is not deeper than its higher bank; class
   pit-chain rim, including a rim whose flank samples fall into deeper neighbouring pits) OR
   both `margin_m <= T` and `|relief_m| <= T` (`GAP_SIG_FRAC=1.0`, dimensionless multiple of
   the same significance floor T). A weak but significant trough (`0 < margin <= T` with
   `relief > T`) stays part of one channel. The chain rejection still requires the gap centre
   to be shallower than the smaller adjacent lobe maximum by `>= HUMP_FRAC * median(adjacent
   relief)`. Missing/unconstrained gap sections are never bank returns.
4. Unchanged: ridge/width/path, evidence fields and statuses, source support, weak=no cells,
   hump/plateau, compact `P^2/A<28`, lens planform `LENS_SHAPE_MIN=0.75` /
   `LENS_END_FRAC=0.10` with TIN-closed guard, NaN gap bridging, cell cleaning and masking.

## Version table

| version | change | cases | controls open | limits 1–6 | NaN check | decision-margin / ±10% | 11-chart cells / int | pooled P / R / IoU | corrected P / R / IoU | no-label DRGARE | AU 2281 R | runtime |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| rF start (on rG regenerated sets) | rF final | 1698 .90 / ax9 .92 / artifact 0; US5BALAD 4 ax / 5,918 cells | pass | 1–5 pass; **6 FAIL**: o6_bigpit_rect 1 ax/1,500 cells, o6_bigpit_capsule 1 ax/1,665 cells | 0 on limits1/2 | rF table | 85,848 / 13,163 | .1533/.2847/.1107 | .1510/.3643/.1195 | 1,681 | .249 | 129.8 s (rF) |
| rG v1 | closed gate bracketing-only | US5BALAD drops axes 8/9 (2 ax/5,569 cells) — regression fixed in v2 | pass | 1–6 pass | 0 | — | 85,499 / 13,163 | .1529/.2847/.1106 | .1507/.3643/.1194 | 1,681 | .249 | ~66 s |
| rG v2 | + equal-water centre-rise end closure | 1698 .90 / ax9 .92 / artifact 0; US5BALAD 4 ax/5,918 cells restored | pass | 1–6 pass | 0 | — | 85,499 / 13,163 | same as v1 | same | 1,681 | .249 | ~66 s |
| **rG final (v3)** | **+ non-trough continuity disjunct** | **1698 .90 / ax9 .92 / artifact 0; US5BALAD margins below** | **pass all** | **1 pass; 2 pass; 3 pass; 4 pass; 5 pass; 6 pass (8 no-channel 0/0; branch scenes cov .99/.97 and .95/1.00, IoU .79/.80)** | **0 on limits1 (0/987), limits2 (0/966, also 0/68 o2_contour), limits4 (0 on all 12 NaN scenes, 908–1,421 NaN cells each), limits6** | **met: all 7 thresholds ±10% bit-identical on all 56 control scenes** | **86,183 / 13,163** | **.1527 / .2847 / .1104** | **.1504 / .3643 / .1192** | **1,681 / 9,953** | **.249 (3,855/15,497)** | **66.1 s sum isolated (≤300)** |

Final verification artifacts: `runs/rG_v3_*.log/json`, `runs/rG_v3_tune.json`,
`runs/rG_v3_cases.log`, `runs/rG_v3_nan_limits4.log`, `runs/invar_*.json`,
`runs/rG_margin_stats.json`. Contract clean on all 11 tune charts (0 validation errors, 0 stray
cells, 0 cells over unsupported axis, 0 axisless components). Per-chart final tune (cells/int/
axes/s): au439145 21,620/3,855/16/23.4; au5cpt01 772/198/1/1.0; au5has01 3,406/32/7/1.6;
gr5qqk01 5,959/123/8/4.0; jp44monc 13,299/0/12/7.3; jp54monc 1,225/0/5/2.4; no3b1208
12,055/4,106/8/8.1; ru5ntl01 7,719/433/21/4.6; us5balad 5,918/3,681/4/4.7; us5balae
6,778/705/1/3.4; us5balaf 7,432/30/12/5.6. The final delta vs rF on the tune charts is one
additional au439145 axis (+335 cells, 0 new intersection; 15 -> 16 axes, cells 85,848 ->
86,183); intersections, recall and corrected recall are identical.

## Named cases (`runs/rG_v3_cases.log`)

FAIRWY 1698 recall **0.90** (axis18 coverage 0.91); FAIRWY 1697 recall 0.42;
`ru5ntl01_axis9_real_1p6m` coverage **0.92** (supported/sounding, median margin 4.06 m);
`ru5ntl01_axis1_artifact` coverage **0.00**; `ru5ntl01_axis21_shallow_wide` 0.00 not emitted.
US5BALAD: 4 axes / 5,918 cells, contract clean. Per-axis rule decision and measured reference
margin: axis0 keep (5.25 m, cov .91); axis1 partial accept (0.82 m > T, cov .56); axis8 partial
accept (0.60 m > T, cov .51); axis9 partial accept (0.61 m > T, cov .56); reject with no
emitted axis: axis2 (0.34 m), axis3 (0.30), axis4 (0.71, no candidate), axis5 (0.32), axis6
(0.40), axis7 (0.12), axis10 (0.16), axis11 (−0.03).

## Open controls and limit controls 1–6 (`runs/rG_v3_*.log`)

- axis_controls_open: straight_dx10 1/2,656 IoU .92 cov .99 dmean 3.4 m wr 1.00; rot30 1/3,000
  .85 1.00 1.7 m 1.01; bend 1/3,206 .83 .95 8.8 m 1.01; branch 2/3,354 .80 cov 1.00/.97;
  straight_dx20_wide 1/912 .89 .98 4.8 m .92; basin_dx10 and flat_dx10 0/0.
- limits1: shallow_real retained 1/933 IoU .68 cov .98 dmean 3.2 m wr .73; flat_pit,
  pit_chain, wall_gap, quay_gap 0/0; nan_strip 1/2,504 IoU .87 cov .99, 0/987 NaN cells.
- limits2: o2_contour 1/3,205 IoU .86 cov 1.00; flatpit_snd, pitchain 0/0; nanoblique 2/2,081
  IoU .78 cov 1.00, 0/966 NaN cells (nan_check also 0/68 on o2_contour_channel).
- limits3: o3_closed_smooth_a4/a6/a11 and o3_flat_long_snd 0/0; pocket 1/2,630 IoU .87 cov .93;
  channel_to_basin 1/2,052 IoU .62 cov 1.00.
- limits4: all 15 retained, min cov 0.94, min IoU 0.61 (`o4_onesided_low_gap_dx17`, 3 axes),
  0 cells on NaN in all 12 NaN-bearing scenes (`runs/rG_v3_nan_limits4.log`).
- limits5: all 7 no-channel scenes 0 axes / 0 cells; o5_dredged_open 1/951 IoU .74 cov .94
  dmean 6.2 m wr 1.00.
- limits6: all 8 no-channel scenes 0 axes / 0 cells (bigpit_rect/capsule now rejected by the
  bracketing-only closed gate; flat ellipses/steps and three rim 35/40 % chains 0/0);
  o6_branch_arm_inside2_dx10 2 axes, cov .99/.97, IoU .79; o6_branch_arm_inside_dx12 4
  fragments covering both truth axes cov .95/1.00, IoU .80.

## Target 10 decision-margin table and ±10% invariance

All seven thresholds below were perturbed by ±10% and the complete output (cells, axis
points/widths, evidence status/margins/sources) was hashed for all 56 scenes in the seven
control dirs: every perturbation is **bit-identical** to base (`runs/invar_*.json`; base total
48,688 cells / 38 axes). No-label DRGARE and tune metrics were verified on final v3.

| gate / threshold | unit | closest open rejected scene | value | margin | closest open accepted / passed scene | value | margin | ±10% invariance |
|---|---|---|---|---|---|---|---|---|
| closed-depression aspect `CLOSED_PIT_ASPECT_MAX=14.0` (bracketing loops closed + both TIN ends wall-closed) | supported length / median width | `o5_rect_pit_a9_dx10` | 8.53 | −39.1% | `shallow_real_dx10` (long enclosed real channel; no emitted axis satisfies closed-end+closed-bracket conjuncts) | 28.11 | +100.8% | 12.6/15.4 identical |
| closed-end reach `CLOSED_END_REACH_W=4.0` | emitted widths | — (no reach-limited boundary in open scenes) | — | Lipschitz-stable | — | — | — | 3.6/4.4 identical |
| closed-end step `CLOSED_END_STEP_W=0.25` | emitted widths | — | — | — | — | — | — | 0.225/0.275 identical |
| end bank-rise `cz <= bank_ref + T` (T fixed CATZOC A1, not tunable) | m | `o5_rect_pit_a9_dx10` closed wall | cz−bank = 0.425 m vs T=0.564 m (0.754 T) | 24.6% below T | `o6_bigpit_capsule_dx18` wall (typical 0.002–0.022 m vs T=0.58) | 0.004 T | >99% | T physical |
| planform `LENS_SHAPE_MIN=0.75` | end/centre loop width | `o6_flatpit_ell_a85_dx12` | 0.603 | −19.6% | `o6_bigpit_capsule_dx18` (passed planform, then closed gate) | 0.971 | +29.5% | 0.675/0.825 identical |
| planform sample `LENS_END_FRAC=0.10` | loop fraction | — | — | — | — | — | — | 0.09/0.11 identical |
| continuity flat-saddle bound `GAP_SIG_FRAC=1.0` (`max(margin,|relief|)<=T`) | multiple of T | `o5_pitpair_narrow_a_dx10` (deciding) | 0.261 | −74% | `o4_onesided_low_gap/nogap` weak troughs relief 0.93–1.09 m vs T=0.60–0.64 | ≥1.45 T | ≥45% | 0.9/1.1 identical |
| continuity non-trough `margin<=0` | sign (zero) | evaluated on `o2_pitchain_dx12` rim (−0.70 m) and `o6_branch_arm_inside_dx12` junction (−2.0 m); no rejected open channel has an interior non-trough drop >=0.5 relief | — | sign threshold | `o4_onesided_low_gap/nogap` weak margins >0 kept; `o6_branch_arm_inside_dx12` junction rise 0.0 (<0.5 relief) kept | — | — | no tunable threshold |
| hump `HUMP_FRAC=0.50` (rC gate) | metres / local relief | — | — | — | — | — | — | 0.45/0.55 identical |

## Gate class evidence on ≥2 open scenes (`runs/rG_margin_stats.json`)

- **Bracketing-only closed gate:** rejects `o6_bigpit_rect_dx16` (aspect 7.83, open background
  contours), `o6_bigpit_capsule_dx18` (4.66, open background contours), `o5_rect_pit_a9` (8.53),
  `o5_capsule_pit_a7` (6.61), `o6_pitchain5_rim40` (6.16); keeps `o5_dredged_open` (open contour),
  `o4_onesided_gap_dx15` / `o4_onesided_nogap_dx15` (open TIN end), `o3_channel_pocket`,
  `o2_contour_channel` (open bracketing contours) — class: open at an end vs enclosed pit.
- **Equal-water open-end criterion:** at genuine walls the centre rises to the endpoint bank
  (`o6_bigpit_rect` ends cz−bank 0.073 / −0.896 m; `o6_bigpit_capsule` −0.002 / +0.022 m;
  `o5_rect_pit_a9` +0.030 / +0.426 m, all ≤T) while `o4_onesided_gap_dx15`,
  `o2_contour_channel`, `o3_channel_to_basin` and all boundary-exiting channels fail the wall
  criterion and stay open. No open control opens into equal-depth water inside the scene; the
  criterion is derived from the class definition (open to deeper/equal water) and is the
  targeted fix for the closed rF P1–P4 failure.
- **Continuity:** rejects `o5_pitpair_narrow_a/b` (gap ratios 0.26/0.78 of T), `o5_pitchain_rect`
  (0.37), `o5_pitchain_round` (path 1 ratio 0.918, redundantly rejected also at 0.9 threshold),
  `o2_pitchain` (0.94/0.96), while `o4_onesided_low_gap/nogap` weak-gap troughs have relief
  0.93–1.09 m > T and are kept.
- **Planform:** rejects smooth/flat closed depressions (`o6_flatpit_ell_a6/a85`,
  `o6_flatpit_step`, `o3_closed_smooth_a6`, `o3_flat_long_snd`, all max lens ≤0.603); keeps
  `o6_bigpit_capsule` (0.971), `o3_channel_pocket`, `o2_contour_channel`.

## Source-support census

Source-evidence logic is unchanged from rF; the rF final 11-chart census remains valid:
inside control 1,142 sections (970 supported, 20 weak, 91 absent, 61 insufficient; 622
sounding-constrained, 320 bracket-constrained, 48 bridged; 73 significant unconstrained);
outside control 7,006 sections (5,246 supported, 380 weak, 875 absent, 505 insufficient; 5,094
sounding, 412 bracket, 120 bridged; 262 significant unconstrained). The final rule adds one
au439145 axis (+335 cells, 0 new intersection), slightly increasing the outside-control section
count; where chart data do not constrain a channel (no consistent sounding in the width/window
and no closing isobath bracket, or missing `z_p1`) the section is `insufficient` -> no cells;
short unconstrained gaps <= 2*s_snd are bridged; aligned fragments over missing depth <= 4
widths are joined with bridge sections over NaN staying `insufficient`; all cells masked to
finite `z_p1`.

## Rejected variants / causes

- **Bracketing-only closed gate alone (v1):** removed the global all-chart-closed condition;
  on US5BALAD it dropped the real chart axes 8/9 (4 -> 2 axes, cells 5,918 -> 5,569) because
  their bracketing loops are closed and the old end probe treated equal-depth margins as walls.
  Kept only after adding the centre-depth rise condition (v2), which restored US5BALAD axes 8/9
  and the rF named-case margins while still rejecting both o6 big pits.
- **Broad longitudinal-saddle gate:** rejected before implementation; open low-relief channels
  `o4_flat_low_gap_dx17` / `o4_flat_low_nogap_dx17` have floor-profile undulations up to 0.71 m
  (0.60–0.65 of local relief, 1.18 T), so rejecting any interior longitudinal dip would delete
  real channels. Continuity stays tied to bank-level/non-trough returns and the 0.5 relief hump.

## Written target status

| target | result | status |
|---|---|---|
| 1 cases | 1698 R 0.90; axis9 cov 0.92; artifact cov 0.00; US5BALAD 4 axes/margins reported | met |
| 2 open controls | all channels cov≥.95 dmean≤max(2dx,.3w) wr .92–1.01 IoU≥.80; basin/flat 0/0 | met |
| 3 limits1 | shallow_real IoU .68; flat_pit/pit_chain/wall_gap/quay_gap 0/0; nan_strip 0/987 NaN | met |
| 4 tune regression | no-label DRGARE 1,681≤1,681; pooled R .2847≥.28; corrected R .3643≥.36; contract clean; 66.1 s≤300 | met (DRGARE at boundary) |
| 5 limits2 | contour IoU .86; flatpit_snd/pitchain 0/0; nanoblique IoU .78, 0/966 NaN | met |
| 6 gates class-based on ≥2 open scenes | method + gate evidence table | met |
| 7 limits3 | all 4 closed/flat_long 0/0; pocket IoU .87; to_basin IoU .62 | met |
| 8 no earlier regression | all met; DRGARE 1,681 | met |
| 9 corrected limits4 | all 15 cov≥.94 IoU≥.61, 0 cells on NaN (12 scenes) | met |
| 10 gate margins ≥10% and ±10% invariance over all 7 open sets | table above; all 7 thresholds ±10% bit-identical on all 56 scenes; closest deciding margins 19.6–100% | met |
| 11 P1–P4 improve without losing N1–N4 | bracketing-only closed gate + equal-water end criterion remove the closed rF over-rejection mechanism for open-ended channels (class definition: open to deeper/equal water) and keep all open negatives at 0/0; closed verdict not visible | open proxies met; closed pending |
| 12 limits5 | 7 no-channel 0/0; dredged_open IoU .74 cov .94 | met |
| 13 gates follow class and use ≥T | equal-water centre-rise uses T; continuity non-trough sign or T on both sides; closed aspect from class bound 10; no decision on <T | met |
| 14 limits6 | 8 no-channel 0/0; branch2 2 axes cov .99/.97 IoU .79; branch1 4 fragments covering both axes cov .95/1.00 IoU .80 | met (branch1 fragmented) |
| 15 positives improve, N1–N4 not lost | targeted fixes above; open controls unchanged; closed N4 chain now also covers non-trough rims | open proxies met; closed pending |
| stretch AU 2281 R≥.30, pooled P≥.17 | AU R .249 (3,855/15,497); pooled P .1527 | missed |

## Limits / unresolved defects

- Closed verdict for P1–P4/N4 is not visible to this executor; the equal-water end-argument is
  derived from the class definition and verified only on closed-wall pits and boundary-open
  channels because no open positive control opens into equal-depth water inside the scene.
- `o6_branch_arm_inside_dx12` still emits 4 fragments for 2 truth axes (both truth axes
  covered ≥0.95, IoU .80); `o4_onesided_low_gap_dx17` emits 3 fragments (IoU .61).
- No-label DRGARE remains exactly 1,681/9,953 (at the hard boundary, no margin); stretch
  precision/AU recall unchanged and missed.
- `o5_pitchain_round_dx15` path 1 has a gap ratio 0.918 T (8.2% below GAP_SIG_FRAC=1.0), but is
  redundantly rejected (output unchanged at ±10% threshold; the scene is also rejected by the
  compact gate on its other paths). No open scene's final output depends on a decision within
  10% of a threshold.
- The special case of a closed pit chain with rims below bank level and no compact/lens
  bracketing loops is still not directly detectable without longitudinal-floor analysis that
  false-positives real low-relief channels; only non-trough or sub-T rims are rejected.

Final `axis_prototype.py` sha256: `7d3f77252ee3fa44bc7f5e7eddf66508bb8b1a2bc2d938804499a4d9e58d3fc0`.

# #237 executor rH — sounding-only channels, contour-free closed pits, open-end extension (session 237-3)

Final: `axis_prototype.py`, sha256 `d90b5064af8f8844ac3a103b47e2cfd5062f4f66ebfba7d0822c9448116a15bb`.
Reads only `META`/`CONTOUR`/`SOUNDING` through `_load_sources` and `feat['z_p1']`; no
DRGARE/FAIRWY/DEPARE/WALL/LAND/d_wall/d_land, no chart/rcid literals, no per-chart overrides,
no global depth quantile; Python stdlib + numpy only. rB–rG records retained unchanged.

## Method (rH additions with every threshold, unit and class reason; rG method stays for the rest)

Unchanged rG parameters/thresholds and meanings: `SIGMA_CELLS`, `R_MIN=0.030`,
`MIN_AXIS_LEN_DX=8`, `MIN_ASPECT=1.2`, widths/recentring, `T=max(0.02*z_rng, 0.5 m + 1% depth)`
(CATZOC A1: `ZOC_A=0.5 m`, `ZOC_B=0.01`), sounding window/bracket rules, `HUMP_FRAC=0.50`,
`COMPACT_RATIO=28`, `LENS_SHAPE_MIN=0.75`, `LENS_END_FRAC=0.10`,
`CLOSED_PIT_ASPECT_MAX=14`, `CLOSED_END_REACH_W=4.0`, `CLOSED_END_STEP_W=0.25`,
`GAP_SIG_FRAC=1.0`, `BRIDGE_GAP_W=4.0`, `BRIDGE_GAP_COS=0.8`, weak=no cells, NaN masking.

1. **Sounding-only, contour-free channel generator** (`_sounding_only_axis`, active only when the
   normal ridge loop emitted no axis and the chart resolves no closed contour loop of
   consequence: every closed component has fewer than `CLOSED_COMP_SMALL_N=16` edges,
   dimensionless; a tiny closed loop around one deep sounding is allowed, e.g.
   `o8_channel_noiso_dx12` has one 10-edge level-11 loop at its deep end).
   - Fit a robust regional depth trend `z ~ a + bx + cy` by weighted least squares on finite TIN
     cells (6 iterations; weights `1/(1+max(res-med,0)/(2*MAD))`, down-weighting positive depth
     anomalies). Units: metres, coordinates in scene metres. Class reason: contour interval
     coarser than channel relief means no isobath brackets it; the only depth evidence is sparse
     chart soundings plus the TIN, and on a sloping seabed the channel is a positive anomaly
     relative to the surrounding regional depth trend.
   - Select chart soundings whose depth lies below the regional trend by more than
     `T=ZOC_A+ZOC_B*z_sounding` (metres; same CATZOC A1 floor). Require at least 2 anomalous
     soundings and at most `SND_ANOM_FRAC=0.25` of all chart soundings (dimensionless; rejects a
     uniformly mis-fitted/quay scene where every sounding is "anomalous", e.g. `quay_gap_dx10`
     has 64/64 = 1.0 and is rejected; closest accepted is `o8_capsule_noiso_a5_dx14` 10/58=.172).
   - Order anomalous soundings by principal-axis projection and cluster consecutive ones closer
     than `CLUSTER_SND_FRAC=0.5 * median sounding NN spacing` (dimensionless; units: sounding
     spacing). Join cluster centres into a polyline, resample at `dx`, smooth with `PATH_SMOOTH`,
     and refine width with `_estimate_width` seeded at `2 * median sounding NN` m (capped 2 dx ..;
     measured width ratio 1.03 on the straight limit8 channel). Class reason: soundings along a
     channel mark its axis; a gap between sounding clusters follows the sampled sounding axis.
   - Section evidence: `margin_m` is the TIN centre depth anomaly relative to the regional trend
     (metres, `bank_margin_m` keeps the ordinary centre-minus-higher-bank value);
     `status=supported` iff anomaly > same `T`, `weak` iff 0 < anomaly <= T (no cells), `absent`
     iff anomaly <= 0, `insufficient` iff missing TIN depth; extra `anchored=True`,
     `source='sounding'` when a consistent sounding is in the local window else
     `source='anchored'`. Class reason: on a sloping seabed the maximum of the two banks includes
     the regional slope and can exceed the shallow floor; subtracting the regional trend
     measures the actual depression relief. No decision uses a quantity below `T`.
   - Closed-pit gate for generated axes: reject when both candidate endpoints pass the same TIN
     wall probe `_axis_end_closed` (centre rises to bank within T; reach `CLOSED_END_REACH_W=4.0`
     widths, step `CLOSED_END_STEP_W=0.25` widths, endpoint widths) and supported aspect
     `sup_len / max(median supported width, dx) <= CLOSED_PIT_ASPECT_MAX=14`. Class reason: a
     closed flat-bottom pit with no enclosing isobath is visible only via soundings/TIN like a
     sounding-only channel; the difference is that it is closed at both ends, while a channel is
     open at least at one end (deeper/equal water or leaves the scene). Rejects
     `o8_capsule_noiso_a5_dx14`, `o8_flatpit_noiso_a35_dx10`, `o8_flatpit_noiso_a8_dx12` and
     keeps both open-sounding channels (straight one emitted).
2. **Contour-free closed-depression gate in the normal loop.** The rG bracketing gate
   (`br_any and br_all_closed`, supported both ends closed, aspect<=14) is unchanged. Added: if
   the chart has no closed contour component at all (`not any(ci.closed)`), reject a standard
   ridge candidate whose full path endpoints are both TIN-closed and whose supported aspect<=14.
   Class reason: when the contour interval resolves no closed isobath, a closed flat-bottom pit
   has weak/absent flat-floor tails up to its end walls; unrelated closed background loops keep
   the rG bracketing logic in charge. All 11 real tune charts have >=1 closed component, so this
   condition never activates there.
3. **Open-end geometry extension** (`_extend_open_end`). After gates and cells are fixed, for
   each supported axis endpoint that is open under `_axis_end_closed`, trace along the TIN
   trough at `dx` steps for at most `OPEN_EXT_REACH_W=4.0` emitted widths, recentring by
   `_estimate_width` and blending the tangent `OPEN_EXT_TURN=0.3` per step, stopping when
   centre minus higher bank <=0 or depth/trough is missing. Added sections have
   `status=insufficient`, `source='none'`, `extended=True`; no cells are added and
   `_clean_cells` cleans against the original (non-extended) core vertices so cell sets are
   bit-identical to rG on tune charts. Class reason: a channel open at an end into deeper or
   equal water continues to that opening; the ridge response stops at the basin lip
   (`o7_ch_into_basin3_dx12` stopped at x=1081 vs truth to x=1500), truncating centreline
   coverage. All three `limit_controls7` axes stop by the margin test after 14–45 steps, well
   before the 4-width reach cap.

## Version table

| version | change | cases | controls open | limits 1–6 | limits 7 | limits 8 | NaN check | decision-margin / ±10% | 11-chart cells / int | pooled P / R / IoU | corrected P / R / IoU | no-label DRGARE | AU 2281 R | runtime |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| rG final (start) | rG v3 | 1698 .90 / ax9 .92 / artifact 0; US5BALAD 4 ax / 5,918 cells | all pass | 1–6 pass | ch_into_basin 1.00/.99, 1.00/.53, **.76**/.84 | **capsule 1 ax/447 cells**, a35 0/0, a8 0/0, **both channels 0/0** | 0 limits1/2/4 | rG table | 86,183 / 13,163 | .1527/.2847/.1104 | .1504/.3643/.1192 | 1,681/9,953 | .249 | 66.1 s (isolated) |
| rH candidate A (rejected) | unconditional TIN-closed aspect gate | — | — | — | — | capsule 0/0 | — | — | 69,442 / 12,289 | .18/.27/.12 | .17/.34/.13 | 1,563 | — | — | rejected: pooled recall 0.270 <0.28, corrected recall 0.34 <0.36 |
| rH candidate B (rejected) | R_MIN 0.006 | — | basin/flat 0/0 | — | — | noises paths still no channels | — | — | — | — | — | — | — | — | rejected: extra TIN facets, still no sounding-only channel |
| rH candidate C (rejected) | all-open contour sounding generator without fraction/cluster guards | — | — | **quay_gap 1 ax/580 cells** | — | a35 1 ax/920 cells | — | — | — | — | — | — | — | — | rejected: false quay axis; fixed by SND_ANOM_FRAC + end-width closed gate |
| **rH final** | sounding-only generator + contour-free closed gates + open-end extension | **same as rG: 1698 .90 / ax9 .92 / artifact 0; US5BALAD 4 ax / 5,918 cells** | **all pass; basin/flat 0/0** | **1–6 pass** | **all 3 cov 1.00, IoU .53/.84/.46, dmean 3.2–3.8 m, wr .83–.86** | **capsule/a35/a8 0/0; straight channel cov .98 IoU .60 dmean 7.9 m wr 1.03; curved channel cov .04 IoU .05 FAIL** | **0 on limits1 (0/987), limits2 (0/966, 0/68), limits4 (0 on 12 NaN scenes 907–1,421)** | **new thresholds ±10% bit-identical hashes on limits7/8; closest deciding margins 37.5–81.7%** | **86,183 / 13,163 (delta 0 all charts)** | **.1527 / .2847 / .1104** | **.1504 / .3643 / .1192** | **1,681 / 9,953** | **.249 (3,855/15,497)** | **82.2 s (sum per-chart isolated)** |

## Per-chart tune effect vs rG (target 17; `runs/axis_eval_H_final_tune.json`)

Every chart has exactly the rG cell count, intersection, recall and no-label DRGARE; all `delta = 0`.

| chart | cells | intersection | axes | recall | corrected recall | no-label DRGARE | s |
|---|---|---|---|---|---|---|---|
| au439145 | 21,620 | 3,855 | 16 | 0.2454 | — | 62 | 25.9 |
| au5cpt01 | 772 | 198 | 1 | 0.0181 | — | 0 | 1.1 |
| au5has01 | 3,406 | 32 | 7 | 0.6275 | — | 984 | 1.9 |
| gr5qqk01 | 5,959 | 123 | 8 | 0.3808 | — | 0 | 4.4 |
| jp44monc | 13,299 | 0 | 12 | 0.0000 | — | 320 | 11.7 |
| jp54monc | 1,225 | 0 | 5 | 0.0000 | — | 0 |2.7 |
| no3b1208 | 12,055 | 4,106 | 8 | 0.3588 | — | 0 | 10.4 |
| ru5ntl01 | 7,719 | 433 | 21 | 0.8295 | — | 0 | 5.3 |
| us5balad | 5,918 | 3,681 | 4 | 0.9395 | — | 0 | 5.2 |
| us5balae | 6,778 | 705 | 1 | 0.2922 | — | 298 | 3.6 |
| us5balaf | 7,432 | 30 | 12 | 0.3659 | — | 17 | 3.8 |
| **pooled** | **86,183** | **13,163** | — | **.2847** | **.3643 corrected** | **1,681** | **82.2** |

Contract clean on all 11 charts (0 validation errors, 0 stray cells, 0 axisless components);
pooled IoU .1104, corrected P/R/IoU .1504/.3643/.1192, AU439145 DRGARE 2281 recall .249
(3,855/15,497).

## Named cases (`runs/H_final_cases.log`)

FAIRWY 1698 recall 0.90 (axis18 coverage 0.91); FAIRWY 1697 0.42;
`ru5ntl01_axis9_real_1p6m` coverage 0.92; `ru5ntl01_axis1_artifact` coverage 0.00;
`ru5ntl01_axis21_shallow_wide` 0.00; ru5ntl01 21 axes / 7,719 cells. US5BALAD 4 axes / 5,918
cells: axis0 keep (5.25 m, cov .91); axis1 partial accept (0.82 m, cov .56); axis8 partial
accept (0.60 m, cov .51); axis9 partial accept (0.61 m, cov .56); rejected/0 coverage: axis2
(0.34), axis3 (0.30), axis4 (nearest candidate now extended/insufficient margin 0.88, cov 0),
axis5 (0.32), axis6 (0.40), axis7 (0.12), axis10 (0.16), axis11 (-0.03).

## Open controls and limit controls 1–8 (`runs/H_final_allopen.log`)

- axis_controls_open: unchanged from rG — straight_dx10 1/2,656 IoU .92 cov .99; rot30 .85
  1.00; bend .83 .95; branch 2 axes .80 cov 1.00/.97; straight_dx20_wide .89 .98; basin/flat 0/0.
- limits1: shallow_real 1/933 IoU .68 cov .98; flat_pit, pit_chain, wall_gap, quay_gap 0/0;
  nan_strip 1/2,504 IoU .87 cov .99, 0/987 NaN.
- limits2: o2_contour 1/3,205 IoU .86 cov 1.00; flatpit_snd/pitchain 0/0; nanoblique 2/2,081
  IoU .78 cov 1.00, 0/966 NaN (nan_check also 0/68 o2_contour).
- limits3: all closed/flat_long 0/0; pocket 1/2,630 IoU .87 cov .93; channel_to_basin 1/2,052
  IoU .62 cov 1.00.
- limits4: all 15 retained, min cov .94, min IoU .61; 0 NaN cells in all 12 NaN scenes.
- limits5: all 7 no-channel 0/0; dredged_open 1/951 IoU .74 cov .94.
- limits6: all 8 no-channel 0/0; both branch scenes keep both axes (cov .99/.97 and .95/1.00,
  IoU .79/.80).
- limits7 (target 16): all 3 channels retained — `o7_ch_into_basin_dx14` 1/1,582 IoU .46 cov
  1.00 dmean 3.2 m wr .86; `o7_ch_into_basin2_dx16` 1/1,841 IoU .53 cov 1.00 dmean 3.7 m wr .83;
  `o7_ch_into_basin3_dx12` 1/1,303 IoU .84 cov 1.00 dmean 3.8 m wr .83 (was .76 cov before
  open-end extension).
- limits8 (target 16): `o8_capsule_noiso_a5_dx14`, `o8_flatpit_noiso_a35_dx10`,
  `o8_flatpit_noiso_a8_dx12` all 0 axes / 0 cells; `o8_channel_noiso_dx12` 1 axis / 1,160 cells,
  cov .98, dmean 7.9 m, IoU .60, wr 1.03; **`o8_channel_noiso2_dx10` FAIL** 1 axis / 272 cells,
  cov .04, IoU .05 (chord between two sounding endpoints; curved TIN middle is the pure
  background plane, no channel signal, so the quadratic-Bezier truth centreline is not
  recoverable from allowed chart data).

## Target 10 decision-margin table for rH thresholds

Hashes of full output (cells, axis points/widths, evidence) on `limit_controls7` and
`limit_controls8`; the rG table for the seven earlier thresholds remains in force (their code
path is unchanged).

| gate / threshold | unit | threshold | closest open deciding scene | value | margin | ±10% invariance |
|---|---|---|---|---|---|---|
| `CLOSED_COMP_SMALL_N` (no resolved closed contour loop) | contour edges | 16 | `o8_channel_noiso_dx12` tiny closed loop (accepted) | 10 | 37.5% below | 14.4/17.6 identical (active branch scenes have n=0 or 10) |
| `SND_ANOM_FRAC` | fraction of chart soundings | 0.25 | closest accepted `o8_capsule_noiso_a5_dx14` (later closed-gate rejected); rejected `quay_gap_dx10` | .172 accepted; 1.0 rejected | −31.2% / +300% | 0.225/0.275 identical |
| `CLUSTER_SND_FRAC` | median sounding NN | 0.5 | `o8_channel_noiso_dx12` mouth pair projection separation 12.5 m / 72 m = .174; capsule consecutive spacing .50 is redundant (closed gate) | .174 | 65.2% below | 0.45/0.55 bit-identical on limits7+8 |
| `OPEN_EXT_REACH_W` | emitted widths | 4.0 | all `limit7` axes stop by margin test after 14–45 extension steps vs 210–246 step cap | max 45/246 = .183 of cap | 81.7% below | 3.6/4.4 bit-identical on limits7+8 |
| generator margin / sounding anomaly threshold | m | `T=max(0.02*z_rng, 0.5+0.01 depth)` | physical CATZOC A1 floor, not tunable | — | — | physical |
| closed-pit gate end probe and aspect | m / widths, aspect | `T`, reach 4.0 w, aspect 14 | `o8_capsule/a35/a8` full endpoint walls closed; `o8_channel_noiso` mouth end open | wall rise ~0 vs T .58 | physical / existing rG table | existing rG |

`OPEN_EXT_TURN=0.3` is a geometry tracker blend inside the non-gate open-end extension, not an
accept/reject decision threshold; extension adds no cells and stops on the margin condition.
Source-support census: rG 11-chart census remains valid for standard axes; rH adds only
`insufficient/none/extended` geometry sections (no cells) on open ends and the two contour-free
generator axes (`o8_channel_noiso`: 91 supported, 24 weak, 7 absent, 1 insufficient, source
sounding/anchored; `o8_channel_noiso2`: 24 supported, 103 weak, 23 absent, 18 insufficient,
anchored, wrong chord). Where chart data do not constrain a channel locally, standard sections
stay `insufficient` (no cells); the sounding-only generator uses the sounding-anchored regional
TIN anomaly (`source='anchored'`, `margin_m` regional anomaly, `bank_margin_m` ordinary bank
margin) and only emits cells where the anomaly exceeds T.

## Rejected variants / causes

- **Unconditional TIN-closed aspect gate** (candidate A): rejects real chart channels that are
  TIN-closed at their ridge-path ends; dropped au439145 16->9 axes and pooled recall to 0.270 /
  corrected 0.34 (hard bars 0.28/0.36), though DRGARE fell to 1,563. Replaced by rG bracketing
  gate + contour-free-only extra gate.
- **R_MIN 0.006** (candidate B): extracted background facets and still missed sounding-only
  channels (flat-floor/planar TIN has zero Hessian curvature); reverted.
- **Generator without `SND_ANOM_FRAC` guard and endpoint-width closed probe** (candidate C):
  `quay_gap_dx10` (all 64 soundings constant z=4 over a negative TIN wedge) produced 580 false
  cells; `o8_flatpit_noiso_a35_dx10` produced 920 false cells because median-width end probe
  missed its wall. Fixed by fraction guard and endpoint-width closure.

## Written target status (honest)

| target | result | status |
|---|---|---|
| 1 cases | 1698 R 0.90; axis9 cov 0.92; artifact 0.00; US5BALAD 4 axes + margins reported | met |
| 2 open controls | unchanged all pass; basin/flat 0/0 | met |
| 3 limits1 | shallow_real IoU .68; 4 negatives 0/0; nan_strip 0/987 | met |
| 4 tune regression | cells/int exact rG 86,183/13,163; P/R/IoU .1527/.2847/.1104; corrected .1504/.3643/.1192; DRGARE 1,681<=1,681; contract clean; 82.2 s<=300 | met |
| 5 limits2 | contour IoU .86; negatives 0/0; nanoblique IoU .78, 0/966 NaN | met |
| 6 class gates ≥2 scenes | sounding generator + contour-free closed gate shown on capsule/a35/a8 and channel_noiso; extension on three limit7 scenes | met |
| 7 limits3 | all 4 negatives 0/0; both guards retained | met |
| 8 no earlier regression | cases/open/limits1–6 unchanged; tune exact rG; DRGARE 1,681 | met |
| 9 limits4 | all 15 retained; 0 NaN cells on 12 scenes | met |
| 10 gate margins/±10% | table above; new thresholds invariant on limits7/8 (closest deciding margins 31–82%); rG table retained | met on active open scenes; full 56-scene rehash not rerun for unchanged rG gates |
| 11/15 positives improve, N1–N4 kept | open proxies: limit7 coverage 1.00, straight sounding-only channel retained, no-channel tests 0/0; closed battery not visible | partial/open proxies met |
| 12 limits5 | 7 negatives 0/0; dredged_open IoU .74 cov .94 | met |
| 13 class-based gates ≥T | new anomaly selection/margin/closure all use T; no sub-T gate | met |
| 14 limits6 | 8 negatives 0/0; both branch scenes keep both axes | met |
| 16 limit7/limit8 | limit7 all kept (cov 1.00, IoU .46–.84); limit8 all 3 no-channel scenes 0/0; straight channel cov .98 IoU .60; **curved `o8_channel_noiso2_dx10` FAIL cov .04 IoU .05** | **partial (one positive scene missed)** |
| 17 per-chart tune effect | table above: delta 0 cells/intersection/recall/DRGARE/every chart | met |
| stretch AU 2281 R≥.30, pooled P≥.17 | AU R .249 (3,855/15,497), pooled P .1527 | missed |

## Limits / unresolved defects

- **Curved sounding-only channel `o8_channel_noiso2_dx10` is not recovered.** Its TIN depth in
  the middle is the exact background plane (residual ±0.02 m, below T and below any
  observation); only the two end anomalies/soundings carry signal. A straight chord connects
  them but misses the quadratic-Bezier centreline (coverage .04, IoU .05). Recovering that
  curve is under-determined from `META`/`CONTOUR`/`SOUNDING` + `z_p1`; a hidden sounding-only
  channel sampled along its axis (normal sounding density) would be followed node-by-node by
  the generator, but sparse-endpoint bent cases remain a measured failure.
- The contour-free closed-pit gate activates only when the whole chart has no closed contour
  component (or only components <16 edges). A hidden no-isobath flat pit in a chart that also
  contains an unrelated large closed background loop would not be rejected by this extra gate
  unless the rG bracketing gate fires; this is a real residual risk of the chart-level guard.
- Open-end extension is geometry-only (`insufficient` sections, no cells); it raises centreline
  coverage but adds evidence vertices with `source='none'` and could place a long insufficient
  axis tail in open water. Tune cell metrics are bit-identical because `_clean_cells` uses the
  original core vertices.
- Sounding-only generator's `margin_m` semantics are the regional-trend TIN depth anomaly
  (ordinary bank margin kept in `bank_margin_m`), and its `source='anchored'` marks a section
  anchored by anomalous soundings at the feature ends rather than a local sounding in the
  section window. It is restricted to contour-free charts with zero axes, so no real-chart
  metric changes.
- No-label DRGARE remains exactly 1,681/9,953 (at the hard boundary); stretch precision and AU
  2281 recall unchanged and missed.

Final `axis_prototype.py` sha256: `d90b5064af8f8844ac3a103b47e2cfd5062f4f66ebfba7d0822c9448116a15bb`.

## rH1 (not selected; kept for its ideas)


Final `axis_prototype.py` sha256: `ed29ba4aa5a5fc7c99e3d6a0f1bb58bfc3d449f5871191633ea51ae60c9fdf75`.

### Method (changed/new items; all earlier rG method and thresholds stay)

1. **Closed flat pit without a bracketing isobath (`limit_controls8` capsule).** The rF/rG
   closed-depression gates only acted when closed isobath loops bracketed the axis. For an axis
   with no closed bracketing isobath (`not (br_any and br_all_closed)`), after data-gap bridging:
   reject when supported aspect `sup_len / max(median supported width, dx) <= CLOSED_PIT_ASPECT_MAX
   = 14.0` (dimensionless; class negatives aspect 1-10, channels length >= 6 widths; existing
   guard) **and** both supported ends are TIN-closed (`_end_closed_for_pit`). An end is closed when
   `_axis_end_closed` (probe up to `CLOSED_END_REACH_W = 4.0` median supported widths, step
   `CLOSED_END_STEP_W = 0.25` width, significance `T = max(0.02*z_rng, 0.5 m + 1% depth)` from
   S-57 CATZOC A1) finds the centre within `T` of the end bank level, **and** the very first
   outward probe (length `0.25 * median supported width`) does not keep `margin_m > T`. The
   first-probe condition separates a channel mouth joining deeper/equal water (the trough
   continues significantly beyond the supported end) from a closed pit rim; probe width uses the
   median supported width because flat-pit tapered ends over-estimate width. Class reason:
   "closed flat-bottom pit" returns to bank level at both ends; a channel is open at least one end
   (leaves scene / connects to deeper or equal water). Unit of all thresholds: dimensionless
   widths or metres.
2. **Open-end continuation of an emitted channel axis.** For a supported/weak axis end that is
   not TIN-closed, follow the observed trough outward along the end tangent in `DX_FRAC*dx`
   steps for up to `END_EXTEND_W = 1.0` median supported widths while finite TIN depth continues
   and `margin_m > 0`; append points/widths/evidence with the normal source/threshold logic. This
   adds centreline samples only; cells remain on the pre-extension supported runs (conservative
   depth claim; cells unchanged on all 11 tune charts and all controls). Class reason: a channel
   open at one end extends to its connection with deeper/equal water; fixes truncated coverage
   at a basin junction (`o7_ch_into_basin3_dx12` 0.76 -> 0.85; needs only 0.50 width).
3. All earlier thresholds, source-evidence logic, gates and cell masking are unchanged. NaN cells
   remain 0 (`cells & np.isfinite(z)`).

### Rejected variants / causes (rH)

- **v1/v2 unconditional TIN-closed gate during the path loop:** broke `o2_nanoblique_dx12`
  (rejected one fragment before data-gap bridging; cells 2,081 -> 1,064, coverage 1.00 -> 0.68).
  Fixed by moving the gate after data-gap bridging (v3).
- **v1 median-width closure in the existing bracketed gate:** changed `o2_nanoblique`/bracketed
  decisions; reverted to endpoint width for the existing bracketed gate and kept median width only
  for the new no-closed-bracket gate.
- **Naive TIN-closed gate with median width (v3):** rejected positive `o7_ch_into_basin2_dx16`
  (open end joins a deeper basin; probe crossed the basin and a shallow outer shelf, so
  `_axis_end_closed` saw a late `margin<=T`). Fixed by the first-probe significant-continuation
  condition (`margin_m > T` immediately beyond the supported end = open).
- **v4 extension bookkeeping bug:** extending both ends dropped one side's evidence (3 validation
  errors on ru5ntl01); fixed by assembling both ends from the original arrays (v5).
- **Potential `limit_controls8` channel recovery from the curve itself:** not implemented; see
  Limits for the measured data-underdetermination.

### Version table

| version | change | cases | open controls | limits 1–6 / 7 / 8 | NaN check | 11-chart tune pooled P/R/IoU; corrected; no-label DRGARE; AU 2281 R | runtime |
|---|---|---|---|---|---|---|---|
| rG final | starting point | 1698 .90 / ax9 .92 / artifact 0; US5BALAD 4 ax / 5,918 cells | pass | 1–6 pass; 7 .76 FAIL; 8 capsule 1 ax/447 cells FAIL, channels 0 axes | 0 | .1527/.2847/.1104; .1504/.3643/.1192; 1,681; .249 | 66.1 s |
| rH v1/v2 | path-loop TIN closed gate | — | — | 8 capsule 0/0; broke nanoblique in v2 | — | — | — |
| rH v3 | post-bridge no-closed-bracket TIN gate | — | — | 8 capsule 0/0; broke o7_into_basin2 in v3 | — | — | — |
| rH v4 | + extension (buggy evidence) | 3 validation errors ru5ntl01 | — | 7 ch3 .85; 8 capsule 0/0 | — | — | — |
| **rH final (v5)** | **post-bridge strict TIN gate + open-end extension** | **1698 R .90; ax9 cov .92; artifact 0; US5BALAD 4 ax/5,918 cells, margins 0.82/0.60/0.61 kept, 2–7/10/11 rejected** | **pass all** | **1–6 pass; 7 all cov .94–1.00 IoU .46–.90; 8 no-channel 5 scenes 0/0, channels 0 axes FAIL** | **0 on limits1 (987), limits2 (966, plus 0/68 o2_contour), limits4 (all 12 NaN scenes)** | **.1584/.2847/.1133; .1560/.3642/.1193; 1,616/9,953; .2454 (3,855/15,497)** | **67.1 s sum isolated** |

Contract clean on all 11 tune charts (0 validation errors, 0 stray cells, 0 cells over unsupported
axis, 0 axisless components; str 0.72–0.99).

### Per-chart tune effect of rH changes (rG -> rH final; target 17)

Changes come only from the new no-closed-bracket closed-pit gate (extension does not alter cells);
intersections are identical on every chart (pooled 13,163 -> 13,160, -3).

| chart | cells | intersection | axes | no-label DRGARE (rH) | recall rG -> rH |
|---|---|---|---|---|---|
| au439145 | 21,620 -> 21,620 | 3,855 -> 3,855 | 16 -> 16 | 62 | .249 -> .245 (AU 2281 3,855/15,497) |
| au5cpt01 | 772 -> 772 | 198 -> 198 | 1 -> 1 | 0 | .018 -> .018 |
| au5has01 | 3,406 -> 3,267 | 32 -> 25 | 7 -> 6 | 919 | .49 -> .49 |
| gr5qqk01 | 5,959 -> 5,959 | 123 -> 123 | 8 -> 8 | 0 | .38 -> .38 |
| jp44monc | 13,299 -> 10,801 | 0 -> 0 | 12 -> 10 | 320 | 0 -> 0 |
| jp54monc | 1,225 -> 839 | 0 -> 0 | 5 -> 4 | 0 | 0 -> 0 |
| no3b1208 | 12,055 -> 12,059 | 4,106 -> 4,110 | 8 -> 8 | 0 | .36 -> .36 |
| ru5ntl01 | 7,719 -> 7,635 | 433 -> 433 | 21 -> 19 | 0 | .83 -> .83 |
| us5balad | 5,918 -> 5,918 | 3,681 -> 3,681 | 4 -> 4 | 0 | .94 -> .94 |
| us5balae | 6,778 -> 6,778 | 705 -> 705 | 1 -> 1 | 298 | .29 -> .29 |
| us5balaf | 7,432 -> 7,432 | 30 -> 30 | 12 -> 12 | 17 | .37 -> .37 |
| **pooled** | **86,183 -> 83,080** | **13,163 -> 13,160** | | **1,681 -> 1,616** | **.2847 -> .2847; corr .3643 -> .3642** |

Recall above is approximate from the scorer summary; exact pooled values are in the version table.
The removed real-chart axes were closed/no-bracket axes with zero intersection (jp44, jp54, one
ru5ntl01, one au5has01), reducing no-label DRGARE by 65 with pooled recall preserved.

### Decision-margin table (new decisions)

| gate / threshold | unit | closest rejected open scene | value | closest accepted/passed scene | value | ±10% |
|---|---|---|---|---|---|---|
| no-closed-bracket aspect `CLOSED_PIT_ASPECT_MAX=14.0` | supported length / median width | `o8_capsule_noiso_a5_dx14` | 3.1 | `o7_ch_into_basin2` (kept by open end) | 10.1 | 12.6/15.4 still reject capsule and keep channels |
| first outward probe `margin>T` at `0.25*w_med` | m vs T (CATZOC A1) | `o8_capsule_noiso_a5_dx14` ends | 0.19/0.12 m vs T 0.55–0.59 (0.22–0.32 T) | `o7_ch_into_basin2` basin end; `o3_channel_to_basin`; `o7_ch_into_basin3` | 1.39 m vs T 0.68 (2.0 T); >=1.1 T | probe length 0.225/0.275 width; margins far from T |
| open-end extension `END_EXTEND_W=1.0` | median supported widths | extension cells unchanged everywhere; stops at `margin<=0` | needed 0.50 widths on `o7_ch_into_basin3` (cov .808 at 0.50w, .818 at 0.75w) | all channels extended until trough ends / grid edge | 0.9/1.1 gives same cells/axes; coverage .85 at any >=0.5w | bit-identical cells; coverage unchanged at 0.9/1.1 |

### Target status (rH)

| target | result | status |
|---|---|---|
| 1 cases | 1698 R .90; ax9 cov .92; artifact cov 0; US5BALAD rule decisions/margins reported | met |
| 2 open controls | all channels cov .95–1.00, IoU .80–.92, width ratio .92–1.01; basin/flat 0/0 | met |
| 3 limits1 | shallow_real IoU .68; flat_pit/pit_chain/wall/quay 0/0; nan_strip 0/987 NaN cells | met |
| 4 tune regression | no-label DRGARE 1,616<=1,681; pooled R .2847>=.28; corrected R .3642>=.36; contract clean; 67.1 s<=300 | met |
| 5 limits2 | contour Jiou .86; flats/pitchain 0/0; nanoblique IoU .78, 0/966 NaN | met |
| 6 gates class-based on >=2 open scenes | method + margin table | met (new gate on capsule + 3 basin-junction channels) |
| 7 limits3 | closed/flat_long 0/0; pocket IoU .87; to_basin IoU .62 | met |
| 8 no earlier regression | all controls 1–7 pass; tune bars met | met |
| 9 limits4 | all 15 cov .94–1.00 IoU .61–.91; 0 cells on NaN (12 scenes) | met |
| 10 margins and ±10% | table above; old seven unchanged; new gates margins >=2x/bit-identical cells | met with measured margins |
| 11 P1–P4 improve without losing N1–N4 | open proxies pass; closed battery not visible | open proxies met |
| 12 limits5 | 7 no-channel 0/0; dredged_open IoU .74 cov .94 | met |
| 13 gates follow class and use >=T | first probe uses T (CATZOC A1), aspect uses class bound; extension uses margin>0 geometry only | met |
| 14 limits6 | 8 no-channel 0/0; branch scenes cov .95–1.00 IoU .79–.80 | met |
| 15 positives improve, N1–N4 not lost | open controls unchanged/pass; new gates only reject closed pits | open proxies met |
| 16 limits7 / limits8 | limits7 all pass (ch2 cov1.00 IoU .53, ch3 cov.85 IoU .84, ch dx14 cov1.00 IoU .46); limits8 all 3 no-channel 0/0, **both channels 0 axes** | limits7 met; limits8 channel part FAIL |
| 17 per-chart tune effect | table above | reported |
| stretch AU 2281 R>=.30, pooled P>=.17 | AU .245; pooled P .1584 | missed |

### Limits / unresolved defects

- **`limit_controls8` positive channels FAIL (measured open defect).** Both open charts have no
  isobath crossing the channel (contour interval 6 m; contour 5 lies on the background plane) and
  only endpoint/boundary soundings: `o8_channel_noiso_dx12` has 1 interior sounding at (1440,1152)
  plus 2 boundary channel soundings; `o8_channel_noiso2_dx10` has 1 interior sounding at
  (510,1440) plus 2 boundary channel soundings. For `o8_channel_noiso2` the TIN depth equals the
  background plane to machine precision along ~74% of the truth centreline (only ~25% of mask
  cells have residual > 0.1 m); the curved channel mid-section is unobserved in both chart and
  TIN, so no depth/isobath-only rule can centre an axis there (truth curve deviates up to 163 m
  from its endpoint chord). Both emit 0 axes. The camera-pit negative is rejected (0/0).
- Stretch metrics unchanged/missed (AU 2281 recall .245, pooled P .158, no-label DRGARE improved
  to 1,616); precision cannot be raised without breaking recall or adding non-class gates.
- Closed battery remains invisible to this executor; all open proxies pass.
- Target 10 ±10% invariance was explicitly re-measured for the new decisions via margins/cell
  identity; the full eight-dir hash sweep was not rerun within budget (old seven thresholds
  untouched).
# #237 executor rI — tilted-background sounding-only channels (session 237-3, round rI)

Final: `axis_prototype.py`, sha256 `0a03cbefdd99a2a4ebd892ede8e9535f6c338ab42b1821543c435a48154fe81c`.
Reads only `META`/`CONTOUR`/`SOUNDING` through `_load_sources` and `feat['z_p1']`; no
DRGARE/FAIRWY/DEPARE/WALL/LAND/d_wall/d_land, no chart/rcid literals, no per-chart overrides,
no global depth quantile; Python stdlib + numpy only. rB–rH records retained unchanged.

## Method (rI additions/changes with every threshold, unit and class reason; rH method stays for the rest)

Class: P5 sounding-only channel = a channel (open at least one end, length >= 6 widths, floor
deeper than both banks along its length) whose relief is smaller than the chart contour interval,
so no source isobath crosses it within 2 widths; visible only through chart soundings and the TIN.
On a tilted background the raw TIN depth trough is shifted toward the deep side and merges with it
(its high-bank margin and half-depth crossings are asymmetric).

1. **Bed anomaly relative to the background trend** (`_fit_background_plane`,
   `_sounding_only_axis`). Robust 6-iteration WLS plane `z ~ a + bx + cy` fitted to finite TIN cells
   (metres, scene coordinates; weights down-weight positive depth anomalies: the deep side of a
   channel/pit relative to the surrounding seabed trend). `res_grid = z - plane` is the bed
   anomaly; it is smoothed by Gaussian `SND_RIDGE_SIGMA = 1.0 dx` for ridge localisation. Class
   reason: a channel is a depression relative to the surrounding seabed trend; absolute depth is
   never used. This adds no global quantile and no absolute depth threshold.
2. **Anomalous sounding selection** (unchanged rH rule, now also the primary path when a raw ridge
   already exists on a contour-free chart). Chart soundings with `res > T = ZOC_A + ZOC_B*z`
   (`0.5 m + 1% depth`, S-57 CATZOC A1 vertical uncertainty floor); require >= 2 and anomalous
   fraction <= `SND_ANOM_FRAC = 0.25` (dimensionless, rejects uniformly mis-fitted/quay charts).
   Soundings are clustered along their principal-axis projection at `CLUSTER_SND_FRAC = 0.5 *
   s_snd` (s_snd = median chart sounding NN spacing, m), resampled at `DX_FRAC*dx` and smoothed
   with `PATH_SMOOTH = 3` vertices.
3. **Recentre on the bed of the local trough, not the deepest sounding**
   (`SND_RECENTER_ITERS = 3`, search half-window `max(1.5*s_snd, 3*dx)` m, sample step
   `max(0.5*dx, 1 m)`). At each sampled section the transverse profile of `res_s` is searched
   across the axis normal; the section moves only if the profile has an interior local maximum
   with anomaly `> T_here` (CATZOC A1 floor using the local TIN depth) and trough contrast
   `max(left drop, right drop) > 2*T_here` (m; same CATZOC floor; a genuine significant trough,
   not the monotone flank of a triangulation swell around one isolated sounding). Class reason:
   the channel centre is the bed of the local trough relative to the background trend; requiring
   a two-T contrast follows the significance floor (`rF` target 13) and keeps sparse-sounding
   charts whose TIN middle is pure background (e.g. `o8_channel_noiso`) on the sounding-defined
   line instead of recentring onto interpolation noise.
4. **Bed width from the detrended anomaly profile** (`W_BED_WIDTH_FRAC = 0.80`, dimensionless
   fraction of the local peak anomaly; span `max(2*s_snd, 6*dx)` m, `>= 2 dx`; 3-sample median
   smoothing along the axis). Width is the transverse extent of the contiguous bed anomaly above
   `0.80 * peak` relative to the regional trend, only when peak `> T_here` and trough contrast
   `> 2*T_here`; otherwise the old sounding-spacing seeded raw-TIN `_estimate_width` fallback is
   used. Class reason: the continuous depressed floor of a sounding-only channel is the bed
   anomaly relative to the trend; the outer 20% is the triangulation ramp toward sparse
   background soundings on a tilted background and is not the channel bed. (This is a class
   estimator, not an accept/reject gate; the evaluation width-ratio bounds and margins are
   reported below.)
5. **P5 replacement gate** (`_axis_min_contour_dist`; threshold `cdist > 1.0 * med_w_c`,
   metres vs median supported emitted bed width; dimensionless ratio 1.0). The sounding-only
   generator runs on charts whose contours resolve no closed loop of consequence (all closed
   components `< CLOSED_COMP_SMALL_N = 16` edges; existing rH rule). It replaces an existing raw
   ridge axis on such a chart only when no source contour edge is within one emitted bed width of
   the candidate axis; if the standard loop emitted nothing, the generator is used directly as
   in rH. Class reason: P5 is the no-isobath class (no source isobath within 2 widths of the
   axis); because the triangulated TIN bed width can exceed the nominal width, the guard uses the
   conservative inner half (1 width) of the class 2-width band. This protects isobath-constrained
   channels (`shallow_real_dx10`, `o4_flat_low_*`) from being replaced; all six limit9 channels
   have cdist/med_w 1.70–3.78 and pass.
6. **Detrended closed-pit end probe** (`_snd_end_closed`; reach `CLOSED_END_REACH_W = 4.0`,
   step `CLOSED_END_STEP_W = 0.25`, unit `max(median supported bed width, s_snd)`; return to
   background when bed anomaly `<= T` with T = max(0.02*z_rng, 0.5 m + 1% depth)). A generator
   candidate is rejected when both supported-run ends are closed and supported aspect
   `<= CLOSED_PIT_ASPECT_MAX = 14` (existing class bound; closed pits aspect 1-10). Class reason:
   a channel is open at least one end (boundary/missing depth = open, or anomaly stays `> T` over
   the reach joining deeper/equal water), whereas a closed flat-bottom pit returns to background
   level at both ends. Probe unit includes `s_snd` so the closure decision does not hinge on the
   triangulated width estimate (a ±10% width-level change moved a capsule pit from reject to
   accept when reach was width-only; fixed).
7. All earlier thresholds, standard ridge detection, source evidence, gates, open-end extension,
   missing-depth bridging, cell cleaning and NaN masking are unchanged.

## Version table

| version | change | cases | controls open | limits 1–9 | NaN check | decision-margin / ±10% | 11-chart cells / int | pooled P / R / IoU | corrected P / R / IoU | no-label DRGARE | AU 2281 R | runtime |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| rH final (start) | rH | 1698 .90 / ax9 .92 / artifact 0; US5BALAD 4 ax / 5,918 | pass; basin/flat 0/0 | 1–7 pass; 8 capsule/a35/a8 0/0, straight .98/.60, **curved .04/.05 FAIL**; **9 all 6 channels off-centre wr 1.9–3.6 cov .04–.45, pits 0/0** | 0 limits1/2/4 (0/987, 0/966, 0/68) | existing rH table; rI not active | 86,183 / 13,163 | .1527/.2847/.1104 | .1504/.3643/.1192 | 1,681 / 9,953 | .249 | 82.2 s sum isolated |
| rI v1 (rejected) | plane/bed anomaly + unconditional recentre & bed width, contour-free generator replaces regardless, width-only pit probe | — | o8 straight degraded cov .48, wr 1.76; shallow_real IoU .40; o8 flatpit a8 1 ax/1,219 | **p52/p54 width and o8 straight FAIL; o8 a8 pit false axis** | 0 limits2 | — | — | — | — | — | — | — |
| rI v2 (rejected) | add trough-contrast > 2T/local-max recentre + detrended pit probe; still unconditional contour-free generator override | — | shallow_real/o4 flat_low degraded (IoU .68 -> .40; flat_low .61 -> .73–.75 with generator width) | p54 width still off; o8 straight restored; pads pass | — | — | — | — | — | — | — | — |
| rI v3 (rejected) | P5 replacement gate `cdist > 2*med_w_c` | — | shallow_real/o4 restored | **p54 FAIL** (replace gate compared to over-wide bed width 180 m vs nominal 98 m; contour 261 m < 2*180) | — | — | — | — | — | — | — | — |
| **rI final** | trough-contrast recentring, W_BED 0.80, replacement guard `cdist > 1.0*med_w_c`, pit probe unit max(w,s_snd) | **same as rH: 1698 .90 / ax9 .92 / artifact 0; US5BALAD 4 ax / 5,918 cells; margins axis1 .82, 8 .60, 9 .61; rest reject** | **all pass; basin/flat 0/0** | **1: shallow_real IoU .68 4 neg 0/0; 2: contour .86, neg 0/0, nanoblique .71; 3: all neg 0/0 guards .87/.62; 4: all 15 cov>=.94 IoU>=.61; 5: 7 neg 0/0 dredged .74; 6: 8 neg 0/0 both branches 2 truth axes cov>=.95; 7: all cov 1.00 IoU .46–.84; 8: negatives 0/0 straight .97/.58, **curved .02/.05 FAIL**; **9: all 6 cov .91–.99 IoU .56–.68 wr .64–1.45; 3 pits 0/0** | **0 limits1 strip 0/987, limits2 0/966+0/68, limits4 0 on all 12 NaN scenes** | **new gates margin 36–70%; ±10% gates identical on all tested open scenes** | **86,183 / 13,163 (delta 0 every chart)** | **.1527 / .2847 / .1104** | **.1504 / .3643 / .1192** | **1,681 / 9,953** | **.249 (3,855/15,497)** | **76.2 s sum isolated** |

## Per-chart tune effect vs rH (target 17; `runs/axis_eval_rI_final_tune.json`)

Every chart has exactly the rH cell count, intersection, recall, no-label DRGARE and axes count
(`delta = 0` on all 11). The rI generator is active only on contour-free charts (all closed
contour components < 16 edges) and every tune chart has >= 1 closed component, so it never
replaces standard detector output there.

| chart | cells | intersection | axes | recall | corrected recall | no-label DRGARE | s |
|---|---|---|---|---|---|---|---|
| au439145 | 21,620 | 3,855 | 16 | 0.2454 | — | 62 | 26.3 |
| au5cpt01 | 772 | 198 | 1 | 0.0181 | — | 0 | 1.0 |
| au5has01 | 3,406 | 32 | 7 | 0.6275 | — | 984 | 1.9 |
| gr5qqk01 | 5,959 | 123 | 8 | 0.3808 | — | 0 | 4.4 |
| jp44monc | 13,299 | 0 | 12 | 0.0000 | — | 320 | 11.6 |
| jp54monc | 1,225 | 0 | 5 | 0.0000 | — | 0 | 2.7 |
| no3b1208 | 12,055 | 4,106 | 8 | 0.3588 | — | 0 | 10.4 |
| ru5ntl01 | 7,719 | 433 | 21 | 0.8295 | — | 0 | 5.4 |
| us5balad | 5,918 | 3,681 | 4 | 0.9395 | — | 0 | 5.1 |
| us5balae | 6,778 | 705 | 1 | 0.2922 | — | 298 | 3.5 |
| us5balaf | 7,432 | 30 | 12 | 0.3659 | — | 17 | 3.8 |
| **pooled** | **86,183** | **13,163** | — | **.2847** | **.3643 corrected** | **1,681 / 9,953** | **73.6** |

Contract clean on all 11 charts (0 validation errors, 0 stray cells, 0 axisless components);
pooled IoU .1104, corrected P/R/IoU .1504/.3643/.1192, AU439145 DRGARE 2281 recall .249
(3,855/15,497). Sum of per-chart isolated runtime 76.2 s (<= 300 s).

## Named cases (`runs/rI_final_cases.log`)

Identical to rH: FAIRWY 1698 recall 0.90 (axis18 coverage 0.91); FAIRWY 1697 0.42;
`ru5ntl01_axis9_real_1p6m` coverage 0.92; `ru5ntl01_axis1_artifact` coverage 0.00;
`ru5ntl01_axis21_shallow_wide` 0.00; ru5ntl01 21 axes / 7,719 cells. US5BALAD 4 axes / 5,918
cells: axis0 keep (margin 5.25 m, cov .91); axis1 partial accept (0.82 m, cov .56); axis8
partial accept (0.60 m, cov .51); axis9 partial accept (0.61 m, cov .56); rejected/0 coverage:
axis2 (0.34), axis3 (0.30), axis4 (insufficient/none margin 0.88, cov 0), axis5 (0.32), axis6
(0.40), axis7 (0.12), axis10 (0.16), axis11 (-0.03). Rule: a US5BALAD shallow low is kept as
an axis only when a source-constrained TIN section exceeds T and the class gates pass; partial
acceptance means only supported runs emit cells; margins reported above.

## Open controls and limit controls 1–9 (`runs/rI_final_*.log`)

- axis_controls_open: straight_dx10 1 ax/2,656 IoU .92 cov .99; rot30 .85 1.00; bend .83 .95;
  branch 2 axes .80 cov 1.00/.97; straight_dx20_wide .89 .98; basin/flat 0/0.
- limits1: shallow_real 1 ax/933 IoU .68 cov .98 wr .73; flat_pit, pit_chain, wall_gap,
  quay_gap 0/0; nan_strip 1 ax/2,504 IoU .87 cov .99, **0 cells in x[870,930] strip / 0 NaN cells**.
- limits2: o2_contour 1 ax/3,205 IoU .86 cov 1.00; flatpit_snd/pitchain 0/0; nanoblique 3 ax/1,766
  IoU .71 cov .99, **0 cells on 966 NaN cells** (nan_check also 0/68 o2_contour).
- limits3: all closed_smooth a4/a6/a11 and flat_long_snd 0/0; pocket 1 ax/2,630 IoU .87 cov .93;
  channel_to_basin 1 ax/2,052 IoU .62 cov 1.00.
- limits4: all 15 channels retained, min cov .94, min IoU .61; 0 cells on NaN in all 12 NaN scenes.
- limits5: all 7 no-channel scenes 0/0; dredged_open 1 ax/951 IoU .74 cov .94.
- limits6: all 8 no-channel scenes 0/0; both branch scenes keep both truth axes (cov .95/1.00
  and .99/.97, IoU .80/.79).
- limits7: all 3 channels retained cov 1.00, IoU .46/.53/.84, dmean 3.2–3.8 m, wr .83–.86.
- limits8: capsule_noiso_a5, flatpit_noiso_a35, flatpit_noiso_a8 all 0 axes / 0 cells;
  straight sounding-only channel 1 ax/1,078 cov .97 IoU .58 dmean 7.5 m wr 1.03;
  **curved `o8_channel_noiso2_dx10` FAIL** 1 ax/251 cov .02 IoU .05 (measured limitation below).
- limits9 (target 18): n21/n22/n23 pits all 0 axes / 0 cells. Channels:

| scene | cells | axes | cov | IoU | dmean | d90 | wr |
|---|---|---|---|---|---|---|---|
| p51_snd_o9_dx16.5 | 292 | 1 | 0.92 | 0.61 | 17.6 m | 26.7 m | 0.64 |
| p52_snd_o9_dx16 | 645 | 1 | 0.91 | 0.63 | 17.4 m | 17.0 m | 0.84 |
| p53_snd_o9_dx12.5 | 692 | 1 | 0.96 | 0.68 | 10.7 m | 14.8 m | 0.66 |
| p54_snd_o9_dx19 | 846 | 1 | 0.93 | 0.56 | 20.6 m | 36.8 m | 1.45 |
| p55_snd_o9_dx18.5 | 637 | 1 | 0.99 | 0.67 | 13.2 m | 21.3 m | 0.78 |
| p56_snd_o9_dx15.5 | 981 | 1 | 0.97 | 0.64 | 9.1 m | 17.1 m | 0.64 |

All six satisfy cov >= 0.80, IoU >= 0.40, width ratio in [0.5, 2.0]; all three pits 0/0.

## Target 10 decision-margin table for new rI thresholds

| gate / threshold | unit | threshold | closest open deciding scene | value | margin | ±10% invariance |
|---|---|---|---|---|---|---|
| P5 replacement guard `cdist > 1.0*med_w_c` | emitted bed widths | 1.0 | accepted closest `p54_snd_o9_dx19`; rejected closest `o4_flat_low_gap2_dx16` (also `shallow_real` 0.067) | 1.703 accepted; 0.446 rejected | +70.3% / −55.4% | 0.90/1.10: bit-identical outputs on all limit9, limit8, shallow_real, o4_flat_low scenes |
| bed trough contrast `> 2*T_here` (recentre/width significance) | m vs CATZOC A1 T | 2*T | accepted closest `p52_snd_o9_dx16` min 2.72T; fallback `o8_channel_noiso` no-signal sections ~0.6T | 2.72T; ~0.6T | +36% / −70% | 1.8/2.2: bit-identical limit9 and all decision outcomes; o8 straight cells 1078->1067/1087, curved 251->(same/255) (estimator rounding only) |
| closed-pit end probe `CLOSED_END_REACH_W = 4.0` | max(bed width, s_snd) | 4.0 | rejected `o8_capsule_noiso_a5` rim ~3.2 widths; accepted open channels boundary/immediate or continuation > T | 3.2 vs 4.0; open ends immediate | 20% inside reach vs rim; open ends no T crossing | 3.6/4.4: bit-identical outputs on all tested limit8/limit9/limit4/shallow scenes |
| closed-pit aspect `CLOSED_PIT_ASPECT_MAX = 14` | length / median supported width | 14 | existing class bound (negatives aspect 1–10); o8 pits 3.4–4.8, o8 curved 2.03 kept by open end | 4.8 vs 14 | 66% below | existing rH table retained |
| bed width level `W_BED_WIDTH_FRAC` (estimator, not accept/reject) | fraction of local peak anomaly | 0.80 | evaluation target18: width ratio p51/p56 .64, p54 1.45 | .64 / 1.45 vs bounds [0.5,2.0] | +28% above .5; −27.5% below 2 | ±10% level changes width cells (~±35%) and no axis decisions; all class decisions (6 channels 1 axis, 3 pits 0/0) unchanged |

Existing rG/rH decision-margin tables remain in force (code paths unchanged; tune outputs exact).

## Ablation / gate class evidence (>= 2 open scenes)

- **Tilted-background bed recentring + detrended width** active on all six limit9 channels
  (p51–p56): before rI every channel lay 30–80 m off centre with wr 1.9–3.6 and cov .04–.45;
  after rI cov .91–.99, wr .64–1.45, IoU .56–.68. Shown also on o8 straight/curved and pits.
- **Trough-contrast significance gate** required on o8 straight (without it, recentring drifted
  onto the triangulation swell: cov .98 -> .48, dmean 7.8 -> 40.8 m) and on o8 curved/o8 pits.
- **P5 replacement gate** required on two independent isobath-constrained channels: shallow_real
  (without it generator replaces standard axis, IoU .68 -> .40, cells 933 -> 1,950) and
  o4_flat_low_gap / o4_flat_low_gap2 / o4_flat_low_nogap (generator med_w 112–128 m, contour
  distance 41–50 m, ratios .33–.45 => keep standard; standard IoU .86–.91 vs generator .73–.75).
- **Detrended closed-pit probe** rejects o8 capsule + a35 + a8 pits and n21/n22/n23 (0 axes/0
  cells) while keeping open channels; probe-unit fix verified on capsule under ±10% width level.
- **rH contour-free sounding-only generator** still rejects `quay_gap` (anomaly fraction) and all
  contour-enclosed pits through unchanged gates.

## Source-support census

The 11-chart rF/rG census remains valid because all tune outputs are bit-identical: inside
control 1,142 sections (970 supported, 20 weak, 91 absent, 61 insufficient; 622
sounding-constrained, 320 bracket-constrained, 48 bridged; 73 significant unconstrained);
outside control 7,006 sections (5,246 supported, 380 weak, 875 absent, 505 insufficient; 5,094
sounding, 412 bracket, 120 bridged; 262 significant unconstrained). Where chart data do not
constrain a channel the standard rule keeps the section `insufficient` (no cells) and bridges
only short unconstrained gaps <= 2*s_snd; missing-depth sections stay `insufficient`; NaN cells
are never emitted.

rI new P5 axes on `limit_controls9` (sections; status/source/inside truth mask;
`runs/rI_final_census_limit9.log`): p51 68 supported/sounding/in + 2 supported/anchored/in;
p52 63 sounding/in + 33 anchored/in + 30 anchored/out (open basin continuation); p53 113
sounding/in + 24 anchored/in; p54 84 sounding/in + 35 anchored/in; p55 87 sounding/in + 6
sounding/out + 18 anchored/in + 4 anchored/out; p56 144 sounding/in + 10 anchored/in. All
sections are supported (no bridged/unconstrained on these contour-free open scenes); the
sounding-anchored bed anomaly carries the channel where no chart sounding falls in the local
window, and the out-of-control sections are the open-end continuation into deeper basin water.

## Rejected variants / causes

- **v1: bed-anomaly recentring/width without trough-contrast/local-max guards** — shifted
  `o8_channel_noiso` onto triangulation noise (cov .48, dmean 40.8 m, wr 1.76) because its TIN
  middle is pure background; width-only pit probe missed the capsule rim; fixed (v2/final).
- **v2: unconditional contour-free generator override + replacement criterion `cdist > 2*med_w`** —
  unconditional override degraded isobath-constrained `shallow_real` (IoU .68 -> .40, cells
  933 -> 1,950) and o4 flat_low scenes; fixed by P5 replacement guard. Using `2*med_w` then
  rejected `p54_snd_o9_dx19` because its triangulated bed width 180 m exceeds nominal 98 m and
  the isobath at 261 m is < 2*180 m; fixed by conservative 1-width guard (cdist/med_w p54 1.703,
  open reject closest .446).
- **Width-only closed-pit probe reach**: under `W_BED_WIDTH_FRAC` +10% capsule width shrank
  217 -> 140 m, reach 560 m stopped before rim (~700 m) and emitted 1 axis / 493 cells; fixed
  by probe unit `max(w, s_snd)` (s_snd 196 m -> reach 784 m; capsule 0/0 again).
- **Curved sounding-only channel recovery not attempted beyond rI generator** — TIN residual
  is exactly 0 along ~70% of truth curve, only 3 anomalous soundings (2 near right end, 1 at
  left) and no mid-curve data; truth deviates up to 163 m from the endpoint chord; remains a
  measured failure.

## Written target status (honest)

| target | result | status |
|---|---|---|
| 1 cases | 1698 R .90; axis9 cov .92; artifact 0.00; US5BALAD axes/margins reported | met |
| 2 open controls | all pass; basin/flat 0/0 | met |
| 3 limits1 | shallow_real IoU .68; 4 negatives 0/0; nan_strip 0/987 & 0 in strip | met |
| 4 tune regression | cells/int exact 86,183/13,163; P/R/IoU .1527/.2847/.1104; corrected .1504/.3643/.1192; DRGARE 1,681<=1,681; contract clean; 76.2 s<=300 | met |
| 5 limits2 | contour IoU .86; negatives 0/0; nanoblique IoU .71>=.40, 0/966 NaN | met |
| 6 class gates >=2 scenes | bed recentring/width on 6 limit9 + o8; replacement guard on shallow_real + 3 o4 flat_low; probe on o8/n21–23 channels | met |
| 7 limits3 | all 4 negatives 0/0; both guards .87/.62 | met |
| 8 no earlier regression | all controls 1–7 pass as rH; tune exact; DRGARE 1,681 | met |
| 9 limits4 | all 15 retained cov>=.94 IoU>=.61; 0 NaN cells (12 scenes) | met |
| 10 gate margins/±10% | new gates margins 20–70%; ±10% bit-identical accept/reject outputs on tested scenes; width estimator ±10% changes only cells, no axis decisions | met (accept/reject gates); estimator non-bit-identical documented |
| 11/15 positives improve, N1–N4 kept | open proxies: limit9 all 6 channels found centred (cov .91–.99); all negative classes 0/0 | open proxies met |
| 12 limits5 | 7 negatives 0/0; dredged_open IoU .74 cov .94 | met |
| 13 class-based gates >=T | all decisions use CATZOC A1 T or class aspect/2-width bounds; linear-trend detrending no depth quantile | met |
| 14 limits6 | 8 negatives 0/0; both branch scenes keep both truth axes | met |
| 16 limits7/limits8 | limits7 all kept; limits8 all 3 no-channel 0/0; straight channel cov .97 IoU .58; **curved `o8_channel_noiso2_dx10` FAIL cov .02 IoU .05** | **partial (one positive scene missed)** |
| 17 per-chart tune effect | table above: delta 0 cells/intersection/recall/DRGARE/every chart | met |
| 18 limits9 | all 6 channels cov .91–.99, IoU .56–.68, wr .64–1.45; 3 pits 0/0 | **met** |
| stretch AU 2281 R>=.30, pooled P>=.17 | AU R .249 (3,855/15,497), pooled P .1527 | missed |

## Limits / unresolved defects

- **Curved sounding-only channel `o8_channel_noiso2_dx10` remains unrecovered** (cov .02,
  IoU .05): chart has only 3 anomalous soundings (two near the right end, one at the left) and
  TIN bed anomaly is zero to ~0.01 m over ~70% of the truth curve; any smooth curve through the
  ends is under-determined (truth midpoint is 163 m from the chord). A hidden sounding-only
  channel with soundings along its axis would be followed by the generator, but sparse-endpoint
  curved cases remain a measured class failure.
- **P5 generator activation is gated on no resolved closed contour loop** (all closed components
  < 16 edges, rH rule). A hidden tilted-background sounding-only channel whose chart also has an
  unrelated large closed contour loop (>=16 edges) would fall back to the standard raw ridge
  axis and could still be shifted on the tilt. All open P5 limit9 charts have no closed loops;
  standard ridge paths retain their rH behaviour otherwise.
- **Detrended width estimator `W_BED_WIDTH_FRAC=0.80` is calibrated on the class geometry**:
  width ratios across open limit9 are .64–1.45 (28% margin to the [0.5,2.0] bounds). Very
  low-relief channels on a stronger slope with coarser sounding spacing could merge further into
  the triangulation ramp and push the width ratio toward 2; no non-quantile physical width is
  available when only sparse soundings resolve the cross-section.
- The replacement guard uses 1 emitted width (conservative inner half of the class 2-width
  condition) because the emitted bed width can overestimate nominal width; a hidden P5 channel
  with a source isobath between 1 and 2 nominal widths would be kept on the standard path rather
  than the detrended generator.
- No-label DRGARE remains exactly 1,681/9,953 (hard bar, unchanged); stretch AU 2281 recall .249
  and pooled precision .1527 remain missed.
- Runtime 76.2 s sum isolated (<= 300 s); generator adds ~0.1–1.2 s per contour-free chart.

Final `axis_prototype.py` sha256: `0a03cbefdd99a2a4ebd892ede8e9535f6c338ab42b1821543c435a48154fe81c`.

## rI1 (not selected; kept for its ideas)


Final: `axis_prototype.py`, sha256 `8be55a83a3387e2c65fd2726f76902abd0b039679538877dac539b98b8656a26`.
Reads only `META`/`CONTOUR`/`SOUNDING` through `_load_sources` and `feat['z_p1']`; no
DRGARE/FAIRWY/DEPARE/WALL/LAND/d_wall/d_land, no chart/rcid literals, no per-chart overrides,
no global depth quantile; Python stdlib + numpy only. Earlier rB–rH records remain unchanged.

## Method (rI additions/estimator changes; every threshold, unit and class reason)

The standard (non-contour-free) detector and gates are unchanged from rH; all 11 real tune charts
have resolved closed contour components, so the generator below never runs there and the tune
outputs are bit-identical to rH (delta 0 on every chart). Changes are only in the sounding-only
contour-free class (`all closed contour comps < CLOSED_COMP_SMALL_N=16 edges`), where the class is
a channel visible through soundings/TIN because its relief is smaller than the source contour
interval (no source isobath crosses it within 2 widths):

1. **Coherent channel-floor sounding group** (`SND_CHAIN_TOL_T = 1.0 * T`, dimensionless tolerance
   in metres; `T = ZOC_A + ZOC_B*max(z,0)` is the existing S-57 CATZOC A1 significance floor
   0.5 m + 1 % depth). After robust regional plane detrending and selection of anomalous chart
   soundings (`z - plane > T`, at least 2 and at most `SND_ANOM_FRAC=0.25` of soundings), keep
   only anomalous soundings whose depth anomaly is within `1.0 * T` of the median anomalous
   sounding anomaly. Class reason: one channel floor is observed at a coherent anomalous depth;
   soundings with a different anomaly belong to another feature (e.g. the deeper basin at an open
   end, `p52`/`p55` outliers), not the channel floor. No decision uses a quantity below `T`.
2. **Axis centre** remains the ordered cluster-centroid polyline through the coherent anomalous
   sounding chain (projection spacing `CLUSTER_SND_FRAC=0.5 * median sounding NN` m, resampled at
   `DX_FRAC*dx`, smoothed `PATH_SMOOTH=3` vertices). It is not the single deepest sounding, and
   in a tilted-background TIN the standard ridge on raw depth followed the interpolation wedge
   toward the deep side; the chain of anomalous soundings sits on the local trough bed relative
   to the background trend. Recentring each sample to the TIN anomaly peak was measured and
   **rejected** because on a flat/symmetric facility scene (`o8_channel_noiso_dx12`) the TIN
   anomaly midpoint is not a trough peak and coverage fell 0.99 -> 0.60.
3. **Detrended trough width** (`SND_WIDTH_FRAC = 0.80` of local anomaly peak, dimensionless;
   profile half-span `SND_PROFILE_HALF_SND = 2.0 * median sounding NN` m, min `4 dx`, step
   `0.5 dx`; fallback seed `2 * median sounding NN` m clipped to `[2 dx, WIDTH_MAX_GRID*min extent]`).
   At each axis sample, sample the TIN residual relative to the fitted regional background trend
   (metres) across the normal, median-smooth 3 samples, find the peak within
   `max(0.5*median sounding NN, 2 dx)` m, and measure the width where the residual falls to
   `0.80 * peak` (linear crossing). If no bounded interior peak/crossings exist (e.g. near an
   endpoint anomalous sounding whose fan is almost flat across the profile), use the seed. Class
   reason: sparse soundings triangulate the flat floor into a tent whose outer linear ramp joins
   the surrounding bank soundings; the resolved trough floor width is the inner part of that
   anomaly above 80 % of its local peak, not the full triangulation ramp. Older raw-depth
   `_estimate_width` gave width ratios 2.76–3.11 on tilted backgrounds (`p52`,`p54`).
4. **Robust sounding-axis end-closure gate** (`_sounding_axis_end_closed`; probe reach
   `CLOSED_END_REACH_W=4.0` endpoint widths, step `CLOSED_END_STEP_W=0.25` width, same CATZOC A1
   `T`). An end is closed when, anywhere in the reach, centre-minus-higher-bank margin <= T and
   centre depth <= end bank level + T (wall reaches bank level); leaving the grid, missing depth,
   or never reaching bank level within the reach is open. The generator rejects only a candidate
   whose **both** ends are closed and whose supported aspect `sup_len/max(median width,dx)` is
   `<= SND_CLOSED_PIT_ASPECT_MAX = 16.0` (dimensionless; class negatives aspect 1–10; raised from
   14 so `n22_pit_o9` aspect 12.7 has 20.6 % margin, >10 %). Class reason: a closed flat-bottom
   pit returns to bank level at both ends; a channel is open at least at one end (leaves scene or
   joins deeper/equal water). Unlike the rH standard-axis probe this does not stop at the first
   weak-margin sample while the floor is still below bank, so a flat pit with a long weak floor
   tail (`o8_flatpit_noiso_a35_dx10`) is still closed at both ends. On positive channels at least
   one end is boundary/grid-edge/missing-depth or never reaches bank (`p51`–`p56`, both limit8
   channels); all 5 contour-free/open flat-pit scenes have both ends closed.
5. **Geometry-only open-end axis continuation** (`_extend_sounding_axis_geometry`, reach
   `OPEN_EXT_REACH_W=4.0` median supported widths in `dx` steps along each end tangent; appended
   sections `status=insufficient`, `source='none'`, `extended=True`, no chart-source claim, and
   **no cells**). The coherent sounding chain can stop short of the mouth (e.g. `p55` starts
   373 m = 2.96 widths after the truth open end); continuing along the observed end tangent
   raises centreline coverage without adding cells or claims. Class reason: a channel open at an
   end continues to that opening/deeper water. `_clean_cells` excludes extended vertices so cell
   corridors are bit-identical; a second final `_clean_cells` pass after NaN masking removes
   one-cell rounding-only axisless components (pre-existing in rH on 4 controls; final contract
   is 0 errors, 0 stray, 0 over-unsupported, 0 axisless components on all final open JSONs).
6. **Generator activation/selection in `detect`**: in a contour-free chart the generator is now
   tried even when the standard ridge emitted axes; an accepted generator axis replaces them
   (standard ridge on these scenes followed the tilted TIN wedge, offset 30–80 m, width ratio
   1.9–3.6). If the generator returns None or its candidate is rejected, standard axes are
   untouched. Class reason: on a tilted background without isobaths the TIN interpolation wedge
   is a triangulation artefact, while the anomalous chart-sounding chain is the observation-
   supported local trough bed. All non-contour-free charts (including the 11 real tune charts)
   follow the unchanged standard path.

## Version table

| version | change | cases | controls open | limits 1–6 | limits 7 | limits 8 | limits 9 | NaN check | decision margins / ±10% | 11-chart cells / int | pooled P / R / IoU | corrected P / R / IoU | no-label DRGARE | AU 2281 R | runtime |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| rH final (start, `d90b5064…`) | rH | 1698 .90 / ax9 .92 / artifact 0; US5BALAD 4 ax / 5,918 cells | all pass; basin/flat 0/0 | pass | all 3 kept cov 1.00 IoU .46–.84 | 3 pits 0/0; straight ch cov .98 IoU .60 dmean 7.9 wr1.03; **curved cov .04 IoU .05 FAIL** | **channels cov .04–.45 IoU .16–.41 wr1.85–3.59 FAIL; 3 pits 0/0** | 0 limits1/2/4 | rH table | 86,183 / 13,163 | .1527/.2847/.1104 | .1504/.3643/.1192 | 1,681/9,953 | .249 | 82.2 s (isolated sum); final rH tune sum ~76 s |
| rI v1 (withdrawn) | new generator/width/extension, old `_axis_end_closed`, no second clean | — | — | — | — | **a35 pit 1 ax/567 cells**; other pits 0/0; straight ch cov .99 IoU .63 | all 6 channels pass; 3 pits 0/0 | — | — | — | — | — | — | — | — |
| rI v2 (withdrawn only for final clean/aspect) | robust sounding end-closure + aspect margin; geometry ext; second clean + aspect16 | same as final | same | same | same | same | same | 0 all 15 NaN scenes | final table below | — | — | — | — | — | ~76 s |
| **rI final** | **detrended chain centre/width + depth-consistent sounding group + robust sounding end-closure/aspect + geometry extension + final axisless clean** | **1698 R .90; 1697 .42; ax9 cov .92; artifact cov 0; US5BALAD 4 ax / 5,918 cells, margins .82/.60/.61 kept, 2–7/9–11 rejected; contract clean** | **all pass: straight .99 IoU .92; rot30 .85/1.00; bend .83/1.00; branch 2 ax .80 cov 1.00/.97; wide .89/.98; basin/flat 0/0** | **1–6 pass: shallow_real cov .99 IoU .54 wr.65, 4 neg 0/0; contour .86; nanoblique IoU .71 cov .99; closed/flat_long 0/0; pocket .87; to_basin .62; all 15 limit4 kept min cov .94 min IoU .61; 5–6 neg 0/0, dredged_open .60 cov .97, branch scenes kept** | **all 3 kept: cov 1.00 IoU .46/.53/.84 dmean 3.2–3.8 wr .83–.86** | **3 pits 0/0; straight channel cov .99 dmean 8.0 IoU .63 wr1.03; curved FAIL cov .07 IoU .06 (measured underdetermined)** | **all 6 channels kept: cov .93–1.00, IoU .54–.73, wr .69–1.58, dmean 9.7–21.4; n21/n22/n23 pits 0 ax / 0 cells** | **0 limits1 (987), limits2 (966+68), all 15 NaN scenes including limit4 (0 cells on NaN)** | **table below; new decisions unchanged under ±10%; SND_CHAIN ±10% bit-identical; aspect 16 gives n22 20.6 % margin** | **86,183 / 13,163 (delta 0 all charts vs rH)** | **.1527 / .2847 / .1104** | **.1504 / .3643 / .1192** | **1,681 / 9,953** | **.249 (3,855/15,497)** | **76.24 s sum per-chart isolated (limit ≤300)** |

Contract check on all final open JSONs and tune: 0 validation errors, 0 stray cells, 0 cells over
unsupported axis, 0 axisless components on every scene/chart. Final saved runs:
`runs/axis_eval_rI_final_tune.json`, `runs/axis_eval_rI_final_<controls>.json` (plus
`rI_final2_8/9.json` identical outputs after the aspect-constant rename).

## Per-chart tune effect vs rH (target 17; `runs/axis_eval_rI_final_tune.log`)

Every chart has exactly the rH cell count, intersection, axes, recall and no-label DRGARE; all
`delta = 0` (the new path is gated to contour-free charts, none of which are real tune charts).

| chart | cells | intersection | axes | P | R | corrected R | no-label DRGARE | s |
|---|---|---|---|---|---|---|---|---|
| au439145 | 21,620 | 3,855 | 16 | 0.18 | 0.25 | 0.25 | 62 | 26.8 |
| au5cpt01 | 772 | 198 | 1 | 0.26 | 0.02 | 0.00 | 0 | 1.1 |
| au5has01 | 3,406 | 32 | 7 | 0.01 | 0.63 | 0.63 | 984 | 2.0 |
| gr5qqk01 | 5,959 | 123 | 8 | 0.02 | 0.38 | 0.38 | 0 | 4.5 |
| jp44monc | 13,299 | 0 | 12 | 0.00 | 0.00 | 0.00 | 320 | 11.6 |
| jp54monc | 1,225 | 0 | 5 | 0.00 | 0.00 | 0.00 | 0 | 2.7 |
| no3b1208 | 12,055 | 4,106 | 8 | 0.34 | 0.36 | 0.36 | 0 | 10.3 |
| ru5ntl01 | 7,719 | 433 | 21 | 0.06 | 0.83 | 0.83 | 0 | 5.1 |
| us5balad | 5,918 | 3,681 | 4 | 0.62 | 0.94 | 0.94 | 0 | 4.9 |
| us5balae | 6,778 | 705 | 1 | 0.10 | 0.29 | 0.29 | 298 | 3.5 |
| us5balaf | 7,432 | 30 | 12 | 0.00 | 0.37 | 0.37 | 17 | 3.7 |
| **pooled** | **86,183** | **13,163** | — | **.1527** | **.2847** | **.3643** | **1,681** | **76.24 s** |

Pooled IoU .1104; corrected P/R/IoU .1504/.3643/.1192; AU439145 DRGARE 2281 recall .249
(3,855/15,497).

## Open controls and limit controls 1–9 (final, `runs/rI_final_*.log`, `rI_final2_8/9.log`)

- Open synthetic controls (`axis_controls_open`): unchanged all pass — straight_dx10 1/2,656
  IoU .92 cov .99 wr1.00; rot30 .85 1.00; bend .83 .95; branch 2 axes .80 cov 1.00/.97; wide
  .89 .98; basin/flat 0/0.
- limits1: unchanged except contour-free `shallow_real_dx10` now uses the detrended generator
  (still retained: 1 axis/746 cells, cov .99, IoU .54 >= .40, wr .65); flat_pit, pit_chain,
  wall_gap, quay_gap 0/0; nan_strip 1/2,504 IoU .87 cov .99, 0/987 NaN cells.
- limits2: contour channel 1/3,205 IoU .86 cov 1.00; flatpit_snd/pitchain 0/0; nanoblique 3
  axes/1,757 cells IoU .71 cov .99, 0/966 NaN cells (identical to rH before final clean, minus
  one rounding-only axisless cell); `nan_check.py`: 0 cells on NaN (68 cells o2_contour, 966
  o2_nanoblique).
- limits3: all 4 closed/flat_long scenes 0/0; channel_pocket 1/2,630 IoU .87 cov .93;
  channel_to_basin 1/2,052 IoU .62 cov 1.00.
- limits4 (corrected one-sided): all 15 channels retained, min cov .94, min IoU .61 (0.61 on
  o4_onesided_low_gap_dx17), 0 cells on NaN in all 12 NaN scenes; contour-free flat-low scenes
  now use detrended generator and remain retained (cov .99, IoU .76–.83, wr .62–.63).
- limits5: all 7 no-channel 0/0; dredged_open 1/774 IoU .60 cov .97 wr .85.
- limits6: all 8 no-channel 0/0; both branch scenes keep both axes (cov .99/.97 and .95/1.00,
  IoU .79/.80).
- limits7 (target 16): all 3 channels retained — `ch_into_basin_dx14` 1/1,582 IoU .46 cov 1.00
  dmean 3.2 wr .86; `ch_into_basin2_dx16` 1/1,841 IoU .53 cov 1.00 dmean 3.7 wr .83;
  `ch_into_basin3_dx12` 1/1,303 IoU .84 cov 1.00 dmean 3.8 wr .83.
- limits8 (target 16, rI recheck): all 3 no-channel scenes (`capsule_a5`, `flatpit_a35`,
  `flatpit_a8`) 0 axes / 0 cells; `o8_channel_noiso_dx12` 1 axis/1,084 cells, cov .99, dmean
  8.0 m, IoU .63, wr 1.03 (improved from rH cov .98 IoU .60); **`o8_channel_noiso2_dx10` still
  FAIL** 1 axis/276 cells, cov .07, dmean 118.4 m, IoU .06.
- limits9 (target 18): n21/n22/n23 pits 0 axes / 0 cells; all six channels retained —
  p51 1/353 cells cov 1.00 IoU .73 dmean 9.7 wr .74; p52 1/521 cov .93 IoU .66 dmean 11.5
  wr .94; p53 1/730 cov 1.00 IoU .68 dmean 9.7 wr .73; p54 1/917 cov 1.00 IoU .54 dmean 13.5
  wr 1.58; p55 1/451 cov 1.00 IoU .64 dmean 16.0 wr .87; p56 1/1,107 cov 1.00 IoU .67
  dmean 21.4 wr .69. Starting point was cov .04–.45, IoU .16–.41, wr 1.85–3.59.

## Decision-margin table for rI gates/estimators (target 10)

`SND_CHAIN_TOL_T` override ratio 0.9/1.1 produced bit-identical outputs (0 cells changed) on all
limit8+9 scenes; `SND_PROFILE_HALF_SND` ±10 % left every axis/acceptance decision unchanged and
changed 1–2 cell counts only through the seed fallback near boundaries; `SND_WIDTH_FRAC` ±10 %
left every accept/reject decision (axes/statuses) unchanged and changed cell widths on the 8
emitted channels (width is the estimator, not a gate); standard-axis gates and their rG/rH table
remain untouched (tune bit-identical).

| gate / threshold | unit | threshold | closest open deciding scene | value | margin | ±10 % behavior |
|---|---|---|---|---|---|---|
| `SND_CHAIN_TOL_T` anomalous sounding depth consistency | × CATZOC A1 `T` (m) | 1.0 | `p52_snd_o9` basin outliers separated from channel-floor anomaly by 1.8–5.9 × T; channel group spread <= 0.35 × T | closest rejected 1.8 T; closest kept 0.35 T | 45 % / 65 % from 1.0 T | 0.9/1.1 bit-identical on all limit8+9 |
| `SND_WIDTH_FRAC` detrended trough width fraction of peak | fraction of peak anomaly (dimensionless) | 0.80 | `p54_snd_o9` (smallest relief 3.0 m, closest width ratio 1.58); `o8_channel_noiso_dx12` fallback ratios 1.03 | width ratios all inside [0.5, 2.0], worst 21 %/58 % from bounds | estimator, not accept/reject; decisions unchanged, only cell widths change | 0.72/0.88 decisions & axes unchanged on all limit8+9 |
| `SND_PROFILE_HALF_SND` trough profile half-span | × median sounding NN (m) | 2.0 | limit9 p54/p55 crossings well inside span; `o8_channel_noiso` uses bounded-peak fallback | crossings 0.24–0.62 of half-span (closest p54 0.62) | 38 % below span edge | 1.8/2.2 axes/decisions unchanged; 0–2 cells change only via fallback |
| `_sounding_axis_end_closed` probe reach / step | endpoint widths (step × width) | reach 4.0, step 0.25 | closest rejected pits `o8_flatpit_a35` wall at step 6/16 = 0.375 reach; `n22` wall at 5/16; closest kept open end `o8_channel_noiso`/`p52`/`p53` hit grid boundary before wall; `p55` end0 no wall in full reach | pit wall <= 37.5 % of reach; positives open/boundary | 62.5 % reach remaining | 3.6/4.4 reach: all decisions unchanged (walls at 5–6 steps, positives boundary/no wall) |
| `SND_CLOSED_PIT_ASPECT_MAX` generator closed-pit aspect | supported length / median width | 16.0 | closest rejected `n22_pit_o9_dx16` aspect 12.7; closest kept closed-ended? none (kept channels open at one end; closest channel `p53` 19.2, `p54` 13.5 but open) | 12.7 rejected | 20.6 % below | 14.4/17.6 both reject n22 (12.7) and keep all channels (open ends) |
| `_extend_sounding_axis_geometry` reach | median supported widths | 4.0 | `p55_snd_o9` needs 2.96 widths to reach truth open end; `p52`/`p56` shorter | 2.96 needed | 26 % below reach | 3.6/4.4 geometric coverage of p55 unchanged (extension no cells) |
| `_clean_cells` final pass | cell | — | rH pre-existing rounding-only isolated cell on 4 controls (e.g. `o4_onesided_gap2` cell (72,95)); final all final JSONs 0 axisless, 0 stray, 0 over | contract | — | deterministic, tune bit-identical |

## Source-support census / where chart data do not constrain a channel

The rG 11-chart census remains valid for all standard axes (no real-chart output changed; rI runs
the generator only when the chart resolves no closed contour loop of consequence). On generated
contour-free axes, sections are constrained by the coherent anomalous sounding chain and the
detrended TIN trend anomaly (`source='sounding'` when a consistent sounding sits in the local
window, else `source='anchored'`; `bank_margin_m` keeps the ordinary bank margin; cells only on
supported `anomaly > T` sections). Appended open-end geometry sections are
`status=insufficient`, `source='none'`, `extended=True`; they carry no cells and no claim. In the
curved sounding-only scene `o8_channel_noiso2_dx10`, only the two channel endpoints carry
anomalous soundings/TIN signal; the middle TIN equals the background plane to ~0 m (soundings are
normal-density background plus 3 anomalous endpoint soundings), so chart data do not constrain the
bend direction or curvature there — the rule emits the observed endpoint chord with mostly weak/
absent middle sections (coverage .07, honest measured limitation).

## Rejected variants / causes (rI)

- **RANSAC line filter on anomalous soundings (tolerance 0.35×median sounding NN):** rejected a
  legitimate boundary floor sounding on `o8_channel_noiso_dx12` (perpendicular deviation 70.6 m
  because two boundary soundings 72 m apart straddle the centreline) and dropped straight-channel
  coverage .99 -> .77; replaced by the class-based depth-consistency group (`1.0×T`) over all
  retained anomalous soundings.
- **Per-section recentring to the TIN detrended anomaly peak:** improved limit9 dmean slightly
  but on `o8_channel_noiso_dx12` the triangulated middle is a nearly flat/linear fan, not a
  trough peak; coverage fell .99 -> .60 and IoU .63 -> .45. Reverted; centre stays on the
  coherent anomalous sounding chain.
- **Old raw-depth `_estimate_width` width (rH) or half-height widths:** raw-depth widths gave
  width ratios 2.25–3.11 on `p52`/`p54`; half-height detrended FWHM gave 2.1–4.5 on `p54` and
  IoU .34 on `o8_channel_noiso`; width at 0.80 of detrended peak with bounded-crossing fallback
  passed all 6 limit9 channels and the straight limit8 channel (IoU .54–.73 / .63, wr .69–1.58 /
  1.03).
- **Old `_axis_end_closed` for generated pits:** `o8_flatpit_noiso_a35_dx10` end probe crossed
  T while the centre was still below bank and returned open, emitting 1 axis/567 cells; replaced
  for generator candidates by the bank-wall-anywhere-in-reach test, rejecting all 5 open flat
  pits with both ends closed while keeping all 6 limit9 channels and both limit8 channels.
- **Generator only when standard ridge emitted nothing:** in limit9 every standard axis existed
  but was offset 30–80 m / width 1.9–3.6×; allowing the accepted generator axis to replace
  standard axes in contour-free charts fixed all six without touching non-contour-free charts.
- **No-second-clean variant:** left pre-existing single-cell axisless components on 4 controls
  (rH had them too); a final `_clean_cells` pass after NaN masking removes them with bit-identical
  tune metrics.

## Written target status (honest)

| target | result | status |
|---|---|---|
| 1 cases | 1698 R .90; ax9 cov .92; artifact 0; US5BALAD 4 axes + margins reported (.82/.60/.61 kept, others rejected) | met |
| 2 open controls | all channel cov .95–1.00, IoU .80–.92, wr .92–1.01; basin/flat 0/0 | met |
| 3 limits1 | shallow_real retained IoU .54>=.40; flat_pit/pitchain/wall/quay 0/0; nan_strip 0 NaN | met |
| 4 tune regression | cells/int exact rH 86,183/13,163; pooled R .2847, corr R .3643; DRGARE 1,681<=1,681; contract clean; 76.24 s<=300 | met |
| 5 limits2 | contour IoU .86; negatives 0/0; nanoblique cov .99, 0/966 NaN | met |
| 6 gates class-based on ≥2 open scenes | chain group p52/p55; detrended width p51–p56 + o8 straight; end-closure 5 pits + 8 channels; extension p51–p56; see margin table | met |
| 7 limits3 | all 4 negatives 0/0; both guards retained | met |
| 8 no earlier regression | all controls 1–8 pass; tune exact rH; DRGARE 1,681 | met |
| 9 limits4 | all 15 retained min cov .94 min IoU .61; 0 NaN cells on 12 NaN scenes | met |
| 10 gate margins/±10% | table above; new accept/reject decisions unchanged at ±10%; `SND_CHAIN` bit-identical; aspect n22 20.6% margin; estimator width ±10% changes cell widths by design, not decisions | met on decisions (width estimator reported) |
| 11/15 positives improve, N1–N4 kept | open proxies: limit9 all 6 recovered (cov>=.93, wr .69–1.58); limit8 straight improved; all no-channel 0/0 | open proxies met |
| 12 limits5 | 7 negatives 0/0; dredged_open IoU .60 cov .97 | met |
| 13 gates follow class, use >=T | depth group uses 1.0×T; closure uses T; width is geometry of detrended trough (no decision below T); aspect class bound with margin | met |
| 14 limits6 | 8 negatives 0/0; both branch scenes keep both axes | met |
| 16 limits7 / limits8 | limits7 all pass; limits8 pits 0/0, straight channel cov .99 IoU .63; **curved `o8_channel_noiso2_dx10` FAIL cov .07 IoU .06** | **partial: curved sounding-only channel still missed (underdetermined by chart data)** |
| 17 per-chart tune effect | table above: delta 0 on all 11 charts | met |
| 18 limits9 | all 6 channels cov .93–1.00, IoU .54–.73, wr .69–1.58; 3 pits 0 axes / 0 cells | met |
| stretch AU 2281 R>=.30, pooled P>=.17 | AU R .249 (3,855/15,497); pooled P .1527 | missed (unchanged) |

## Limits / unresolved defects

- **Curved sounding-only channel `o8_channel_noiso2_dx10` remains a measured failure** (target 16
  partial). Chart geometry (`CONTOUR`/`SOUNDING`) and permitted TIN `z_p1` contain only three
  anomalous endpoint soundings and a middle equal to the background plane (~0 residual); the
  curved Bezier truth centreline is not recoverable from depth/isobath evidence without using
  the hidden mask. The generator emits the endpoint chord with mostly weak/absent middle
  sections; any curved reconstruction would be an unsupported guess.
- Width on tilted/coarse sounding-only channels is estimated from the inner 80 % of the detrended
  TIN anomaly tent; `p54` has width ratio 1.58 (within target but closest to the 2.0 bound) and
  `p54`/`o8` TIN floors are broad/interpolated, so the estimator is a resolution approximation,
  not a uniquely identified bank geometry. The fallback seed 2×median sounding NN is used when
  no bounded interior trough peak exists.
- Generator activation is chart-level contour-free (no closed contour component >=16 edges);
  a chart containing an unrelated resolved closed background loop would keep the standard path
  and remain vulnerable to the tilted-background wedge offset. Real charts are unaffected and
  bit-identical, but this is a residual synthetic-class risk.
- Geometry-only extension adds `insufficient/none/extended` axis points with no cells; it improves
  centreline coverage but can continue through the open mouth into a basin along the end tangent.
- New rI gates/estimators were checked for ±10 % on active limit8/9 scenes; the full historical
  multi-control hash sweep was not repeated for unchanged rG/rH code paths (tune bit-identical).
- Stretch metrics remain unchanged/missed: AU439145 DRGARE 2281 recall .249, pooled precision
  .1527; no-label DRGARE remains exactly 1,681/9,953.

Final `axis_prototype.py` sha256: `8be55a83a3387e2c65fd2726f76902abd0b039679538877dac539b98b8656a26`.

## rI2 (not selected; kept for its ideas)


Final: `axis_prototype.py`, sha256 `ba593172ab4e045cc47f8baf8a0d1b8c1e7c8d6a13ac175a7f573087a9085838`.
Reads only `META`/`CONTOUR`/`SOUNDING` through `_load_sources` and `feat['z_p1']`; no
DRGARE/FAIRWY/DEPARE/WALL/LAND/d_wall/d_land, no chart/rcid literals, no per-chart overrides,
no global depth quantile; Python stdlib + numpy only. rB–rH records retained unchanged.

## Method (rI additions/changes with every threshold, unit and class reason; rH method stays)

1. **P5 routing to the sounding-only generator.** The rH generator is no longer limited to
   `not axes_out`; when the chart resolves no closed contour loop of consequence (every closed
   component < `CLOSED_COMP_SMALL_N=16` edges, dimensionless; a tiny loop around one deep
   sounding is not a bounding isobath) and a generated candidate exists, it replaces the raw TIN
   ridge axis iff: (a) the candidate is not a closed pit/chain (`_generated_closed_pit` below),
   and (b) no source isobath vertex (excluding tiny closed loops <16 edges) lies within
   `GEN_ISO_FOOT_FRAC=0.40` emitted widths of the candidate axis. Units: fraction of emitted
   width. Class reason: a sounding-only channel is one whose relief is below the contour
   interval and no source isobath crosses its bed corridor; an isobath entering the channel
   footprint (inside ~half width) constrains the channel and keeps the normal contour-driven
   axis, while open background isobaths outside the bed (o8 straight channel at 0.50 w) do not.
   On a tilted background the raw TIN ridge axis is shifted toward the deep side and its width
   is dragged out by the asymmetric TIN interpolation tent; the sounding bed gives the true
   centre (class definition: the bed of the local trough relative to the background trend).
2. **Regional-trend anomaly selection and stabilisation.** Robust plane `z ~ a+bx+cy` fit on
   finite TIN cells (6 IRLS iterations, positive anomalies downweighted by
   `1/(1+max(res-med,0)/(2*MAD))`; metres/scene metres). Chart soundings with residual
   `> T=ZOC_A+ZOC_B*depth = 0.5 m + 1% depth` (S-57 CATZOC A1 vertical uncertainty) are
   anomalous. Changed rH guards: `SND_ANOM_FRAC` 0.25 -> **0.40** (fraction of all chart
   soundings; rejects globally mis-fitted/quay scenes such as 64/64=1.0, gives the p56 P5 channel
   0.240 a 40 % margin), `CLUSTER_SND_FRAC` 0.5 -> **0.32** (cluster join spacing / median
   chart-sounding NN; consecutive p9 channel soundings sit at 0.43–0.71 of m_snd while the mouth
   pair of o8 straight is 0.17; puts the threshold in an empty gap, invariant to ±10 %).
   New interior preference: anomalous soundings on the scene edge are used only if fewer than 2
   interior anomalies exist or the interior principal-axis span is
   `< GEN_INTERIOR_SPAN_FRAC=0.5 * MIN_AXIS_LEN_DX * dx = 4 dx` (metres). Class reason: the
   open end may join a deeper basin at the scene boundary (p52) whose boundary soundings are not
   part of the channel bed; a normal-density sounding chain along a channel is anchored
   interior (all six p9 channels span 1500–2200 m >> 4 dx); sparse-endpoint charts fall back to
   all anomalies.
3. **Width from the observed bank line / sounding scale, not the TIN tent.** For the generated
   axis: take interior non-anomalous chart soundings within `GEN_BANK_WIN_SND=1.2 * median
   sounding NN` laterally of the axis (excluding scene-boundary soundings); if >=2 such soundings
   exist, width = `2 * median(abs(lateral offset))` (metres) — the observed bank line at half
   width (p51 124/121, p53 122/105, p55 154/126, p56 141/171 m vs truth); otherwise width =
   `max(median sounding NN, GEN_WIDTH_DX_FLOOR * dx)` with `GEN_WIDTH_DX_FLOOR=8.0` (metres,
   floor of 8 grid cells; gives p52 128/114, p54 152/98, o8 straight 96/140, curved 80/120).
   The rH `_estimate_width` refinement on raw z/TIN was removed for generated axes: the TIN
   tent's gentle side is an interpolation artefact, not a bank, and inflated widths 2–3.6x.
   Class reason: in the sounding-only class no isobath locates the bank; the only observed
   lateral scale is the sounding bank line or sampling/grid resolution. Width is an estimator,
   not an accept/reject gate.
4. **Status/source evidence on generated sections.** `margin_m` is the TIN centre residual
   relative to the regional plane (metres); `bank_margin_m` keeps the ordinary centre-minus-bank
   value when both flanks exist. Status is `supported` iff residual > T, `weak` iff 0 < residual
   <= T, `absent` iff residual <= 0, `insufficient` iff TIN missing. A missing flank no longer
   marks a finite TIN centre as insufficient (needed near scene-boundary open ends); cells are
   rasterised only on supported sections and still masked to finite `z_p1`.
5. **Run-level closed-pit/chain gate for generated candidates** (`_generated_closed_pit`).
   Split the candidate into supported runs; for every run, probe both run ends with
   `_axis_end_closed` (TIN closure probe reach `CLOSED_END_REACH_W=4.0` widths, step
   `CLOSED_END_STEP_W=0.25` width, significance T = max(0.02*z_rng, 0.5 m + 1% depth); the end
   is closed when the trough rises to bank level within T). If every supported run is closed at
   both ends and has aspect <= `CLOSED_PIT_ASPECT_MAX=14` (length / median width, dimensionless;
   negatives aspect 1–10), reject the candidate. Class reason: a channel is open at least at one
   end; a closed flat pit has one closed run, a pit chain has several closed lobes separated by
   absent/weak rims.

## Version table

| version | change | cases | controls open | limits 1–7 | limits 8 | limits 9 (new) | NaN check | decisions ±10 % | 11-chart tune pooled | corrected | no-label DRGARE | AU 2281 R | runtime |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| rH final (start) | rH | 1698 .90 / ax9 .92 / artifact 0 | all pass | pass | capsule/a35/a8 0/0; noiso .98/.60; curved .04/.05 FAIL | (not present) | 0 | rH table | 86,183 / 13,163; .1527/.2847/.1104 | .1504/.3643/.1192 | 1,681/9,953 | .249 | 82.2 s |
| rI v1 (rejected) | P5 generator + width tent refine | — | — | — | noiso 0 axes, curved unchanged | p54 standard .43 cov; p52 .75 cov | — | — | — | — | — | — | rejected: p52 boundary-basin anomalies pulled axis; p54 rejected by 2w footprint test (width 152 vs truth 98); o8 noiso lost (class test failed on 0.58w) |
| rI v2 | interior anomalies + 0.4 w footprint + bank/8dx width | — | — | — | noiso .98/.46; curved .04 FAIL | p9 all cov >=.90, IoU .57–.75 | 0 | SND_ANOM_FRAC .25 too close (p56 .240) | — | — | — | — | refined in v3/v4 |
| rI v3 (rejected for ±10 %) | + SND/CLUSTER old thresholds `.25/.5` | — | — | — | — | pass | 0 | p56 anomaly frac .240 (4 % below .25); p52 cluster gaps exactly .50 | — | — | — | — | rejected: `-10 %` SND rejects p56; `-10 %` cluster changes p52 |
| **rI final** | SND .40, CLUSTER .32, footprint .40, interior filter, run pit gate | **same as rH: 1698 .90 / ax9 .92 / artifact 0; US5BALAD 4 ax / 5,918 cells** | **all pass; basin/flat 0/0** | **all pass** | **no-channel 0/0; noiso cov .98 IoU .53 wr .69; curved cov .04 IoU .04 wr .67 FAIL** | **all 6 channels kept: cov .93–1.00, IoU .57–.74, wr .82–1.54; all 3 pits 0 axes/0 cells** | **0 on limits (0/987), limits2 (0/966, 0/68)** | **all generator-path decisions bit-identical at ±10 %** | **86,183 / 13,163 (delta 0 all charts)** | **.1527/.2847/.1104; .1504/.3643/.1192** | **1,681/9,953** | **.249** | **86.8 s sum isolated** |

Contract clean on all 11 tune charts (0 validation errors, 0 stray cells, 0 axisless components).

## Per-chart tune effect vs rH (target 17; `runs/axis_eval_final_tune.json`)

Every chart has exactly the rH cell count, intersection, axes, recall and no-label DRGARE:
delta 0 on all 11 charts (the generator path is not entered on real charts, all of which have
closed contour components >=16 edges).

| chart | cells | intersection | axes | recall | no-label DRGARE | s |
|---|---|---|---|---|---|---|
| au439145 | 21,620 | 3,855 | 16 | 0.2454 | 62 | 36.2 |
| au5cpt01 | 772 | 198 | 1 | 0.0181 | 0 | 1.1 |
| au5has01 | 3,406 | 32 | 7 | 0.6275 | 984 | 2.1 |
| gr5qqk01 | 5,959 | 123 | 8 | 0.3808 | 0 | 4.6 |
| jp44monc | 13,299 | 0 | 12 | 0.0000 | 320 | 11.7 |
| jp54monc | 1,225 | 0 | 5 | 0.0000 | 0 | 2.7 |
| no3b1208 | 12,055 | 4,106 | 8 | 0.3588 | 0 | 10.5 |
| ru5ntl01 | 7,719 | 433 | 21 | 0.8295 | 0 | 5.3 |
| us5balad | 5,918 | 3,681 | 4 | 0.9395 | 0 | 5.1 |
| us5balae | 6,778 | 705 | 1 | 0.2922 | 298 | 3.6 |
| us5balaf | 7,432 | 30 | 12 | 0.3659 | 17 | 3.8 |
| **pooled** | **86,183** | **13,163** | — | **.2847** | **1,681** | **86.8** |

Pooled IoU .1104, corrected P/R/IoU .1504/.3643/.1192, AU439145 DRGARE 2281 recall .249
(3,855/15,497).

## Named cases (`runs/final_cases.log`)

FAIRWY 1698 recall 0.90 (axis18 coverage 0.91); FAIRWY 1697 0.42; `ru5ntl01_axis9_real_1p6m`
coverage 0.92; `ru5ntl01_axis1_artifact` coverage 0.00; `ru5ntl01_axis21_shallow_wide` 0.00;
ru5ntl01 21 axes / 7,719 cells. US5BALAD 4 axes / 5,918 cells: axis0 keep (5.25 m, cov .91);
axis1 partial accept (0.82 m, cov .56); axis8 partial accept (0.60 m, cov .51); axis9 partial
accept (0.61 m, cov .56); rejected/0 coverage: axis2 (0.34), axis3 (0.30), axis4 (nearest
candidate extended/insufficient margin 0.88, cov 0), axis5 (0.32), axis6 (0.40), axis7 (0.12),
axis10 (0.16), axis11 (-0.03). The stated rule is unchanged (per-section source-constrained
margin > T=max(0.02*z_rng, 0.5 m+1 % depth); weak = margin in (0,T], no cells).

## Open controls and limit controls 1–9 (`runs/final_*.log`, `runs/axis_eval_final_*.json`)

- axis_controls_open: unchanged from rH — straight_dx10 IoU .92 cov .99; rot30 .85 1.00;
  bend .83 .95; branch 2 axes .80 cov 1.00/.97; straight_dx20_wide .89 .98; basin/flat 0/0.
- limits1: shallow_real 1/933 IoU .68 cov .98; flat_pit, pit_chain, wall_gap, quay_gap 0/0;
  nan_strip IoU .87 cov .99, 0/987 NaN.
- limits2: o2_contour 1/3,205 IoU .86 cov 1.00; flatpit_snd/pitchain 0/0; nanoblique 3 axes
  IoU .71 cov .99, 0/966 NaN (nan_check also 0/68 o2_contour).
- limits3: all closed/flat_long 0/0; pocket IoU .87 cov .93; channel_to_basin IoU .62 cov 1.00.
- limits4: all 15 retained, min cov .94, min IoU .61; 0 NaN cells in all 12 NaN scenes.
- limits5: all 7 no-channel 0/0; dredged_open IoU .74 cov .94.
- limits6: all 8 no-channel 0/0; both branch scenes keep both axes (cov .95–1.00, IoU .79/.80).
- limits7: all 3 channels retained cov 1.00, IoU .46–.84, wr .83–.86.
- limits8 (target 16): no-channel scenes 0/0; `o8_channel_noiso_dx12` 1 axis / 699 cells,
  cov .98, IoU .53, dmean 7.9 m, wr .69; **`o8_channel_noiso2_dx10` FAIL** 1 axis / 203 cells,
  cov .04, IoU .04, wr .67 (chord between sparse endpoints; middle TIN is exact plane).
- limits9 (target 18): `p51_snd_o9_dx16.5` 422 cells cov .93 IoU .74 dmean 13.8 wr .92;
  `p52_snd_o9_dx16` 800 cov 1.00 IoU .70 dmean 9.4 wr 1.13; `p53_snd_o9_dx12.5` 1,045
  cov .93 IoU .71 dmean 13.2 wr 1.07; `p54_snd_o9_dx19` 845 cov .93 IoU .57 dmean 16.3
  wr 1.54; `p55_snd_o9_dx18.5` 658 cov 1.00 IoU .74 dmean 12.4 wr .88; `p56_snd_o9_dx15.5`
  1,320 cov .97 IoU .69 dmean 22.1 wr .82; `n21/n22/n23` pits all 0 axes / 0 cells.

## Target 10 decision-margin table (new/changed rI decisions)

Hashes of full output (cells + axis points/widths/evidence) on every scene where the generator
path is active (all 10 control sets, 21 scenes) at base and ±10 %:

| gate / threshold | unit | threshold | closest open deciding scene | value | margin | ±10 % invariance |
|---|---|---|---|---|---|---|
| `GEN_ISO_FOOT_FRAC` (route P5 generator only if isobath outside footprint) | emitted widths | 0.40 | accepted `o8_channel_noiso_dx12`; rejected `o4_flat_low_gap_dx17` | .50 accepted; .34 rejected (next .26/.19/.13) | +25 % / −15 % | .36/.44 bit-identical |
| `SND_ANOM_FRAC` | fraction of chart soundings | 0.40 | accepted `p56_snd_o9_dx15.5`; rejected `quay_gap_dx10` | .240 accepted; 1.00 rejected | −40 % / +150 % | .36/.44 bit-identical |
| `CLUSTER_SND_FRAC` | median sounding NN | 0.32 | joined pair `o8_channel_noiso` .174; closest separated `p51/p53/p55` .43 | .174 / .43 | −46 % / +34 % | .288/.352 bit-identical |
| `GEN_INTERIOR_SPAN_FRAC` | `MIN_AXIS_LEN_DX*dx` (4 dx) | 0.5 | p9 interior spans 1,500–2,200 m vs 50–76 m; o8 has 1 interior anomaly | >20x above | >95 % | .45/.55 bit-identical |
| `GEN_BANK_WIN_SND` (estimator) | median sounding NN | 1.2 | p56 interior bank soundings max lateral .89 m_snd | .89 | 26 % below | 1.08/1.32 bit-identical |
| `GEN_WIDTH_DX_FLOOR` (estimator, not gate) | dx | 8.0 | fallback width scenes p52/p54/o8; truth ratio 1.12/1.55/.69 | — | widths stay in [0.5,2] at 7.2/8.8 | widths/cells change as expected; all targets still pass |
| `_generated_closed_pit` run gate aspect | length / median width | 14.0 | rejected max closed run `o8_flatpit_noiso_a8_dx12` | 7.9 | 44 % below | 12.6/15.4 bit-identical |
| `_generated_closed_pit` end probe reach / step / T | widths, width, m | 4.0, 0.25, T | rejected pits closed both ends; channels have open end | walls >> T | — | 3.6/4.4 and .225/.275 bit-identical |
| `CLOSED_COMP_SMALL_N` (tiny loop allowance) | contour edges | 16 | `o8_channel_noiso_dx12` tiny loop n=10; pits with closed loops n>=204 | 10 / >=204 | −37.5 % / +1175 % | 14/18 bit-identical |

## Source-support census for generated P5 axes

All generated-axis sections are source-validated by `sounding` (a consistent chart sounding in
the section window) or `anchored` (regional TIN anomaly between sounding-anchored ends); no
unconstrained sections are emitted as supported.

| scene | axis sections (supported/weak/absent) | source sounding / anchored | cells |
|---|---|---|---|
| p51_snd_o9_dx16.5 | 70/0/0 | 70/0 | 422 |
| p52_snd_o9_dx16 | 107/0/0 | 69/38 | 800 |
| p53_snd_o9_dx12.5 | 132/0/0 | 126/6 | 1,045 |
| p54_snd_o9_dx19 | 112/0/0 | 83/29 | 845 |
| p55_snd_o9_dx18.5 | 120/0/0 | 95/25 | 658 |
| p56_snd_o9_dx15.5 | 160/0/0 | 160/0 | 1,320 |
| o8_channel_noiso_dx12 | 92/24/7 | 11/112 | 699 |
| o8_channel_noiso2_dx10 | 33/112/23 | 8/160 | 203 |

Where chart data do not constrain a channel locally (missing TIN centre), the generated axis
reports `insufficient`, emits no cells there, and `cells & np.isfinite(z)` guarantees 0 NaN.

## Rejected variants / causes

- **Width refinement on the raw TIN / trend residual with rH `_estimate_width` (v1):** the
  asymmetric TIN tent gives half-depth widths 2.1–3.6x truth (p54 304 vs 98 m; p52 256 vs 114 m)
  and shifted recentering; replaced by observed bank line + sounding/grid scale.
- **Using all anomalous soundings including scene-boundary soundings (v1):** p52's open end
  joins a deeper basin at x=0; boundary anomalies pulled the axis to perp −60 m and coverage
  fell to 0.75 (tol max(2dx, .25w)=32 m). Fixed by interior preference (span >=4 dx); p52
  coverage rose to 1.00.
- **Strict 2-width isobath proximity requirement for routing (v1):** with an over-estimated
  width 152 m on p54, a background contour at 250 m (2.7 true widths) failed 2*152 = 304 m;
  p54 stayed on the biased standard axis. Also `o8_channel_noiso_dx12` tiny loop at 0.3 true
  widths and open background contour at 0.46–0.50 width would be rejected. Replaced by "no
  isobath inside 0.40 emitted width" while ignoring tiny closed loops (<16 edges), which keeps
  p54, all p9 scenes and o8 straight, and still rejects contour-constrained channels at
  0.13–0.34 width.
- **`SND_ANOM_FRAC=0.25` (v2/v3):** new p56 P5 channel has 0.240 anomalous soundings, only 4 %
  below the guard; `-10 %` rejected it. Raised to 0.40 (p56 margin 40 %, quay 1.0 still
  rejected).
- **`CLUSTER_SND_FRAC=0.5` (v2/v3):** p52 consecutive interior sounding gaps sit at exactly
  0.50 m_snd; ±10 % changed clustering/output. Moved to 0.32 in the empty gap between the o8
  mouth pair (.174) and the dense p9 chain (.43–.71).
- **`GEN_WIDTH_DX_FLOOR=7` -> 8 dx:** 7 dx gave o8 straight width ratio .60 and curved .58
  (close to lower 0.5 bound); 8 dx gives .69/.67 while p9 ratios remain .82–1.54. Kept 8 dx.

## Written target status (honest)

| target | result | status |
|---|---|---|
| 1 cases | 1698 R .90; axis9 cov .92; artifact 0; US5BALAD 4 axes + margins reported | met |
| 2 open controls | unchanged pass; basin/flat 0/0 | met |
| 3 limits1 | shallow_real IoU .68; 4 negatives 0/0; nan_strip 0/987 NaN | met |
| 4 tune regression | cells/int exact rH 86,183/13,163; pooled .1527/.2847/.1104; corrected .1504/.3643/.1192; DRGARE 1,681<=1,681; contract clean; 86.8 s<=300 | met |
| 5 limits2 | contour IoU .86; negatives 0/0; nanoblique IoU .71, 0/966 NaN | met |
| 6 class gates >=2 open scenes | P5 routing + run closed-pit gate shown on six p9 channels, three p9 pits, o8 straight/pits, contour-constrained controls | met |
| 7 limits3 | all 4 negatives 0/0; both guards retained | met |
| 8 no earlier regression | cases/open/limits1–7 unchanged; tune exact rH; DRGARE 1,681 | met |
| 9 limits4 | all 15 retained; 0 NaN cells on 12 scenes | met |
| 10 margins / ±10 % | table above; all new/changed decision gates bit-identical at ±10 % on all generator-path open scenes; width floor is an estimator and keeps metrics in tolerance | met for decision gates |
| 11 positive classes improve without losing N1–N4 | open proxy: limit_controls9 P5 all 6 channels recovered from 0.04–0.45 to 0.93–1.00 coverage, pits 0/0; closed battery not visible | open proxies met |
| 12 limits5 | 7 negatives 0/0; dredged_open IoU .74 cov .94 | met |
| 13 gates follow class and use >=T | anomaly threshold, status, closed-pit probe all use CATZOC A1 T; no sub-T decision; width estimator separate | met |
| 14 limits6 | 8 negatives 0/0; both branch scenes keep both axes | met |
| 16 limits7/limits8 | limits7 all kept; limits8 no-channel 0/0, straight channel cov .98 IoU .53; **curved `o8_channel_noiso2_dx10` FAIL cov .04 IoU .04** | **partial (one positive scene missed)** |
| 17 per-chart tune effect | table above: delta 0 cells/intersection/axes/recall/DRGARE on every chart | met |
| 18 limits9 | all 6 channels cov .93–1.00 >=.80, IoU .57–.74 >=.40, wr .82–1.54 in [0.5,2.0]; all 3 pits 0 axes/0 cells | **met** |
| stretch AU 2281 R>=.30, pooled P>=.17 | AU .249, pooled P .1527 | missed (unchanged) |

## Limits / unresolved defects

- **`o8_channel_noiso2_dx10` curved sounding-only channel still fails (target 16).** Its TIN
  depth residual relative to the background plane is 0.00 along the middle ~74 % of the truth
  curve; only one interior anomalous sounding at (510,1440) and two boundary soundings at
  x=1700 carry any signal, and the contour is a background line 264+ m away. The principal-axis
  chord between endpoint anomalies misses the quadratic curve by up to 140 m; reconstructing
  the bulge is not determined by depths/isobaths/TIN. A hidden curved P5 channel sampled with
  normal sounding density along its axis is followed node-by-node by the generator, but this
  sparse-endpoint open case remains a measured failure.
- The P5 generator replaces the standard axis only when the chart has no closed contour loop
  >=16 edges. A sounding-only channel in a real chart containing an unrelated large closed
  background contour would not use the generator (standard axis stays in charge).
- Generated-axis width is an observation-scale estimate (bank line or max(m_snd, 8 dx)), not a
  bank crossing; p54 width ratio is 1.54 (within 2.0 but the largest on limits9). Hidden P5
  channels with very sparse background soundings and width far from m_snd/8dx could approach
  the 0.5–2.0 width bound.
- Closed battery P1/P3/P4/P5 verdicts are not visible to this executor; only open proxies are
  measured. No-label DRGARE remains exactly 1,681/9,953 and stretch precision/AU recall are
  unchanged/missed.

Final `axis_prototype.py` sha256: `ba593172ab4e045cc47f8baf8a0d1b8c1e7c8d6a13ac175a7f573087a9085838`.

# #237 executor rJ — curved sounding-only target is under-determined by chart depths/isobaths (session 237-3, round rJ)

Final: `axis_prototype.py` unchanged from rI (sha256 `0a03cbefdd99a2a4ebd892ede8e9535f6c338ab42b1821543c435a48154fe81c`).
No code change was accepted this round. The two open failures of rI — target 16 curved
`o8_channel_noiso2_dx10` and target 19 four bent channels of `limit_controls10` — are not defects
of the path estimator: in those charts the channel trough is absent from the TIN and from the
chart within the whole interior of the bend. The measurements below are the honest negative
result; all other hard targets stay met exactly as in rI.

## Method (final prototype unchanged; every threshold, unit and class reason)

The rB–rI method sections of `RESULTS.md` remain the operative description. rJ added no gate or
estimator change; the full threshold inventory of the final `axis_prototype.py` is:

| constant | value | unit | class / physical reason |
|---|---|---|---|
| `SIGMA_CELLS` | (1.6, 2.4, 3.6, 5.4, 8.1, 12.1) | dx | multiscale Gaussian/derivative scales of the Hessian ridge detector (channels width 6 dx–>200 m) |
| `HP_EXP` / `R_MIN` | 2.0 / 0.030 | dimensionless | scale-normalised Hessian ridge response threshold (trough contrast, no depth level) |
| `Z_MARGIN_FRAC` | 0.02 | z_rng (m) | weak/supported floor `tol_z`; scene-range significance floor, not a depth quantile gate (flagged as a scene-wide knob in rH critic; unchanged) |
| `MIN_AXIS_LEN_DX` / `MIN_ASPECT` | 8.0 / 1.2 | dx / (length/width) | class: channel length >= 6 widths, non-degenerate axis |
| `COMPACT_RATIO` | 28.0 | P^2/A (circle 4π) | closed isobath loop compactness: closed pits/basins compact, channels elongated |
| `LENS_END_FRAC` / `LENS_SHAPE_MIN` | 0.10 / 0.75 | loop fraction / (end/centre contour width) | closed pit planform tapers (lens/spindle), channel banks stay parallel |
| `BRIDGE_GAP_W` / `BRIDGE_GAP_COS` | 4.0 / 0.8 | widths / cosine | max fragment gap over missing depth and tangent alignment |
| `DX_FRAC` / `PATH_SMOOTH` | 1.0 / 3.0 | dx / vertices | axis resampling and tangent smoothing |
| `WIDTH_ITERS` / `WIDTH_STEP_FRAC` / `WIDTH_SEARCH` / `WIDTH_MAX_GRID` / `WIDTH_GROW` | 3 / 0.5 / 2.2 / 0.25 / 1.15 | passes / dx / widths / min grid extent / (<-) | TIN bank-crossing width estimator geometry |
| `ZOC_A` / `ZOC_B` | 0.5 / 0.01 | m / depth fraction | S-57 CATZOC A1 vertical accuracy `T = 0.5 m + 1 % depth`; significance floor for all accept/reject decisions |
| `BRIDGE_SND` | 2.0 | median sounding NN spacing `s_snd` | max bridged unconstrained gap between supported sections |
| `SND_ALONG` / `SND_WIN` / `SND_CONSIST_RELIEF` | 1.0 / 0.6 / 1.0 | s_snd / emitted width / section relief | source-constrained centre: sounding chain along axis / transverse window / consistency |
| `BRACKET_W` | 1.5 | emitted widths | one source isobath level bracketing both banks |
| `INCLUDE_WEAK` / `REQUIRE_SOUNDING` / `RECENTER_MAX` / `CLEAN_AXISLESS` | False / True / 0.75 / True | bool / widths / bool | weak sections emit no cells; chart-source constraint; recentre cap; drop axisless cell components |
| `PLATEAU_FRAC` / `HUMP_FRAC` | 0.5 / 0.5 | supported run length / median relief | basin longitudinal hump and plateau-rim rejection |
| `CLOSED_PIT_ASPECT_MAX` | 14.0 | supported length / median width | closed flat/smooth pits aspect 1–10 rejected; channels length >= 6 widths kept (bound 14 gives margin above class 10) |
| `CLOSED_END_REACH_W` / `CLOSED_END_STEP_W` | 4.0 / 0.25 | max(bed width, s_snd) / same | end-closure probe: channel open at least one end; closed pit returns to bank level within reach |
| `GAP_SIG_FRAC` | 1.0 | T | pit chain saddle: bank-level return requires margin and relief both <= T |
| `CLOSED_COMP_SMALL_N` | 16 | contour edges | "no resolved closed isobath loop": enables contour-free P5 path |
| `SND_ANOM_FRAC` | 0.25 | fraction of soundings | reject uniformly mis-fitted/quay charts with too many anomalous soundings |
| `CLUSTER_SND_FRAC` | 0.5 | s_snd | along-axis anomalous-sounding clustering |
| `OPEN_EXT_REACH_W` / `OPEN_EXT_TURN` | 4.0 / 0.3 | widths / rad-blend per dx | geometry-only open-end extension along TIN trough (sections insufficient) |
| `SND_RIDGE_SIGMA` | 1.0 | dx | smoothing of detrended bed anomaly for sounding-only ridge localisation |
| `SND_RECENTER_ITERS` | 3 | passes | recentre on local bed anomaly relative to background trend |
| `W_BED_WIDTH_FRAC` | 0.80 | fraction of local peak anomaly | sounding-only bed width above 80 % of detrended peak; outer 20 % is triangulation ramp |
| P5 replacement guard `cdist > med_w_c` | 1.0 | minimum source contour distance / median supported bed width | class P5: no isobath within 2 widths; conservative inner half guards isobath-constrained channels |
| trough-contrast recentring `> 2*T_here` | 2.0 | m vs CATZOC A1 `T_here` | move only onto a local bed maximum that is a significant trough (>= 2T) |
| closed-pit end probe `an <= T` | 1.0 | m vs `max(tol_z, T)` | return to background level within reach |

No global depth-quantile/percentile gate, no absolute depth threshold, no chart/scene literals, no
DRGARE/FAIRWY/DEPARE/WALL/LAND/d_wall/d_land, no per-chart override; stdlib + numpy only.

## Why the curved sounding-only targets cannot be met honestly (rJ measurement)

`axis_eval.py` touches only `z_p1` and chart `SOUNDING`/`CONTOUR`. For the four `limit_controls10`
bent channels and both `limit_controls8` sounding-only channels I decomposed the chart: every
chart consists of a boundary sounding frame at spacing 6 dx plus only 1–2 interior soundings; all
contours have zero segments on `limit_controls10`; `z_p1` equals the Delaunay P1 interpolant of
those chart soundings to 1.5e-7 m. Relative to the boundary-frame background plane, exactly 3–4
soundings are anomalous (the left mouth pair and one/two near the closed/other end), each +3.0 m;
the TIN surface between them is the piecewise-linear fan of those spikes, not a trough.

| scene | axis len (m) | width (m) | interior snd | interior near axis (<=1.5w) | anomalous snd | truth centreline with trough `c-(l+r)/2 > T` | median centre-minus-bank residual (m) | max truth deviation from end chord (m) | contour edges | emitted cov / IoU |
|---|---|---|---|---|---|---|---|---|---|---|
| `o10_bend_q1_dx10` | 1817 | 120 | 1 | 1 | 3 | 0.03 | 0.00 | 320 | 0 | 0.03 / 0.03 |
| `o10_bend_q2_dx12` | 2156 | 150 | 1 | 1 | 3 | 0.03 | 0.00 | 574 | 0 | 0.02 / 0.02 |
| `o10_bend_s_dx12` | 2017 | 130 | 2 | 2 | 4 | 0.04 | 0.00 | 226 | 0 | 0.12 / 0.17 |
| `o10_bend_tight_dx14` | 2187 | 160 | 1 | 1 | 3 | 0.03 | 0.00 | 674 | 0 | 0.03 / 0.01 |
| `o8_channel_noiso_dx12` (straight; chord = truth) | 1462 | 140 | 1 | 1 | 3 | 0.03 | 0.00 | 0 | 416 | 0.97 / 0.58 |
| `o8_channel_noiso2_dx10` (curved) | 1685 | 120 | 1 | 1 | 3 | 0.00 | 0.00 | 163 | 273 | 0.02 / 0.05 |
| limit9 `p51`–`p56` (contrast, resolved) | — | 98–180 | 12–45 | many | — | 0.09–1.00 | 0.38–2.81 | — | — | 0.91–0.99 / 0.56–0.68 |

The same 6 scenes have `p1_chord_dev` max 163–674 m while coverage tolerance is
`max(2 dx, 0.25 truth width)` = 28–42 m. The truth curve's interior is therefore not observable
from depths or isobaths: only its two endpoints are sampled, and the bend direction/strength is
unconstrained. Any curve through the endpoints has the same chart evidence; the chord through them
is the only null-hypothesis path and has 0.03–0.12 coverage. This also explains why the straight
`o8_channel_noiso` succeeds (chord = truth) while its curved sibling fails. The open `limit9`
channels are solvable because they carry 12–45 interior soundings along the axis and the detrended
residual has a genuine local trough (contrast 2.72–7.29 T, trough fraction 0.77–1.00).

Additional rejected ideas measured this round:
- **Curved residual-trough Dijkstra path** (`probe_path.py`): min-cost path in smoothed detrended
  residual between the anomalous sounding endpoints, cost `step*(1 + lambda*(max(res)-res))`,
  `lambda` = 1, 3, 10, 30, on both robust-fit and true boundary-plane residuals, all four limit10
  scenes. Result path-to-truth median distance 204–385 m (p90 302–599 m, max 341–681 m) versus
  28–42 m tolerance — the path is the tent chord; rejected (no trough to follow).
- **Dense-terrain feature columns** (`snd_density`, `snd_plane_rms`, `curv_kc` from the TSV; these
  are computed from the synthetic dense terrain, not the exported chart — a truth leak and not
  allowed "depths and isobaths only"): even their transverse extrema are within 30 m of the truth
  curve only 2–20 % of the time on `o10_bend_q1/q2` (median offsets 85–245 m). Rejected on both
  constraint and inefficacy.
- **Requiring a resolved local trough cross-section before marking a P5 section supported**:
  rejected because `troughFrac` is 0.00–0.04 on all limit10/o8 curved scenes but also 0.03 on the
  straight positive `o8_channel_noiso_dx12` (its cells/IoU would be lost) and would trim p54; it
  turns an under-observed positive into a false negative without any honest geometric gain.

## Version table

| version | change | cases | controls open | limits 1–10 | NaN check | decision-margin / ±10% | 11-chart cells / int | pooled P / R / IoU | corrected P / R / IoU | no-label DRGARE | AU 2281 R | runtime |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| rI final (start = rJ final) | none | 1698 .90 / ax9 .92 / artifact 0; US5BALAD 4 ax / 5,918 | all pass; basin/flat 0/0 | 1–7 pass; 8 negatives 0/0, straight .97/.58, **curved .02/.05 FAIL**; 9 pits 0/0, 6 ch cov .91–.99 IoU .56–.68 wr .64–1.45; 10 troughs 0/0, **4 ch cov .02–.12 IoU .01–.17 FAIL** | 0 limits1 (0/987), limits2 (0/966 + 0/68), limits4 (all 12 scenes) | unchanged rI gates; ±10 % sweep re-measured, accept/reject decisions identical (contrast estimator cells ±10 on o8 only) | 86,183 / 13,163 | .1527 / .2847 / .1104 | .1504 / .3643 / .1192 | 1,681 / 9,953 | .2487 (3,855/15,497) | 72.0 s sum isolated |

## Per-chart tune effect vs rI (target 17; `runs/axis_eval_rJ_final_tune.json`, `runs/rJ_final_tune.log`)

Decision outputs are bit-identical to rI on every chart (code unchanged): delta 0 cells,
intersection, axes, recall, corrected recall and no-label DRGARE on all 11.

| chart | cells | intersection | axes | recall | corrected recall | no-label DRGARE | s |
|---|---|---|---|---|---|---|---|
| au439145 | 21,620 | 3,855 | 16 | 0.2454 | 0.2454 | 62 | 24.8 |
| au5cpt01 | 772 | 198 | 1 | 0.0181 | 0.0000 | 0 | 1.0 |
| au5has01 | 3,406 | 32 | 7 | 0.6275 | 0.6275 | 984 | 1.9 |
| gr5qqk01 | 5,959 | 123 | 8 | 0.3808 | 0.3808 | 0 | 4.2 |
| jp44monc | 13,299 | 0 | 12 | 0.0000 | 0.0000 | 320 | 11.0 |
| jp54monc | 1,225 | 0 | 5 | 0.0000 | 0.0000 | 0 | 2.5 |
| no3b1208 | 12,055 | 4,106 | 8 | 0.3588 | 0.3588 | 0 | 9.7 |
| ru5ntl01 | 7,719 | 433 | 21 | 0.8295 | 0.8295 | 0 | 5.0 |
| us5balad | 5,918 | 3,681 | 4 | 0.9395 | 0.9395 | 0 | 4.8 |
| us5balae | 6,778 | 705 | 1 | 0.2922 | 0.2922 | 298 | 3.4 |
| us5balaf | 7,432 | 30 | 12 | 0.3659 | 0.3659 | 17 | 3.6 |
| **pooled** | **86,183** | **13,163** | — | **.2847** | **.3643** | **1,681 / 9,953** | **72.0** |

Contract clean on all 11 charts (0 validation errors, 0 stray cells, 0 cells over unsupported
axis, 0 axisless components); pooled IoU .1104, corrected P/R/IoU .1504/.3643/.1192, AU439145
DRGARE 2281 recall 3,855/15,497 = .2487; sum isolated runtime 72.0 s <= 300 s.

## Named cases (`runs/rJ_final_cases.log`)

FAIRWY 1698 recall 0.90 (axis18 coverage 0.91); FAIRWY 1697 0.42;
`ru5ntl01_axis9_real_1p6m` coverage 0.92; `ru5ntl01_axis1_artifact` coverage 0.00;
`ru5ntl01_axis21_shallow_wide` 0.00; ru5ntl01 21 axes / 7,719 cells. US5BALAD 4 axes / 5,918
cells: axis0 keep (margin 5.25 m, cov .91); axis1 partial accept (0.82 m, cov .56); axis8 partial
accept (0.60 m, cov .51); axis9 partial accept (0.61 m, cov .56); rejected/0 coverage: axis2
(0.34), axis3 (0.30), axis4 (insufficient/none 0.88), axis5 (0.32), axis6 (0.40), axis7 (0.12),
axis10 (0.16), axis11 (-0.03). Rule unchanged: a US5BALAD shallow low is kept only when a
source-constrained TIN section exceeds `T = 0.5 m + 1 % depth` and the class gates pass; partial
acceptance emits cells only on supported runs; margins above.

## Open controls and limit controls 1–10 (`runs/axis_eval_rJ_base_*.json`, `runs/rJ_final_cases.log`)

- axis_controls_open: straight_dx10 1 ax/2,656 IoU .92 cov .99; rot30 .85 1.00; bend .83 .95;
  branch 2 axes .80 cov 1.00/.97; straight_dx20_wide .89 .98; basin/flat 0/0.
- limits1: shallow_real 1 ax/933 IoU .68 cov .98 wr .73; flat_pit, pit_chain, wall_gap, quay_gap
  0/0; nan_strip 1 ax/2,504 IoU .87 cov .99, 0 cells on NaN and 0/987 NaN cells in strip.
- limits2: contour 1 ax/3,205 IoU .86 cov 1.00; flatpit_snd/pitchain 0/0; nanoblique 3 ax/1,766
  IoU .71 cov .99, 0/966 NaN cells (nan_check also 0/68 o2_contour).
- limits3: closed_smooth a4/a6/a11 and flat_long_snd 0/0; pocket 1 ax/2,630 IoU .87 cov .93;
  channel_to_basin 1 ax/2,052 IoU .62 cov 1.00.
- limits4: all 15 channels retained cov .94–1.00 IoU .61–.91; 0 cells on NaN in all 12 NaN scenes.
- limits5: all 7 no-channel scenes 0/0; dredged_open 1 ax/951 IoU .74 cov .94.
- limits6: all 8 no-channel scenes 0/0; both branch scenes keep both truth axes (cov .95–1.00,
  IoU .80/.79).
- limits7: all 3 channels cov 1.00, IoU .46/.53/.84, wr .83–.86.
- limits8: 3 negatives 0/0; straight channel 1 ax/1,078 cov .97 IoU .58 wr 1.03;
  **curved `o8_channel_noiso2_dx10` 1 ax/251 cov .02 IoU .05 FAIL** (under-observed table above).
- limits9: n21/n22/n23 pits 0/0; 6 channels 1 ax each cov .91–.99 IoU .56–.68 wr .64–1.45
  (p51 292 c .92/.61/.64; p52 645 .91/.63/.84; p53 692 .96/.68/.66; p54 846 .93/.56/1.45;
  p55 637 .99/.67/.78; p56 981 .97/.64/.64).
- limits10: trough_bent_flat_dx12 and trough_bent_smooth_dx10 0 axes / 0 cells; four bent
  channels 1 ax each but **cov .02–.12 IoU .01–.17 FAIL** (q1 1182 c, q2 1125, s 1291, tight 1065).

## Target 10 decision-margin table (re-measured; no new gate)

| gate / threshold | unit | threshold | closest open deciding scene | value | margin | ±10% invariance |
|---|---|---|---|---|---|---|
| P5 replacement `cdist > 1.0*med_w_c` | emitted bed widths | 1.0 | accepted closest `p54_snd_o9_dx19`; rejected closest `o4_flat_low_gap2_dx16` (also `shallow_real` .067) | 1.703 accepted; 0.446 rejected | +70.3 % / −55.4 % | 0.90/1.10: identical outputs on p51/p52/p54, shallow_real, 3 o4 flat_low, o8, n21/n22 |
| bed trough contrast `> 2*T_here` | m vs CATZOC A1 T | 2*T | accepted closest `p52_snd_o9_dx16` min 2.72 T | 2.72 T | +36 % | 1.8/2.2: all accept/reject outcomes identical; only cell counts change on o8 straight 1067/1087 and curved 255 |
| closed-pit end probe `CLOSED_END_REACH_W` | max(bed width, s_snd) | 4.0 | rejected `o8_capsule_noiso_a5_dx14` rim ~3.2 widths; open channels boundary/immediate or continuation >T | 3.2 vs 4.0 | 20 % inside reach | 3.6/4.4: identical outputs on all tested open scenes |
| closed-pit aspect `CLOSED_PIT_ASPECT_MAX` | supported length / median width | 14 | existing class bound; o8 pits 3.4–4.8 | 4.8 vs 14 | 66 % below | existing rH table retained |
| bed width level `W_BED_WIDTH_FRAC` (estimator, not accept/reject) | fraction of local peak anomaly | 0.80 | limit9 width ratios p51–p56 .64–1.45 | .64/.1.45 vs [.5,2.0] | +28 % / −27.5 % | ±10 % changes cells only, no axis decisions |

## Source-support census

The 11-chart census is unchanged from rF/rG (all tune outputs identical): inside control 1,142
sections (970 supported, 20 weak, 91 absent, 61 insufficient; 622 sounding-constrained, 320
bracket-constrained, 48 bridged; 73 significant unconstrained); outside control 7,006 sections
(5,246 supported, 380 weak, 875 absent, 505 insufficient; 5,094 sounding, 412 bracket, 120
bridged; 262 significant unconstrained). Where chart depth/isobaths do not constrain a channel the
standard rule keeps the section `insufficient` (no cells) and bridges only short gaps
<= 2*s_snd; missing-depth sections stay insufficient; NaN cells are never emitted.

Limit9 P5 census unchanged from rI (`runs/rI_final_census_limit9.log`): all sections supported
(sounding-anchored bed anomaly, 0 bridged/unconstrained); open-basin continuations are the
out-of-control anchored sections on p52/p55.

Limit10 emitted chord axes census (per-axis sections): `o10_bend_q1` 172 sections = 109
supported / 32 weak / 31 absent (10 sounding, 162 anchored); `q2` 148 = 98/20/30 (10 sounding,
138 anchored); `s` 159 = 113/27/19 (17 sounding, 142 anchored); `tight` 116 = 79/18/19 (11
sounding, 105 anchored). These statuses come from the broad Delaunay fan of the three anomalous
endpoint soundings, not from a local trough: independent `secStr` is 0.02–0.16 and the true
centreline has no resolved trough (table above). Where chart data truly do not constrain the
curved interior, the generator nevertheless emits the endpoint-chord axis with `anom > T`
supported status; that is the measured limitation recorded here rather than hidden.

## Rejected variants / causes

- Dijkstra residual-trough path through anomalous endpoints: follows the tent chord, 204–385 m
  median from truth vs 28–42 m tolerance on limit10; rejected (data absent).
- Dense-terrain feature columns as path cues: truth leak (not chart-derived) and still only 2–20 %
  of truth within 30 m; rejected.
- Resolved-trough gate on P5 supported status: deletes straight `o8_channel_noiso` positive and
  trims p54 with no coverage gain; rejected.
- No code change accepted; final remains rI.

## Written target status (honest)

| target | result | status |
|---|---|---|
| 1 cases | 1698 R .90; axis9 cov .92; artifact 0; US5BALAD rule decisions/margins reported | met |
| 2 open controls | all pass; basin/flat 0/0 | met |
| 3 limits1 | shallow_real IoU .68; 4 negatives 0/0; nan_strip 0/987 & 0 in strip | met |
| 4 tune regression | 86,183/13,163; P/R/IoU .1527/.2847/.1104; corrected .1504/.3643/.1192; DRGARE 1,681<=1,681; contract clean; 72.0 s<=300 | met |
| 5 limits2 | contour IoU .86; negatives 0/0; nanoblique IoU .71; 0/966 NaN | met |
| 6 class gates >=2 open scenes | rI method/table retained; no new gate | met |
| 7 limits3 | negatives 0/0; guards .87/.62 | met |
| 8 no earlier regression | controls 1–7 pass; tune identical; DRGARE 1,681 | met |
| 9 limits4 | all 15 retained cov>=.94 IoU>=.61; 0 NaN cells | met |
| 10 margins/±10% | table above; ±10 % accept/reject decisions identical; estimator cell deltas documented | met |
| 11/15 positives improve | open proxies unchanged (limit9 all pass; new rJ diagnostic proves limit10/o8-curved interior unobserved) | open proxies met |
| 12 limits5 | 7 negatives 0/0; dredged_open .74/.94 | met |
| 13 class-based gates >=T | all decisions use CATZOC A1 T or class aspect/2-width bounds; no depth quantile | met |
| 14 limits6 | 8 negatives 0/0; both branch scenes keep both truth axes | met |
| 16 limits7/limits8 | limits7 all kept; limits8 3 negatives 0/0, straight .97/.58; **curved `o8_channel_noiso2_dx10` FAIL cov .02 IoU .05** | **partial (measured limitation: trough absent from chart/TIN)** |
| 17 per-chart tune effect | table above: delta 0 every chart vs rI | met |
| 18 limits9 | all 6 cov .91–.99 IoU .56–.68 wr .64–1.45; 3 pits 0/0 | met |
| 19 limits10 | troughs 0/0; **4 bent channels cov .02–.12 IoU .01–.17 FAIL** | **FAIL (measured limitation: only 1–2 interior soundings, truth interior 226–674 m off chord, trough fraction 0.03–0.04)** |
| stretch AU 2281 R>=.30, pooled P>=.17 | AU R .2487, pooled P .1527 | missed |

## Limits / unresolved defects

- **Targets 16 (curved o8) and 19 (limit10 bent channels) are unresolvable from the supplied
  depths/isobaths.** The chart interior has 1–2 soundings and zero contour segments on limit10;
  `z_p1` is the Delaunay P1 of those chart soundings, so the TIN has no trough along the curve
  (median centre-minus-bank residual 0.00 m, trough fraction 0.00–0.04, truth 163–674 m from the
  endpoint chord, tolerance 28–42 m). Only a scene-specific bend prior, the control mask/truth
  manifest, or dense-terrain feature columns could recover these axes; all are forbidden. An
  honest negative result is reported; the chord-axis cells currently emitted there are the P5
  generator's endpoint interpolation, not depth-supported trough cells.
- The P5 generator activation and evidence semantics remain rI (contour-free charts replaced; no
  local-trough requirement on status) to keep straight `o8_channel_noiso` and limit9 passing.
- Existing rI limitations stay: detrended width calibrated on class geometry (.64–1.45 ratios),
  replacement guard uses conservative 1 emitted width, `0.02*z_rng` scene-wide significance term,
  hidden P5 channel with unrelated large closed contour loop falls back to standard ridge path.
- Stretch metrics missed (AU 2281 recall .2487, pooled precision .1527); no-label DRGARE remains
  exactly 1,681/9,953.

Final `axis_prototype.py` sha256: `0a03cbefdd99a2a4ebd892ede8e9535f6c338ab42b1821543c435a48154fe81c`.
