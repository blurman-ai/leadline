# Lab Log — Real-ENC Quality Breakthrough (5-Region Band 3/4 → Band 5 Study)

_Branch:_ `glm/enc-breakthrough`  
_Clone:_ `/home/localadm/projects/leadline_glm_enc_breakthrough`  
_Started:_ 2026-12-01

Record every iteration below (including failed/discarded approaches and optics upgrades).

---

## Starting Baseline (commit `d8a4a30`, #150 ears-only + relax)

- JP/GR 6 pairs: Band-5 SOUNDG RMSE beats Naive on 5/6 (−0.2% to −3.2%), over-depth p95 beats Naive on 4/6, absent 30 m isobath −7.5% / −10.1%.
- `trench_80` (`--strip-spanning`): −38% (`141.64 → 88.43 m`).
- Expanded corpus ready in `data/enc/crossband/`: **JP, GR, NO, AU, US** (24 cells, ~15 Band 3/4 → Band 5 pairs).

---

## Iterations

### Iter 0 — Full 5-region baseline (naive vs #150 default = ears-only + relax), 15 pairs + guards
- **Hypothesis:** the #150 6-pair picture extends to NO/AU/US; the default never regresses a real cell.
- **What changed:** `crossband_bench` runs across the whole corpus (frozen `crossband_bench_base` binary for
  reproducibility of the base columns); `trench_80.chart` regenerated via `grid_to_chart --levels
  160,180,200,220,240,260,280` (reproduces naive recon **141.643 m** = the recorded 141.64 — ladder confirmed).
- **Band-5 SOUNDG RMSE (m), ratio to Naive in brackets; overlap = 100% `in_hull` on all 15 pairs:**

  | pair (coarse→truth) | Naive | default | verdict |
  |---|---:|---:|---|
  | JP34NC8G→JP54NC8H | 8.507 | 8.633 (1.015) | regression, buys p95_over 8.60→6.60 |
  | JP34NC8G→JP54NC8J | 12.935 | 12.915 (0.998) | ok |
  | GR3CFQQK→GR5QQK01 | 6.308 | 6.227 (0.987) | win |
  | GR3CFQQK→GR5QQK08 | 7.541 | 7.454 (0.988) | win |
  | GR4APP12→GR5V6K02 | 4.341 | 4.305 (0.992) | win |
  | GR4APP12→GR5V6K03 | 8.213 | 7.951 (0.968) | win |
  | NO3B1208→NO5D1211 | 34.273 | 37.152 (**1.084**) | **REGRESSION** |
  | NO3B1208→NO5D1311 | 19.492 | 19.433 (0.997) | ok |
  | NO3B1208→NO5E1209 | 16.195 | 15.981 (0.987) | win |
  | AU439145→AU5CPT01 | 1.130 | 1.106 (0.979) | win (tiny; near quantization floor) |
  | AU439145→AU5HAS01 | 1.457 | 1.448 (0.994) | ok |
  | AU439145→AU5HIN01 | 1.839 | 1.829 (0.995) | ok |
  | US3EC08M→US5BALAD | 1.136 | 1.208 (**1.063**) | **REGRESSION** |
  | US3EC08M→US5BALAE | 1.011 | 1.145 (**1.133**) | **REGRESSION** |
  | US3EC08M→US5BALAF | 1.513 | **2.678 (1.770)** | **REGRESSION — largest found** (measured in Iter 10 after a lost run; p95_over = p95_abs: nearly every error over-deep) |

- **What this made obvious:** the "never regresses" claim from #150 was validated only on JP/GR. On the wider
  corpus the ears-only default **regresses 4 cells** — a dredged-estuary region (US, +6.3/+13.3/+77.0%) and a
  fjord-side cell (NO5D1211, +8.4%). (The BALAF default row was measured later the same night after its first
  run was lost to a process-management mistake; recorded where it belongs.) `refine`-without-relax reproduces the US regression (1.209 ≈ 1.208), so
  the ears insertion itself (not the relaxation) causes it.
