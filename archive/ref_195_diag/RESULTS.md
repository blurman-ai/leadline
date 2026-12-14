# t/195-solver-diag — convergence + scheduler-height leak (2026-12-11, bot73 agent)

Binary: master dc40ba2 + DIAG instrumentation (src/interpolate/tension_surface.cpp, env LL_DIAG / LL_DIAG_P1RESET).
Runner: diag/cell.sh (setarch -R, 6 GB cap), variant canonical, --densify-max-depth 0 --holdout 0.
Raw: diag/results.txt, diag/runs/*.log. recon = holdout recon_br_mean (lower better).

| variant | GR4APP12 | JP44MONC | US3EC08M |
|---|---:|---:|---:|
| ctl | 118.745 | 117.653 | 170.303 |
| pcg60 / pcg1000 / warm0 | 118.743 / 118.745 / 118.745 | 117.680 / 117.641 / 117.674 | 170.074 / 170.338 / 170.325 |
| p1r (free init := original-TIN P1) | 119.297 | 117.306 | 170.696 |
| warp (weight 0) | 119.866 | 117.791 | 166.138 |
| p1r_warp | 120.143 | 117.672 | 168.695 |
| soft1 / soft4 | 125.436 / 126.304 | 118.324 / 118.704 | 170.266 / 175.306 |
| nofc | 121.640 | 116.471 | 170.505 |
| nofc_warp | 122.378 | 116.600 | 169.765 |
| p1r_nofc | 121.390 | 115.994 | 170.350 |

effPower (guard;holdout): GR4 ctl 1.169;1.020 -> warp 1.200;1.064, p1r 1.199;1.060. JP44 ctl 1.344;1.310 -> p1r 1.412;1.356.
Audit nonP1 vs scheduler reference / vs true P1 (holdout): GR4 4090/3830, JP44 3488/3322, US3 3842/3812.
PCG: GR4 converged (rN/b ~1e-10); JP44/US3 not fully, but 60..1000 iterations move recon <=0.04 (JP44) / <=0.3 (US3).
nofc rows: rN/b meaningless (rhs ~ 0).

## Corpus: reference-from-originals contract (17 pairs x 4 variants, 68/68 cells, JOBS=1 after Legion freeze)

Binary: release built before the provenance-hash fix and diag refactor (heights identical; only the hash/diag output differ).
Summaries: diag/corpus/summary_{holdout,full,tune}.md. Holdout verdicts (frozen #154/#167 rule):

| variant | shape geomean | ci95 | better/worse of 7 | guard worst | rule |
|---|---:|---|---|---:|---|
| canonold (--no-tension-ref-originals) | 0.9667 | [0.9295,0.9952] | 5/2 | 1.0007 | MET |
| canonnew (default) | 0.9670 | [0.9313,0.9948] | 5/2 | 1.0007 | MET |
| canonnewwarp (+ --sched-profile-warp) | 0.9657 | [0.9328,0.9914] | 6/1 | 1.0005 | MET |

Per chart recon ratio to naive (old / new / new+warp): JP34 0.983/0.985/0.996, GR3 1.012/1.010/0.998,
GR4 0.869/0.873/0.880, AU43 1.002/1.001/1.001, US3 0.962/0.964/0.953, NO3 0.994/0.993/0.985, JP44 0.953/0.950/0.953.

## Truth-isobath axis (17 pairs x 4 variants, 68/68, JOBS=1) — diag/corpus_iso/, A/B table diag/corpus_iso/AB.md

Pooled A/B on points where the two surfaces differ (>1 cm), bracketed truth isobaths:
- canonold vs canonnew: n=15778, |err| 5.663 vs 5.611, closer 5459 vs 10319 (new contract closer point-wise).
- canonnew vs canonnewwarp: n=18180, |err| 5.259 vs 5.239, closer 9161 vs 9019 (no difference).
Naive tripwire fires for ALL variants (old too) on JP34x2, GR3_QQK08, GR4_V6K03, US3_BALAE. Per-level breakdown: errors
are systematic biases shared by naive and canonical (GR3 L30 -11 m, JP34 L20 -4.6 m, GR4 L50 +0.4..0.9 m): the truth
chart draws the same isobath elsewhere than the coarse chart. On levels the coarse chart also draws, the metric mostly
measures band-to-band cartographic disagreement, not interpolation -> instrument still contaminated.
Absent levels only (pure interpolation): moved points exist only on GR3 L30. GR3_QQK01: old 6.04 / new 6.29 / warp 5.52
vs naive 6.78; GR3_QQK08: all ~11.4 (= the -11 m chart bias).

## Chart disagreement separated (diag/zones.py -> corpus_iso/ZONES.md, DSAME.md, <pair>.dist.tsv)
dsame = truth isobath sample -> coarse contour of the same level; dany = -> nearest coarse contour of any level.
- Interior (dany > 200 m) is NOT interpolation-clean: median dsame 717 m (p90 >= 3 km cap). Truth and coarse place the
  same isobath hundreds of metres apart; errors ~7-8 m there are band-to-band disagreement for every variant.
- Pure interpolation (levels the coarse chart does not draw): only GR3 L30 has moved points; all variants ~10.5 m,
  naive 10.6 m, dominated by the -11 m chart bias.
- Charts agree (shared level, dsame < 50 m): canonnew vs naive mean|err| differs by 0.01-0.07 m, mixed per pair
  (canonical closer on 5 pairs, naive on 5). Only clear method signal: GR4APP12__GR5V6K03, 745 pts, canonical 1.122 vs
  naive 0.972 m — consistent with the known GR4 open-slope strip departure (pit census).
Conclusion: on this corpus the variants differ by cm-dm while the two chart bands disagree by metres / hundreds of
metres; real-chart truth isobaths cannot rank interpolation shape. Shape needs analytic fixtures (exact hidden truth)
plus localized real sites (GR4).

## GR4APP12__GR5V6K03 dig (diag/gr4dig/: sections s0-s2 across the coarse 50 m isobath, decomposition variants)
Defect box (L50, x 16.5-18 km, y 19.5-21.5 km, charts agree, 240 pts) mean|err|: naive 2.67, canonnew 3.09,
canonold 3.12, raw scheduler topo 3.09, fc0 2.94, pow1 3.08, resolution-only 3.22 -> not the solve, not FC, not effPower.
Section s0: naive carries a ~160-200 m flat terrace at exactly 50.00 m (face with three 50 m contour vertices);
canonical replaces it with a continuous slope 52->60 m through an inserted node (68.2 m).
86/240 box points sit on that terrace: naive err == 0 exactly there (canon 0.88). Excluding them: naive 4.17 vs canon 4.32.
Corpus-wide: 4357 of 20796 moved points (21%) are naive flat-terrace points with err == 0. Excluding them:
canonnew 6.132 vs naive 6.121, naive closer at 44% -> tripwire no longer fires.
Conclusion: the depth-at-truth-isobath metric rewards false terraces at the level (the defect class the project fights).
The GR4 "canonical worse than naive" signal is this instrument artefact, not a method defect. Fix: positional metric
(distance from each truth isobath point to the variant surface isobath of the same level, extracted at L+eps to
resolve terraces). The pit-census GR4 open-slope +10.5 m departure is a different site (19.3-19.9 km, 20.8-21.7 km).

## Positional truth-isobath corpus (diag/corpus_pos/, POS.md): distance truth isobath point -> variant isobath at L+1e-3
Pooled naive tripwire by zone: every variant closer than naive in every zone (agree<50: canonnew 351 vs naive 532 m).
Tripwire cells 11/103, mostly small n; the one large: US3EC08M__US5BALAF agree<50, 178 pts, canonical 884 vs naive 214 m (to dig).
canonold vs canonnew: new closer in agree<50 (496 vs 586 m, 4217 vs 1564 pts) and 50-300; old closer on absent levels (680 vs 753).
canonnew vs canonnewwarp: neutral where charts agree, warp worse where they disagree (896 vs 812).

## Local tuning on the hidden isobath (diag/tune/, tune.py, gr4.log, transfer.sh)
Same chart, hidden rung 100 m GR4APP12; objective = mean bracketed deviation in a 1x1 km window; coordinate descent, 207 runs.
Zone A (13-14 km, 2-3 km; canon 357, naive 168): best 36.1 (both dirs), dir1 fixed on hidden rung 63 pts: 356.7 -> 41.5 m.
  best: fc=1 tscale=10 power=1.7 fixed aniso=0 curv=-1 closed=8 thalweg=1 budget=16384 profile=off swidth=0.05.
  biggest steps: tscale 2.5->10 (-105), aniso (-103, later reverted to 0 through interaction), budget 4096->8192->16384 (-44,-3), profile off (-24).
Zone B (35-36, 41-42; canon 111, naive 106): best 107.0 (tscale=10 power=1.0 aniso=0 thalweg=2 swidth=0.3); dir1 105.7 -> 100.4. Solve parameters barely move it.
Cross-zone: bestA makes B worse (dir1 105.7 -> 118.2); bestB barely helps A (337).
Whole-chart recon/ref (m): GR4 base 119/123, bestA 111/108, bestB 114/117, naive 137/130.
  JP34NC8G base 348/376, bestA 334/348. JP44MONC base 117/95, bestA 129/91 (recon worse). GR3CFQQK base 139/74, bestA 139/71, naive 138/70 (tripwire: naive ~ canonical on GR3).

## Zone B (GR4 hidden 100 m, window 35-36 km x 41-42 km) dig — diag/zoneB/
Truth profile (full chart section s40): 50 m at s=300, 96 m at s=500, terrace 101-104 m to s=700 (soundings 93/105 there),
then gentle to 200 m. Hidden 100 m line at u~0.18 of a 1.6 km strip; recon all 82 dir-1 samples deeper-ward (cross +97 m).
Layer 1, scheduler (LL_SCHED_DIAG dump in src/densify.cpp): shoulder faces 50->93/105 are candidate_path but benefit 0
  (soundingBlendAlpha = 0 within max(0.25w,200 m)=397 m of a sounding -> height = P1), so never reached: all 4096 inserts
  have benefit > 0. Others rejected by spacing (0.15 x width = 238 m > face size). link 0.25 / budget 16k: still 0-1 nodes.
Layer 2, solver bug: zeroCurv mask = (navierContours || fcNormalWeight > 0) -> --no-tension-navier-contours dead at fc>0
  (bit-identical). Decoupled to navierContours only (defaults unchanged). The mask makes every contour a hinge: Delta z = 0
  at contour vertices, shallow-side slope (0.2-0.25) never reaches the shoulder.
Layer 3, harmonic share: tscale 0.5 -> B 196, 2.5 -> 156, 10 -> 102 (dense nodes).
Dense nodes (budget 200k, swidth 0.05), s40 z(400/500/600), 100 m crossing, B dir-1 dev:
  truth 73.5/96.3/101.3 @520 | base 59.2/73.4/88.8 @678 106 | dense hinge 62.8/76.3/88.1 @727 156 |
  dense no-hinge fc0 ts10 78.6/107/121 @473+loops 94 | dense no-hinge fc16 ts10 67.3/89.0/103.1 @570+loops 66.
Cross-chart (recon/ref m, hidden rung): base GR4 119/123 JP34 348/376 JP44 117/95 GR3 139/74
  dense hinge ts10: 94/106, 300/366, 110/82, 137/73  (all better, both directions; 5-6x wall, ~1 GB rss)
  dense no-hinge fc16 ts10: 171/109, 338/366, 135/88, 140/76 (recon worse: spurious loops, comps 12->21, 64->100)
  no-hinge globally = overshoot loops; hinge is wrong only where the profile really continues across the contour.

## Ablation of GR4 zone-A best (multi.py, all dir-1 samples capped 2 km, held-out = hidden rung outside 16 train windows)
held ratio vs defaults: bestA 0.951. Removing: tscale -> 0.996, budget -> 0.989, profile-off -> 0.988 (these carry it);
fc/power/curv/closed/thalweg ~neutral; aniso0 and swidth0.05 HURT held-out (removing them -> 0.940 / 0.928).

## Multi-zone tuning (diag/tune/multi/tune.log): 16 train windows on 4 charts, held-out = rest of each hidden rung
Measure: all dir-1 samples, capped 2 km; train = geomean of zone_mean/base, held = geomean over charts of held_mean/base.
Single additions to defaults (held): tscale10 0.984, profile-off 0.987, power1.7 0.996, budget16384 1.017 (WORSE alone).
Descent: fc0 -> tscale 20 (0.984) -> power 2.0 (0.982) -> budget 32768 (0.925: budget pays only with weak harmonic share)
  -> twidth 0.05 (train 0.824 -> 0.680, held 0.925 -> 0.920: mostly fitted to the train windows) -> power 1.7, aniso 3.
BEST fc0 tscale20 power1.7 aniso3 budget32768 twidth0.05: train 0.643, held 0.912
  (GR4 0.822, JP34 0.856, JP44 0.979, GR3 1.002 -> GR3 untouched by any parameter).
Train/held gap is large: most of the train gain is window-specific. Transferable core: low harmonic share + larger budget.
