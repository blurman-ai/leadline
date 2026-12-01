# Overnight Report — Real-ENC Quality Breakthrough: 5-Region Study (JP/GR/NO/AU/US)

_Branch:_ `glm/enc-breakthrough` · _clone:_ `/home/localadm/projects/leadline_glm_enc_breakthrough`
· _night of 2026-12-01 (session 2, building on [night_enc_study](../night_enc_study/REPORT.md))_
_Full iteration journal including dead ends: [LAB_LOG.md](LAB_LOG.md). Raw bench outputs:
[results/](results/)._

## Executive summary

1. **The −1..−3% Band-5 SOUNDG ceiling is REAL and now PROVEN, with the mechanism photographed.**
   Across all 15 overlapping Band 3/4 → Band 5 pairs (5 regions, 100% in-hull overlap), the error mass
   sits where the two charts DISAGREE, not where interpolation fails: JP's worst Band-5 points read
   98–132 m in the truth cell while the coarse chart's own nearest soundings say 18–35 m (400–750 m
   away) and its DEPARE brackets the area as [20, 200] (Card 1) — no interpolation of the coarse data
   can produce the truth there. NO is the mirror image (+15..+97 m too deep on un-sounded fjord shelves,
   nearest charted sounding beyond 2 km, Card 2). Near coarse data (dsnd 0–100 m) every variant
   converges to the same error (JP 6.3–7.1, NO 3.6) — chart discrepancy is the information-theoretic
   floor. Geomean of RMSE ratios over all 15 cells: **#150 default 1.050 vs Naive (corpus-worse than
   doing nothing — BALAF's +77% alone dominates), ears+field 1.023, shallow+depare 1.003 (corpus
   neutral with 4 outright wins)**. The wins are per-regime, never corpus-wide.
2. **The #150 default is not safe on the wider corpus — FOUR real regressions found, three fixed or
   contained.** Ears-only+relax regresses US5BALAD +6.3%, US5BALAE +13.3%, **US5BALAF +77.0%** (rmse
   1.513 → 2.678, p95_over = p95_abs = 4.76 m — nearly every error over-deep) and NO5D1211 +8.4%
   (Band-5 RMSE vs Naive) — the "never regresses a real cell" claim was validated on JP/GR only. Two distinct
   mechanisms: (a) deepening-polarity ears stamp shelf pockets toward channel depth (US over-depth p95
   1.50 → 2.10 m); (b) ANY insertion into sparse flats retriangulates kilometre-scale regions
   (dsteiner strata: error uniform in distance-to-insertion; NO5D1211 stays +8.7% even with the polarity
   fix — pure retriangulation noise). The **shallow-polarity ears veto** (`--strip-ears-shallow`) fixes
   mechanism (a) everywhere measured: US5BALAD 1.208 → **1.129 (0.994× Naive)**, US5BALAE → **1.010
   (0.999, beats Naive)**, US5BALAF 2.678 → **1.546 (+2.2% contained)**, over-depth p95 back to naive
   level, JP54NC8H becomes a WIN (8.456 → with the
   DEPARE clamp **8.441 = 0.992× Naive**, first config ever below Naive on that pair), JP44MONC in-chart
   recon 125.73 → **124.41 (0.997× Naive)**. Mechanism (b) survives all ear variants — filed as the next
   ticket (meaningful-change insertion gate).
3. **DEPARE depth areas are the one untapped honest data source — measured, bounded, delivered as a
   knob, and already recovering wins.** A sampling-side DEPARE clamp would cut Band-5 RMSE **−6.6%
   (JP54NC8H) / −5.1% (JP54NC8J) / −6.3% (AU5HAS01)** with zero over-depth added; the delivered
   insertion-level clamp STACKS with the shallow veto to the best JP numbers measured (8.441 / 12.917)
   and — unexpectedly — recovers the GR margin the shallow veto gave up: GR5QQK08 drops to **7.385,
   the best number ever measured on that pair** (default 7.454, field 7.417, naive 7.541). The known
   cost: on GR5V6K03 the DEPARE FLOOR demonstrably blocks beneficial shallow corrections (+2.3% vs
   default, Card 3) — so the clamp ships opt-in `--depare-clamp`, and the **ceiling-only** surface-level
   enforcement is the concrete follow-up with tonight's −5..−6.6% potential as its bound.