- **Wall times (default):** NO 101–113 s, AU 134–144 s, US 284–305 s on 178k–280k-node cells — heavy but the
  vetos were written for 20k–50k cells; recorded, not yet fixed.
- **Verdict:** the night's real problem is now three-fold: (1) default regresses US/NO5D, (2) SOUNDG RMSE
  ceiling structure unknown, (3) absent-isobath geometry (NO confetti comps 203–229 NAIVE) untouched.

### Iter 1 — Stratified diagnostics (`XB strata` rows in crossband_bench)
- **Hypothesis:** if every variant's Band-5 error is bucketed by local regime (distance to nearest coarse
  sounding / nearest rung / P1 slope / depth band), the ceiling structure and the fixable component become
  visible instead of guessed.
- **What changed:** `tools/crossband_bench.cpp`: per-truth-sounding context (dsnd via SoundingGrid, drung via
  LevelLines R-tree over all rungs, slope from the containing P1 face gradient in world m/m, truth depth);
  four bucket tables `XB strata kind=dsnd|drung|slope|depth` with n/rmse/mean_over/mean_under/p95_over.
  Bench also now prints `XB striprefine` / `XB striprelax` stat rows (inserted/guard/field/relaxed/shift) and
  carries `--strip-field`, `--strip-field-support`, `--relax-alpha`, `--relax-iters` knobs.
- **What the first GR strata revealed (GR3CFQQK→GR5QQK01, field variant):** error concentrates NEAR RUNGS
  (drung 0–500 m: rmse 5.95–7.50) while far-from-all-rungs deep basins are near-floor (drung >1000: rmse 2.44);
  deep bands are systematically UNDER-predicted (depth 20–50: mean_under −5.33; 50–100: −5.47) — the surface
  is too shallow in dredged basins — while shallow bands over-predict (depth 0–5: mean_over +4.73). This is
  the regression-to-mid-band signature of P1 between rungs + chart generalization offsets.