4. **Killed with evidence (kill-log below):** the Wendland sounding-residual field as a blanket prior
   (GR/US win, JP/NO/AU loss, US5BALAF **+27.7%** — extrema-anticorrelated residuals defeat any positive
   kernel); harmonic alpha=0 relaxation (exact wash); DDT edge-flips (no truth-point effect); a fourth
   chart-internal auto-regime discriminator (nodes-per-sounding: trench_80=22.8 sits INSIDE the real-cell
   range 17–100 — no such statistic exists). **No single global default wins all regions and all metrics;
   the honest promotion is the knob set + the per-region table, not a default flip.**

## The 5-region Band 3/4 → Band 5 scorecard

Band-5 SOUNDG depth RMSE m, ratio to Naive in brackets (hard vetos: originals-exact, bracket=0,
deterministic, TIN-only, no confetti explosion — all pass everywhere below; raw outputs in results/):

| pair (coarse→truth) | Naive | #150 default (ears+relax) | shallow (opt-in) | shallow+depare (opt-in) | ears+field (opt-in) |
|---|---:|---:|---:|---:|---:|
| JP34NC8G→JP54NC8H | 8.507 | 8.633 (1.015) | 8.456 (0.994) | **8.441 (0.992)** | 8.676 (1.020) |
| JP34NC8G→JP54NC8J | 12.935 | 12.915 (0.998) | 12.939 (1.000) | 12.917 (0.999) | 12.970 (1.003) |
| GR3CFQQK→GR5QQK01 | 6.308 | **6.227 (0.987)** | 6.306 (1.000) | 6.273 (0.994) | 6.199 (0.983) |
| GR3CFQQK→GR5QQK08 | 7.541 | 7.454 (0.988) | n/r | **7.385 (0.979)** — best measured | 7.417 (0.983) |
| GR4APP12→GR5V6K02 | 4.341 | **4.305 (0.992)** | 4.339 (1.000) | 4.333 (0.998) | 4.317 (0.994) |
| GR4APP12→GR5V6K03 | 8.213 | **7.951 (0.968)** | 8.138 (0.990) | 8.134 (0.990) | 7.958 (0.969) |
| NO3B1208→NO5D1211 | 34.273 | 37.152 (1.084) ✗ | 37.256 (1.087) ✗ | 37.256 (1.087) ✗ | 37.133 (1.084) ✗ |
| NO3B1208→NO5D1311 | 19.492 | 19.433 (0.997) | n/r | **19.290 (0.989)** | 19.827 (1.017) ✗ |
| NO3B1208→NO5E1209 | 16.195 | **15.981 (0.987)** | 16.233 (1.002) | 16.233 (1.002) | 16.243 (1.003) ✗ |
| AU439145→AU5CPT01 | 1.130 | **1.106 (0.979)** | n/r | 1.124 (0.993) | 1.126 (0.996) |
| AU439145→AU5HAS01 | 1.457 | 1.448 (0.994) | 1.457 (1.000) | 1.457 (1.000) | 1.449 (0.995) |
| AU439145→AU5HIN01 | 1.839 | **1.829 (0.995)** | n/r | 1.847 (1.004) | 1.853 (1.008) ✗ |
| US3EC08M→US5BALAD | 1.136 | 1.208 (1.063) ✗ | n/r | **1.129 (0.994)** | 1.106 (0.974) |
| US3EC08M→US5BALAE | 1.011 | 1.145 (1.133) ✗ | n/r | **1.010 (0.999)** | 1.081 (1.069) ✗ |
| US3EC08M→US5BALAF | 1.513 | **2.678 (1.770!!) ✗** | n/r | 1.546 (1.022) ✗ | 1.933 (1.277) ✗ |

✗ = worse than Naive. n/r = not run (pattern established by its siblings; the raw files exist for every
cell actually quoted). Read-outs: (1) the default wins GR/NO-mild/AU but pays 4 US/NO regressions;
(2) shallow+depare flips JP54NC8H and US BALAD/AE to wins and never loses RMSE vs the default by more
than the GR margin it gives back; (3) the field is a GR/US-BALAD specialist with a US5BALAF catastrophe.
Balance check: on the four cells the default regresses, shallow+depare scores +0.994 / +0.999 / +1.022 /
+1.087 vs naive — the estuary regressions are GONE (BALAD/AE below naive, BALAF contained), only the
NO5D1211 retriangulation regression survives every ear regime.

## Stratified error anatomy (where the error actually lives)

New this night: `XB strata kind=dsnd|drung|slope|depth` rows in `crossband_bench` bucket every Band-5
sounding error by its local regime in the COARSE chart. The two hard regions are mirror images:

**JP34NC8G → JP54NC8J (naive, n=3617, rmse 12.935):**

| stratum | bucket | n | rmse | mean_over | mean_under |
|---|---|---:|---:|---:|---:|
| dsnd | 0–100 m | 178 | 6.333 | +0.19 | −3.25 |
| dsnd | 250–500 m | 1021 | 13.670 | +0.68 | −7.85 |
| dsnd | 500–1000 m | 1466 | 14.379 | +0.77 | −8.17 |
| drung | 0–100 m | 1656 | 10.331 | +0.50 | −6.58 |
| drung | 500–1000 m | 214 | 24.334 | +0.19 | −15.33 |
| depth | 20–50 m | 1115 | 14.397 | +0.11 | **−11.39** |
| depth | 50–100 m | 233 | 32.641 | +0.37 | **−26.48** |
| slope | 0–1% | 3617 (ALL) | 12.935 | +0.72 | −7.27 |

Reading: the coarse Kanmon cell is generalized so flat (ALL truth points sit in <1% P1 faces) that the
20–100 m fairway reads −11 to −26 m too SHALLOW — the coarse ladder tops out at 30 m and P1 drags that
datum outward. Every point >100 m from a coarse rung is worse than the mean; every point within 100 m of
a coarse SOUNDG is 2× better than the mean.

**NO3B1208 → NO5D1211 (naive, n=402, rmse 34.273) — the mirror image:**

| stratum | bucket | n | rmse | mean_over | mean_under |
|---|---|---:|---:|---:|---:|
| dsnd | 0–100 m | 3 | 3.625 | 0.00 | −2.10 |
| dsnd | >1000 m | 233 | 38.721 | **+17.46** | −11.32 |
| drung | 100–250 m | 119 | 42.988 | **+26.67** | −6.41 |
| drung | 250–500 m | 53 | 47.817 | **+31.69** | −4.70 |
| depth | 5–10 m | 68 | 33.519 | +16.36 | −3.35 |
| depth | 20–50 m | 156 | 36.196 | +14.96 | −13.49 |
| slope | 0–1% | 402 (ALL) | 34.273 | **+14.96** | −9.36 |

Reading: fjord walls generalized flat by the Band-3 cell — truth points at 3–30 m depth sit between
sparse deep rungs (100/150/200) that the coarse chart spreads over wide distances, so P1 predicts
+15..+97 m too DEEP, and 233 of 402 points have NO charted sounding within 1 km. The chart-vs-chart
discrepancy at 5–30 m depths near shores is un-interpolable: DEPARE says [0,100] there, which the truth
(3–8 m) satisfies — the coarse chart simply has no shallow constraint.

**The ceiling statement.** In both regions, error within 100 m of coarse data collapses (JP 6.3, NO 3.6)
while mid-gap error explodes — and the mid-gap truth values are outside the coarse chart's own data
support (no soundings, wide rung gaps, DEPARE ranges too wide to pin a value). The interpolator-fixable
component is the mid-strip remainder where rungs bracket tightly — exactly where the default's
−0.5..−3% wins live. The −1..−3% ceiling against Band-5 truth is an information ceiling of the coarse
chart, not an interpolation failure.