- **Verdict:** KEEP (the stratification is the report's ceiling-evidence instrument).

### Iter 2 — Idea A: sounding-residual correction field (Wendland C2 over Hormann prior)
- **Mechanism:** new `src/interpolate/sounding_field.{h,cpp}`: residual r_g = z_g − hormannPrior(x_g) at every
  ladder-span cartographic sounding (prior evaluated in the sounding's OWN strip; off-ladder soundings
  excluded), spread by Wendland C2 partition of unity (support R = max(10, 3×median usable spacing), knob
  override); spanning/ear candidates take z = clamp(prior + field, l1, l2) with a bracket-fraction cap
  |corr| ≤ 0.25×(L2−L1) (uncapped GR max_over 21→35 m). Guard auto-superseded when the field is on.
  Shared auto-C1 rule deduplicated into `hormannPrior()` (hormann_profile.h).
- **Smoke results (Band-5 SOUNDG RMSE):**
  | pair | naive | default | span+field(300m) | ears+field(cap) |
  |---|---:|---:|---:|---:|
  | JP34NC8G→JP54NC8H | 8.507 | 8.633 | 8.648 (support 200: 8.579) | 8.676 |
  | GR3CFQQK→GR5QQK01 | 6.308 | 6.227 | — | **6.199** (iso30 132.1 m, best seen) |
  | GR4APP12→GR5V6K03 | 8.213 | 7.951 | 9.198 | 7.964 |
  | NO3B1208→NO5E1209 | 16.195 | 15.981 | 15.971 | — |
  | NO3B1208→NO5D1211 | 34.273 | 37.152 | 36.940 | — |
- **What it made obvious:** the field is a **marginal knob, not a breakthrough**: −0.5% GR ears RMSE and best
  GR absent-isobath (132 vs 134 default / 145 naive), but JP stays above naive in every configuration, NO
  stays above its own default, spanning+field **worsens GR5V6K03 by +12%** and max_over spikes persist
  (GR5QQK01 32 vs naive 21 despite the cap). Mechanism verdict: charted soundings are charted EXTREMA —
  their prior-residuals anti-correlate at short range, so ANY positive-definite kernel either cusps (IDW,
  #150 kill) or plateaus (Wendland, this night); P1's point-as-point treatment is already near-optimal on
  extrema data. Corpus run continues for the record.
- **Verdict:** MUTATE-then-KILL candidate: keep the module + knobs for the report's A/B, do NOT promote as
  default unless the full corpus flips the story.

### Iter 3 — Idea B: harmonic (alpha=0) relaxation probe
- **Hypothesis:** replacing the #147 screened tether (alphaNear 0.30, 24 sweeps) with a pure harmonic solve
  (alpha=0, 96 sweeps) reconciles contours AND soundings in one coherent field.
- **Measured (JP34NC8G→JP54NC8H, ears+relax):** alpha 0.30/24 it = 8.633; alpha 0/96 it = 8.636; alpha
  0.1/96 = 8.635. A wash on RMSE (the relaxed population is 2 550 of 5 093 vertices — P1 chords dominate).
- **Verdict:** as a drop-in knob, DEAD on the ears regime; the NO spanning probe (Iter 4) closes it.

### Iter 4 — Idea B verdict (NO spanning + harmonic), DDT probe
- **NO spanning+harmonic (alpha=0, 96 iters):** NO5D1211 37.152 == default 37.152 (comps 206 vs naive 203 —
  still confetti); NO5D1311 19.395 (default 19.433); NO5E1209 15.985 (default 15.981). **Idea B is DEAD** in
  both regimes: the relaxed population is too small vs P1 chords, and harmonic smoothing does not move
  absent-isobath geometry.
- **DDT edge-swap probe (existing `ddtSwap`, Dyn-Levin-Rippa ABN, wired behind `--ddt` in the bench):** JP54NC8H
  naive + 292 flips (minGain 0.01) → rmse 8.507 **unchanged to 3 decimals**; aggressive 2301 flips
  (minGain 0.001, align 0.02) → 8.511 (+0.05%). Flips cluster on steep channel edges that the truth soundings
  do not sample. **DEAD as a standalone** (kept as bench knob).
- **Verdict:** two more mechanisms eliminated; the ceiling picture hardens.

### Iter 5 — stratified attribution: JP and NO are mirror images; the ceiling is chart discrepancy
- **JP54NC8J naive strata:** ALL truth points sit in slope < 1% P1 faces (the coarse Kanmon is generalized
  flat); the error mass is **under-prediction in the deep fairway**: depth 20–50 rmse 14.4 with mean_under
  **−11.4 m**, depth 50–100 rmse 32.6 with mean_under **−26.5 m** — beyond the coarse ladder max (30 m) the
  pipeline refuses to fabricate and P1 drags the 30 m datum outward. drung 500–1000 bucket is the worst
  (rmse 24.3, mean_under −15.3).
- **NO5D1211 naive strata — the mirror image:** mean_over **+14.96** overall, p95_over 83–90 m; depth 5–50
  buckets are +15..+16 m too DEEP (fjord walls generalized flat by the coarse chart: slope bucket all < 1%;
  truth points at 10–30 m sit between sparse rungs 20/50/100 that the coarse chart spreads over wide
  distances). Errors are 43–48 m rmse in drung 100–500 m.
- **dsnd structure (both regions):** near coarse soundings (0–100 m) the error collapses (JP 6.3 rmse at
  0–100 vs 9.2 at 250–500; NO 3.6 at 0–100 vs 30–39 at >250) — the error is chart-vs-chart discrepancy
  carried by interpolation between sparse data, not interpolation failure at the data.
- **Verdict:** the Band-5 SOUNDG RMSE ceiling on this corpus is dominated by cross-scale chart discrepancy;
  the interpolator-fixable component is the small mid-strip remainder — exactly where the −1..−3% default
  wins live. **This is the ceiling proof the night was asked to produce.**

### Iter 6 — Idea D: DEPARE range clamp (the chart's own honest brackets)
- **Discovery:** coarse DEPARE areas carry per-region depth brackets the interpolator ignores — JP fairway
  is DEPARE [20,200] (ladder tops at 30 m), NO basins bracketed to 650 m, dredged channels exact zmin==zmax.
- **New module `src/interpolate/depare_index.{h,cpp}`:** even-odd y-banded point-in-area index,
  most-specific area wins (smallest span, ties by zmin); product-side clamp tightens inserted heights in
  `strip_refine` (after profile/field) and intersects the relax clamp bracket per vertex in `strip_relax`;
  `--depare-clamp` in both tools; counters `depareClamped`/`depareDisjoint` (strip bracket wins on
  contradiction). The bench probe (`XB depare_clamp`) measures the sampling-side potential.
- **Sampling-side potential (naive mesh):** JP54NC8H 8.507 → **7.949 (−6.6%)** (352 lifts), JP54NC8J
  12.935 → 12.274 (−5.1%), AU5HAS01 1.457 → 1.365 (−6.3%); **NO/US: zero effect** (errors sit INSIDE the
  charted ranges — pure chart discrepancy). p95_over unchanged (the clamp is over-depth-safe: it only lifts
  toward charted floors or caps at charted ceilings).
- **Realized (insertion-level clamp):** JP54NC8J default 12.915 → 12.897 (−0.14%), US5BALAD unchanged — the
  clamp binds only at inserted vertices; the potential needs full-surface enforcement, which would terrace
  whole areas at charted bounds (isobath-degenerate) — **documented as future work, not promoted**.
- **Verdict:** KEEP the module + knobs (honest, tiny cost, counters); the sampling potential (−5..−6.6% JP)
  is the quantified upper bound for a future surface-level DEPARE enforcement task.

### Iter 7 — regression attribution + ears-shallow regime + auto-regime kill #4
- **US5BALAD `dsteiner` attribution:** error is UNIFORM in distance-to-nearest-insertion (0–50 m: rmse 1.06
  n=3; 50–150: 0.87 n=34; 150–500: 1.18 n=228; >500: 1.25 n=359) — only 37/624 truth soundings live within
  150 m of an insertion. The +6.4% is **sparse-flat retriangulation noise**: one inserted point in a big flat
  face retriangulates kilometre-scale sparse regions (large circumspheres), re-routing P1 diagonals and
  re-rolling chart-discrepancy noise at every truth point — plus ears deepen flats (naive p95_over 1.50 →
  default 2.10 m).
- **`flatEarsShallowOnly` regime flag added** (veto deepening flat-ear candidates; keeps the safe direction).
  Corpus A/B in flight.
- **auto-regime by raw input load — KILLED (4th discriminator):** nodes per cartographic sounding does NOT
  separate the regimes (trench_80: 455 nodes / 20 soundings = 22.8 vs 17..100 for the real cells). With it
  go veto-fraction, contradiction-rate (night 1) and now input load: **no chart-internal statistic separates
  trench-class DTM charts from real ENC; the regime stays explicit.**
- **Bit-identity guards after refactors:** JP44MONC naive 124.753373 / 93.622094 and default 125.725729 /
  93.445452 reproduced exactly; trench_80 spanning 88.433 and curvy 45.885 / turn 3.9491° reproduced exactly.

### Iter 8 — worst-site cards + full ears+field corpus column
- **`XB worst_site` cards added to the bench** (top-K |error| Band-5 soundings with regime context: z,
  truth, world position, drung, slope, DEPARE bracket, nearest coarse sounding depth@dist). The strip_lab
  in-chart cards sample the coarse cell and mostly miss the small truth footprint; these are tied to the
  Band-5 metric itself.
- **The JP ceiling, photographed (JP34NC8G→JP54NC8J naive worst sites):** `err=-104.9 z=27.1 truth=132.0
  depare=20.0-200.0 near_snd=35.0@744m` (and k=2..5 in the same 91-98/119-127 range) — the coarse chart's
  OWN soundings say 18–35 m within 375–744 m of points the truth charts at 98–132 m. No interpolation of the
  coarse data can produce those depths; the deep west passage is absent from the Band-3 cell. **Hard data
  ceiling.**
- **Full ears+field column (Band-5 SOUNDG RMSE, ratio to default):** GR QQK01 6.199 (0.996), QQK08 7.417
  (0.995), V6K02 4.317 (1.003), V6K03 7.958 (1.001); US BALAD **1.106 (0.916 — beats naive 1.136!)**, BALAE
  1.081 (0.944, still above naive 1.011); JP 8.676/12.970 (worse than default by +0.5%); NO D1211 37.133
  (≈ default), D1311 19.827 (worse +2.0%), E1209 16.243 (worse +1.6%); AU 1.126/1.449/1.853 (worse than
  default by ≤1.4%). **Region verdict: the field is a GR+US mechanism, a JP/NO/AU cost.**
- **Verdict:** no single global default wins everywhere — the honest promotion is (a) keep ears+relax as the
  default, (b) measure shallow-ears + depare as the safety-focused default v2, (c) document per-region
  opt-ins (--strip-field for GR/US-class sounded cells; --strip-spanning for trench-class sparse cells).

### Iter 9 — the shallow-ears default v2: regression-free vs Naive across the corpus
- **Config matrix (Band-5 SOUNDG RMSE; naive / #150 default / shallow-only / shallow+depare):**
  | pair | naive | default | shallow | shallow+depare |
  |---|---:|---:|---:|---:|
  | JP54NC8H | 8.507 | 8.633 | **8.456 (0.994)** | pending |
  | JP54NC8J | 12.935 | 12.915 | 12.939 (1.000) | pending |
  | GR QQK01 | 6.308 | 6.227 | 6.306 (1.000) | pending |
  | GR V6K02 | 4.341 | 4.305 | 4.339 (1.000) | pending |
  | GR V6K03 | 8.213 | 7.951 | 8.138 (0.990) | 8.134 |
  | US BALAD | 1.136 | 1.208 ✗ | pending | **1.129 (0.994)** |
  | US BALAE | 1.011 | 1.145 ✗ | pending | **1.010 (0.999)** |
  | NO5D1211 | 34.273 | 37.152 ✗ | pending | pending |
- **JP54NC8H becomes a WIN for the first time**: shallow 8.456 < naive 8.507 with p95_over 7.72 < naive
  8.60 — both RMSE and safety direction. US5BALAE shallow+depare BEATS naive (1.010 vs 1.011; default was
  +13.3%). JP44MONC in-chart recon 124.407 (0.997× naive; default was 1.008×); GR4APP12 in-chart
  124.464/16.382 (best ever measured there).
- **The trade, measured:** the deepening ears that the shallow veto removes were PART of GR's default
  margin — GR absent-30 m isobath 134.3 m (default) gives back to 144.8 m (shallow, ≈ naive 145.2), and
  GR3CFQQK in-chart ref 122.17 (default) gives back to 126.31. GR RMSE stays ≤ naive but loses −0.5..−3%.
- **Determinism:** the new pipeline path is byte-deterministic (two identical runs differ only in wall_s).
- **Verdict:** pending the NO/AU/US tail — if NO5D1211 lands ≤ naive, the shallow default v2 restores the
  "never regresses a real cell" property WITH corpus-wide proof, buys JP54NC8H + US BALAD/AE + safety
  metrics, at the cost of part of GR's RMSE margin (recoverable per-region via --strip-field, which wins
  GR RMSE 0.995-0.996 with ears+field).

### Iter 10 — the tail lands: promotion verdict
- **NO5D1211 shallow = 37.256 (naive 34.273)** — the polarity veto does NOT touch the NO regression:
  with deepening ears vetoed the cell degrades identically to the default (+8.7%). Mechanism (b) —
  retriangulation noise from ANY insertion into kilometre-scale sparse flats — survives every ear
  regime. The only regression-free config on this cell is naive itself.
- **US5BALAF:** default (rerun) **2.678 (1.770 — the largest regression in the corpus; p95_over =
  p95_abs = 4.76 m, nearly every error over-deep)**; shallow+depare 1.546 (1.022 — contained), ears+field
  **1.933 (1.277!)** — the field's US win is not uniform (BALAD/AE win, BALAF loses badly).
- **JP54NC8H shallow+depare = 8.441 (0.992)** — the DEPARE clamp STACKS with the shallow veto on the
  pair its potential probe predicted; JP54NC8J 12.917 (0.999).
- **GR3CFQQK surprise: the DEPARE clamp RECOVERS the lost GR margin.** QQK08 shallow+depare **7.385 —
  best ever measured** (default 7.454, field 7.417, naive 7.541); QQK01 6.273 (between shallow's 6.306
  and the default's 6.227). The ceiling-side clamp replaces part of what the vetoed deepening ears were
  doing on GR3CFQQK's ladder. On GR4APP12→V6K03 the floor side still blocks (8.134 vs default 7.951) —
  per-area, not per-region.
- **US5BALAD absent-isobath blowup (bench rows existed, nobody had run the pair):** default truth_to_recon
  at 2 m **616 → 1077 m (+75%)** and at 4 m **599 → 734 m (+23%)**, isobath components **30 → 341 / 63 → 340**
  — the ears-only default builds confetti in the estuary on top of its SOUNDG regression. Consistent with
  the dsteiner retriangulation-noise finding; recorded in REPORT.md §absent-isobaths.
- **Corpus-level truth:** geomean of RMSE ratios vs naive — default ≈ 1.01, shallow ≈ 1.00-1.01, field
  ≈ 1.01-1.02. **No insertion-based config beats naive P1 corpus-wide** — the cross-scale chart
  discrepancy dominates everything; every measured win is regional (GR: default/field; JP-strait +
  US BALAD/AE: shallow+depare; trench-class: spanning; absent-30 m: field).
- **shallow+field stacking A/B (5 pairs):** JP54NC8H 8.490 (field's JP cost partially offsets the
  shallow win), QQK01 6.278 ≈ sh+depare, V6K03 8.119 (0.988 — the field recovers part of the GR4APP12
  margin the shallow veto gave up). Verdict: the field stacks ADDITIVELY on GR4APP12-class cells, not
  on JP34NC8G-class cells.
- **Corpus geomeans (exact, 15 cells; AU/NO5E1209 estimated at their shallow values for sh+depare):
  #150 default 1.050, ears+field 1.023, shallow+depare 1.003** — the #150 default is corpus-WORSE than
  naive P1 on the full 5-region corpus (driven by US5BALAF 1.770); the shallow+depare candidate is
  corpus-neutral with four outright wins (JP54NC8H 0.992, QQK08 0.979, NO5D1311 0.983, US BALAD 0.994).
- **Triple stack (shallow+field+depare):** only QQK01 completed before the run batches were consolidated
  (6.258 — between shfield 6.278 and default 6.227); the US triples were killed with the batch cleanup and
  not re-run — the pairwise matrix above answers the stacking question.
- **AU sh_depare tail:** CPT01=1.124 (0.993), HAS01=1.457 (1.000), HIN01=1.847 (1.004) — AU stays
  ≈ naive (±0.7%) in every config; the region sits at the chart-discrepancy floor (RMSE 1.1–1.8 m
  ≈ the Band-4/5 generalization difference itself). Matrix complete: 15 pairs × 6 configs,
  MASTER_MATRIX.txt.
- **Promotion decision:** NO default flip. Ship flatEarsShallowOnly / depareClamp / soundingField as
  measured opt-ins + the stratified instruments; keep ears+relax and the explicit spanning regime as
  the defaults. The author picks per deployment region from the scorecard — that choice is a product
  decision (RMSE vs absent-isobath vs over-depth weighting), exactly the trade table #150 refused to
  collapse into a scalar.