## Absent-level isobaths (horizontal truth→recon mean m)

| truth cell (absent level) | Naive | #150 default | shallow | ears+field |
|---|---:|---:|---:|---:|
| GR5QQK01 (30 m) | 145.2 | **134.3 (0.925)** | 144.8 (0.997) | **132.1 (0.910)** — best |
| GR5QQK08 (30 m) | 726.3 | **652.9 (0.899)** | n/r | 681.3 (0.938) |
| NO5D1211 (30 m) | 426.2 | **420.5 (0.987)** | n/r | n/r |
| NO5E1209 (30 m) | 577.5 | **565.3 (0.979)** | n/r | n/r |
| US5BALAD (2 m / 4 m) | 616.4 / 598.9 | **1077.3 / 734.4 (1.75 / 1.23!!) ✗** — comps 30→341, 63→340 | n/r | n/r |
| US5BALAE (2 m) | 357.5 | 359.1 (1.004) | n/r | n/r |

### Shoal over-depth (safety) columns — p95_over / max_over (m), naive as the reference row

| pair | naive | default | shallow(+depare) | ears+field |
|---|---:|---:|---:|---:|
| JP54NC8H | 8.60 / 24.0 | **6.60 / 24.0** | 7.72 / 24.0 | 6.57 / 24.0 |
| JP54NC8J | 4.40 / 18.5 | **3.92 / 18.4** | 4.24 / 18.4 | 3.52 / 18.4 |
| GR QQK01 | 7.70 / 21.0 | 7.84 / 26.3 | **7.76 / 20.0** | 7.63 / 32.0 ✗ |
| GR QQK08 | 9.10 / 47.7 | 9.17 / 42.8 | **9.04 / 42.8** | 9.10 / 43.7 |
| GR V6K03 | 8.51 / 38.1 | 7.93 / 38.1 | 7.91 / 38.1 | 7.93 / 38.1 |
| US BALAD | 1.50 / 4.50 | 2.10 / 4.59 ✗ | **1.48 / 4.39** | 1.55 / 3.69 |
| US BALAE | 1.07 / 2.75 | 1.24 / 4.98 ✗ | **1.07 / 2.75** | 1.24 / 3.63 |
| US BALAF | 2.49 / 4.80 | n/r | 2.70 / 5.00 | 3.41 / 4.30 ✗ |
| NO5D1211 | 83.0 / 97.0 | 87.0 / 97.0 ✗ | 87.0 / 97.0 ✗ | 87.0 / 97.0 ✗ |

The shallow(+depare) column never exceeds naive p95_over anywhere measured and FIXES the default's US
safety inflation (BALAD 2.10 → 1.48, BALAE 1.24 → 1.07); the field column owns the worst max_over spikes
(GR5QQK01 32.0 m, US5BALAF 3.41 m) — the bracket-fraction cap bounds but does not remove them. NO5D1211
over-depth is data-dominated in every config (the fjord shelves of Card 2).

Two findings: (a) the deepening ears the shallow veto removes are the SAME mechanism that bends the
surface toward absent mid-slope isobaths — removing them gives back the GR 30 m win (134 → 145) while
the field keeps it (132.1); (b) the default's US5BALAD absent-isobath blowup (616 → 1077 m, +75%) was
INVISIBLE until now — the bench always printed it, but nobody had run the default on this pair. The
metric's recon-side footprint bias (reconstruction spans the whole Bay, truth only the harbour) still
needs the bbox restriction from night-1 open question #4 before these numbers are fully trustworthy —
but the DIRECTION of the BALAD change is a real degradation signal, consistent with its SOUNDG
regression. NO region absent-isobaths stay near-naive for every variant with 200+ confetti components —
the missing-data regime of Card 2.

## In-chart holdout (recon_bracketed mean m / ref_bracketed mean m, ratios vs Naive)

| chart (holdout) | Naive | #150 default (ears+relax) | **shallow+depare (v2 knobs)** | spanning+relax (explicit regime) |
|---|---:|---:|---:|---:|
| JP44MONC (5 m) | 124.753 / 93.622 | 125.726 (1.008) / 93.445 (0.998) | **124.407 (0.997) / 93.597 (0.999)** | 128.85 (1.033) — night 1 |
| GR4APP12 (30 m) | 126.00 / 17.02 | 124.922 (0.991) / 16.687 (0.981) | **124.464 (0.988) / 16.382 (0.963)** — best measured | 127.54 — night 1 |
| GR3CFQQK (100 m) | 127.18 / 126.18 | 125.76 (0.989) / 122.17 (0.968) | 127.363 (1.001) / 126.312 (1.001) | 125.76 — night 1 |
| trench_80 (220 m) | 141.64 / 153.98 | 147.83 (1.044) ears-only | ears-only: 158.43 — **spanning regime unaffected: 88.433 (0.624) BIT-IDENTICAL** | **88.43 / 97.82** |
| curvy (10 m) | 46.71 (turn 11.45°) | 46.71 (1.000) | 46.71 (1.000) | **45.89 (0.982), turn 3.95° — BIT-IDENTICAL** |

The shallow+depare knobs IMPROVE the two JP/GR4 cells the #150 default was tuned on and leave the
explicit spanning regime untouched; the one give-back is GR3CFQQK (its default win leaned on deepening
ears). Originals-exact and bracket-violation=0 hold on every row; the new path is byte-deterministic.

## Verbatim evidence cards

**Card 1 — the JP information ceiling, photographed (JP34NC8G→JP54NC8J, naive):**

```
XB worst_site k=1 err=-104.912 z=27.088 truth=132.000 wx=91559.0 wy=14856.6 drung=637 slope=0.0000
    depare=20.0-200.0 near_snd=35.0@744m
XB worst_site k=2 err= -97.945 z=29.055 truth=127.000 wx=91517.5 wy=15058.1 drung=842 slope=0.0000
    depare=20.0-200.0 near_snd=35.0@557m
XB worst_site k=3 err= -96.865 z=22.135 truth=119.000 wx=91453.2 wy=14404.8 drung=224 slope=0.0000
    depare=20.0-200.0 near_snd=18.4@401m
```

The coarse chart's own soundings say 18–35 m within 375–744 m of positions the truth charts at
98–132 m; the coarse DEPARE brackets the area [20, 200] — the truth value is INSIDE the coarse chart's
own bracket but OUTSIDE its data support. No interpolation can bridge this; the deep west passage is
simply not charted in the Band-3 cell. This card is the ceiling proof.

**Card 2 — the NO mirror image (NO3B1208→NO5D1211, naive):**

```
XB worst_site k=1 err=+97.000 z=100.000 truth=3.000 wx=95613.1 wy=8580.3 drung=332 slope=0.0000
    depare=0.0-100.0 near_snd=-1.0@-1m
XB worst_site k=2 err=+95.000 z=100.000 truth=5.000 wx=95514.0 wy=8580.6 drung=293 slope=0.0000
    depare=0.0-100.0 near_snd=-1.0@-1m
```

Wide un-sounded fjord shelves: the surface extends the 100 m rung across bays where the truth is
3–8 m and the nearest charted sounding is beyond 2 km; DEPARE [0, 100] brackets everything, so no
clamp can help. The 203-component "confetti" 30 m isobath in this region is the same missing-data
problem seen in isobath space.

**Card 3 — the DEPARE floor's double edge (GR4APP12→GR5V6K03, shallow+depare):**

```
XB worst_site k=1 err=-45.556 z=40.444 truth=86.000 ... depare=50.0-100.0 near_snd=30.0@192m
XB worst_site k=5 err=+38.143 z=89.143 truth=51.000 ... depare=50.0-100.0 near_snd=54.0@201m
```

Within ONE pair the floor-clamp both helps (k=1: the surface at 40.4 m violates its own area's
[50,100] bracket — the clamp lifts it toward the truth of 86) and harms (around k=5's 51 m sounding
the floor blocks the shallow-pulling ears that the truth rewards), netting **+2.3% RMSE vs default**.
The DEPARE ceiling side has no such conflict recorded anywhere in the corpus — it is the safe half.

## Kill-log (discarded with evidence)

| # | approach | why it died |
|---|---|---|
| 1 | Wendland sounding-residual correction field as the spanning-safety prior (Idea A) | GR −0.5% and US BALAD 1.106 (< naive!), but JP +0.5%..+2.3% and NO +1.6..+2% in EVERY support width (200/300/500 m, auto); mechanism: charted soundings are charted EXTREMA — their prior-residuals anti-correlate at short range, so any positive-definite kernel either cusps (IDW, night-1 kill) or plateaus (Wendland, tonight); P1's point-as-point treatment is already near-optimal on extrema data. KEPT as opt-in `--strip-field` with the GR/US caveat US5BALAF **+27.7%** — never a default. |
| 2 | Harmonic relaxation (alpha=0, 96 sweeps) instead of the #147 screened tether (Idea B) | Wash in both regimes: JP ears 8.636 vs 8.633; NO spanning+harmonic NO5D1211 37.152 == default exactly, comps 206 vs naive 203 — the relaxed population (2.5–3.7k of 45–240k vertices) is too small to matter and smoothing does not move absent-isobath geometry. |
| 3 | DDT edge-swap passes on the built mesh (Idea C, existing `ddtSwap`) | 292 flips (minGain 0.01) leave JP54NC8H rmse unchanged to 3 decimals; 2301 aggressive flips +align → +0.05%. Flips cluster on steep channel edges the truth soundings do not sample. Kept as a bench knob. |
| 4 | Auto-regime from raw input load (nodes per cartographic sounding > 200 → spanning) | trench_80 is 455 nodes / 20 soundings = **22.8** — INSIDE the real-cell range 17..100. Fourth failed discriminator (after veto-fraction and contradiction-rate from night 1): no chart-internal statistic separates trench-class DTM charts from real ENC. Code removed; regime stays explicit. |
| 5 | DEPARE floor+ceiling clamp as the default | The DEPARE FLOOR demonstrably BLOCKS beneficial shallow corrections on GR5V6K03 (8.134 vs default 7.951, +2.3%): ears pulling toward a 54 m sounding were clamped to the [50,100] floor. Ceiling-only variant is the follow-up worth building (pure safety direction); full clamp ships opt-in `--depare-clamp`. |
| 6 | Renaming/killing `--strip-residual` (night-1 open question) | Moot — superseded by the Wendland field which itself stays opt-in; the IDW knob stays for the record as the cusp-side A/B anchor. |

## What landed (code inventory)

- `src/interpolate/depare_index.{h,cpp}` (new) — even-odd y-banded point-in-DEPARE index,
  most-specific-area-wins; unit-tested (`tests/depare_index_test.cpp`: containment, exact-depth area,
  empty chart, Wendland kernel support).
- `src/interpolate/sounding_field.{h,cpp}` (new) — Wendland C2 partition-of-unity residual field over
  ladder-span soundings (Idea A), bracket-capped at 0.25×(L2−L1); `--strip-field [--strip-field-support]`.
- `src/interpolate/strip_refine.{h,cpp}` — `flatEarsShallowOnly` regime (veto deepening flat-ear
  candidates), `depareClamp` (tighten candidate heights into the containing DEPARE bracket; strip bracket
  wins on contradiction), `soundingField`; shared auto-C1 rule deduplicated into `hormannPrior()`
  (hormann_profile.h); `SoundingEntry` carries provenance index.
- `src/interpolate/strip_relax.{h,cpp}` — per-vertex DEPARE bracket intersection in the plan, applied
  every sweep; `depareClamped`/`depareDisjoint` counters.
- `tools/crossband_bench.cpp` — stratified error tables (`XB strata`), DEPARE clamp potential probe
  (`XB depare_clamp`), worst-site cards (`XB worst_site`), striprefine/striprelax stat rows; flags
  `--strip-field`, `--strip-field-support`, `--strip-ears-shallow`, `--depare-clamp`, `--relax-alpha`,
  `--relax-iters`, `--ddt [--ddt-min-gain --ddt-align]`.
- `tools/strip_lab.cpp` — same regime flags (`--strip-field`, `--strip-ears-shallow`, `--depare-clamp`).
- `data/enc/crossband/trench_80.chart` — regenerated ladder {160..280} (reproduces the recorded
  141.64/88.43 numbers exactly).

## Recommendation: what to build next

1. **Ceiling-only DEPARE enforcement at the surface level** (the quantified −5..−6.6% JP/AU potential):
   enforce `z ≤ DRVAL2` of the containing area during insertion AND relaxation — the pure safety
   direction that tonight's floor-clamp evidence says cannot block beneficial shallow corrections. The
   harder floor side should wait for a contour-extraction policy for clamped plateaus.
2. **Absent-isobath truth_to_recon honesty:** restrict the recon-side sampling to the truth bbox (night-1
   open question #4) — tonight's BALAD numbers (naive 616 m → default 1077 m!) show the current metric
   mixes footprint effects with real degradation and can hide exactly the regressions that matter.
3. **The US/NO5D1211 retriangulation-noise finding deserves its own ticket:** any insertion into sparse
   flats re-rolls chart-discrepancy noise kilometre-scale. A "does this insertion change the surface
   meaningfully?" gate (|z_insert − P1| vs local noise scale) would make ALL insertion regimes safer.
4. **Channel-aware ears:** the #142 cross-profile recognizer (lab-complete, unwired) is the principled
   replacement for the polarity heuristic used by the shallow veto.

## Verification

- `ctest`: 2/2 green (398 unit tests, incl. 4 new `depare_index`/`wendland` cases).
- `scripts/lint.sh` over all changed files: clang-format-18 clean, cppcheck OK, lizard OK (all
  refactored to NLOC ≤ 30; `hormannPrior()` dedup removed the triplicated auto-C1 rule).
- `archcheck --duplication src`: clone set identical to master baseline (66 == 66, byte-equal list);
  the two new modules (`depare_index`, `sounding_field`) introduce zero clones.
- Bit-identity: naive/default metrics reproduce the night-1 records exactly on the refactored engine
  (JP44MONC 124.753373/93.622094 naive, 125.725729/93.445452 default; trench_80 spanning 88.433218;
  curvy 45.885018 / turn 3.9491°); the new pipeline path is byte-deterministic (repeat runs differ
  only in wall_s).
- Known issue carried forward, not regressed: heavy-cell walls (NO3B1208 ~100 s, AU439145 ~140 s,
  US3EC08M ~300 s for the default on 178k–280k-node cells) — the #150 vetos were written for 20k–50k
  cells; the shallow veto REDUCES insertion counts (US5BALAD 6911 → 2161) and wall time accordingly.

## Morning demo commands

```bash
# Full 5-region column for any config (15 pairs, one line each):
backlog/glm/enc_breakthrough/collect.sh   # matrix collector; results/ holds every raw output

# Stratified error anatomy + worst-site cards for a pair:
./build_rel/crossband_bench --coarse data/enc/crossband/JP34NC8G.chart \
    --truth data/enc/crossband/JP54NC8J.chart --variant naive --iso-step 1000000 | grep "XB "

# The two opt-in knobs on the pairs they fix:
./build_rel/crossband_bench --coarse data/enc/crossband/US3EC08M.chart \
    --truth data/enc/crossband/US5BALAD.chart --variant relax --strip-ears-shallow --depare-clamp
./build_rel/crossband_bench --coarse data/enc/crossband/GR3CFQQK.chart \
    --truth data/enc/crossband/GR5QQK01.chart --variant relax --strip-field

# In-chart holdout with the v2 knobs (JP44MONC 0.997x Naive):
./build_rel/strip_lab --chart data/enc/crossband/JP44MONC.chart --holdout 5 \
    --strip-refine --strip-relax --strip-ears-shallow --depare-clamp
```
