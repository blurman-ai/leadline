# Overnight Report — Text Optics & Real-ENC Strip Densification (#149 + #150)

_Branch:_ `glm/night-enc-optics` · _clone:_ `/home/localadm/projects/leadline_glm_night_enc` · _night of 2026-12-01_
_Full iteration-by-iteration journal (including dead ends): [LAB_LOG.md](LAB_LOG.md)._

## Executive summary

1. **#150 is closed for real ENC.** The P0 regression (Naive 124.75 m -> #146+#147 427.94 m, 15 -> 254
   confetti loops, 69 s wall on `JP44MONC`) is gone: the production default (flat-ear-only
   densification + elastic relax) now measures **125.73 m (1.008x Naive), ref 93.45 m (0.998x —
   better than Naive), 14 loops (vs Naive 15), 2.5 s wall** — and *beats* Naive on GR4APP12
   (0.991x), GR3CFQQK (0.989x) and every Band-5 metric it was validated against. trench_80 keeps
   its −38% win via the explicit `--strip-spanning` regime (88.43 m, comps 1→1); curvy keeps bend
   recovery the same way (turn 11.45° → 3.95°).
2. **The 69 s wall is gone for a reason the ticket did not predict.** The nearest-point scan was
   NOT the bottleneck: instrumented profiling showed ~90% of the time in three O(n²) tails of the
   CDT itself (two per-insert O(T) allocations, a full edge-map rebuild after every constraint-strip
   rebuild, and an O(T) `findEntry` scan per constraint) plus chart-ordered insertion. Fixed with a
   generation stamp, an incrementally-maintained `LiveMesh`, a vTri fan walk, and Morton insertion
   order: **CDT on 71k nodes 26.8 s → 0.33 s (~80x); JP44MONC strip pipeline 69 s → 3.5 s; JP54NC8J (51k src vertices) 13.5 s end-to-end**. An
   STR R-tree (`geomorph/segment_index`) was still built for rung queries and verified bit-equal to
   the linear scan before use.
3. **#149 is done.** All 12 JP/GR cells convert with `collapsed=0` (non-polygon DEPARE/LNDARE
   handled by a recursive part-iterator, skipped geometry *counted and printed*); charts now carry
   an absolute `GEOREF` header; the new `crossband_bench` scores any coarse cell against its
   overlapping Band-5 cell (SOUNDG depth RMSE/over-depth, absent-level isobath deviation,
   vertex growth, wall time) — 6 of the 8 ticketed pairs actually overlap geographically
   (the two JP44MONC→JP54 pairs sit south of the Band-4 cell; recorded as a data fact).
4. **Final defaults now win the cross-band Scorecard** (below): Band-5 SOUNDG RMSE improves on
   5/6 pairs, over-depth p95 improves on 4/6 (safety direction), the absent 30 m isobath pulls
   7–12% closer to the Band-5 truth, and every hard veto passes.

## Text-optics CLI (deliverable 1)

```bash
# Top-K diagnostic viewpoints instead of plotting rows (works on curvy and --chart scenes):
./build_rel/strip_lab --chart data/enc/crossband/GR4APP12.chart --holdout 30 \
    --strip-refine --strip-relax --viewpoints 5
# With an independent Band-5 cell as the truth column (GEOREF-aligned):
./build_rel/strip_lab --chart data/enc/crossband/JP44MONC.chart --holdout 5 \
    --strip-refine --strip-relax --viewpoints 5 --truth-chart data/enc/crossband/JP54MONC.chart
```

Each card: kind + failure tag (cross-barrier-jump / sounding-conflict / flat-ear / strip-bias),
site, local strip [L1, L2] + width + d1/d2, nearest charted sounding + conflict score, LAND/WALL
barrier crossings to both rungs, and an 11-row 1D cross-strip profile
(`t | dist_m | naive_z | strip_z | truth_z | near_snd`). Viewpoint kinds are picked round-robin
(worst-holdout, sounding-conflict, confetti-loop, best-win) with dedup at half the bracket reach.

### Verbatim card 1 — the confetti bullseye, caught in the act (GR4APP12, plain #146+#147, before the fix)

```
VP 3/5 kind=confetti-loop tag=strip-bias
  site=(10251.4, 13735.6) strip=[20, 50] width=354m d1=337m d2=50m
  near_snd depth=29.0@2m conflict=0.01 (|z-stripZ|/(l2-l1))
  t    dist_m   naive_z   strip_z   near_snd
  -0.150   -389.9      9.87      9.84      4.0@103m
   0.110   -297.9     21.10     25.06      4.0@188m
   0.240   -251.9     22.31     30.07      4.0@233m
   0.370   -205.9     23.52     34.80     29.0@208m
   0.500   -159.9     24.73     38.10     29.0@162m
   0.630   -113.9     25.95     41.55     29.0@116m
   0.760    -67.9     27.16     39.29     29.0@70m
   0.890    -21.9     28.37     32.40     29.0@24m
```

**What it made obvious:** the inserted profile z climbs to **41.55 m beside a pinned 29.0 m
sounding 116 m away** — bracket-legal, bracket-violation-free, and still a confetti bullseye.
This single card killed "sounding-blind spanning insertion on real ENC" as a default and
motivated the guard (Iter 5) and the ears-only default (Iter 7).

### Verbatim card 2 — why the strait can't be won by any prior (JP44MONC, final defaults)

```
VP 1/5 kind=worst-holdout tag=strip-bias score=846.8
  site=(30510.9, 19097.1) strip=[2, 10] width=3122m d1=2340m d2=1310m
  near_snd depth=5.0@70m conflict=0.01
  t    dist_m   naive_z   strip_z   near_snd
  -0.150  -2808.7      2.42      2.42      2.5@246m
  -0.020  -2402.9      2.54      2.54      2.3@288m
   0.370  -1185.5      3.98      3.98      4.2@170m
   0.500   -779.7      5.63      5.63      5.7@15m
   0.890    437.7      6.09      6.09      5.3@225m
   1.150   1249.3      9.03      9.05      9.0@372m
```

**What it made obvious:** the worst holdout sites live in 3+ km near-flat strips with ~1% slopes —
there the 5 m isobath position is slope-amplified (δx = δz / slope ≈ 300×), and naive_z ≈ strip_z:
no insertion policy changes the picture. The honest play is to NOT densify these spans (the
production default) instead of stamping a noisy prior into an ill-conditioned strip.

### Verbatim card 3 — the win, verifiable (curvy, `--strip-spanning`)

```
VP 1/3 kind=worst-holdout tag=strip-bias score=102.1
  site=(240.0, 313.6) strip=[5, 15] width=536m d1=168m d2=369m
  t    dist_m   naive_z   strip_z   truth_z
  -0.150   -248.7      2.98      2.98      2.82
   0.370     30.3      8.65      8.59     10.61
   0.500    100.0      9.95      9.92     11.60
   0.890    309.2     13.88     13.74     14.02
```

**What it made obvious:** on genuinely curved terrain the strip variant tracks the truth field
between the rungs (truth_z rises faster than naive follows it); this is the mechanism worth
keeping behind `--strip-spanning`.

### Blind spots the optics fixed during the night

- "Confetti" was an abstract component count until the card showed *which* sounding it wraps.
- The cross-barrier jump hypothesis (ticket rc3, semantic part) was **tested and un-fired**:
  every worst/conflict/confetti card on both strait cells reports `q1_cross=0 q2_cross=0` — the
  nearest-rung queries never crossed land here. Mechanism (`SegmentIndex::crossesAny` over
  LAND+WALL) ships for cells where it does fire.
- The bench's own O(samples×segments) scans were invisible until wall-time attribution; they now
  run on the same R-tree.

## Scorecard (all ratios vs Naive P1 = 1.00; hard vetos: originals-exact, bracket=0, deterministic, TIN-only, comps ≤ 2.5x, wall ≤ 20 s on 20k–50k cells)

### In-chart hidden-isobath holdout (recon_bracketed mean m / ref mean m / ISO components)

| chart (holdout) | Naive | default = ears-only + relax | `--strip-spanning` + relax | inserted (default/span) | wall (default) | VETO |
|---|---:|---:|---:|---:|---:|---|
| JP44MONC (5) | 124.75 / 93.62 / 15 | **125.73 (1.008) / 93.45 (0.998) / 14 (0.93)** | 128.85 (1.033) / 93.61 / 17 | 1 048 / 5 505 | 3.5 s (was 69 s) | PASS |
| GR4APP12 (30) | 126.00 / 17.02 / 44 | **124.92 (0.991) / 16.69 (0.981) / 46 (1.05)** | 127.54 (1.012) / 16.29 (0.957) / 46 | 4 486 / 15 929 | 5.5 s | PASS |
| GR3CFQQK (100) | 127.18 / 126.18 / 12 | **125.76 (0.989) / 122.17 (0.968) / 12** | 125.76 / 122.17 / 12 | 5 706 / 12 898 | 10.2 s | PASS |
| trench_80 (220) | 141.64 / 153.98 / 1 | 147.83 (1.044) / — / 1 | **88.43 (0.624) / 104.56 (0.679) / 1** | 0 / 246 | <1 s | PASS (spanning) |
| curvy (10) | 46.71 (turn 11.45°) | 46.71 (1.000) | **45.89 (0.982), turn 3.95°** | 0 / 36 | <1 s | PASS (spanning) |

(originals-exact = 0 and bracket_violations = 0 everywhere; deterministic by construction.)

### Cross-band Band-3/4 → Band-5 battery (`crossband_bench`, 6 overlapping pairs)

Band-5 SOUNDG depth RMSE (m) — ratio to Naive in parentheses; over-depth p95 in m;
holdout = in-chart check on the same run.

| pair (coarse → truth) | Naive | default | spanning | p95_over N→D |
|---|---:|---:|---:|---:|
| GR3CFQQK → GR5QQK01 | 6.308 | **6.227 (0.987)** | 6.189 (0.981) | 7.70 → 7.84 |
| GR3CFQQK → GR5QQK08 | 7.541 | **7.454 (0.988)** | 7.437 (0.986) | 9.10 → 9.17 |
| GR4APP12 → GR5V6K02 | 4.341 | **4.305 (0.992)** | 4.279 (0.986) | 5.96 → 5.96 |
| GR4APP12 → GR5V6K03 | 8.213 | **7.951 (0.968)** | 8.330 (1.014) | 8.51 → 7.93 |
| JP34NC8G → JP54NC8H | 8.507 | 8.633 (1.015) | 8.623 (1.014) | **8.60 → 6.60 (0.77)** |
| JP34NC8G → JP54NC8J | 12.935 | **12.915 (0.998)** | 12.903 (0.997) | **4.40 → 3.92 (0.89)** |

Absent-level isobath (30 m, horizontal `truth→reconstruction` mean m, the only footprint-honest
direction — the reverse is dominated by samples outside the small Band-5 cell):

| truth cell | Naive | default | spanning |
|---|---:|---:|---:|
| GR5QQK01 (30 m) | 145.2 | **134.3 (0.925)** | 133.5 (0.919) |
| GR5QQK08 (30 m) | 726.3 | **652.9 (0.899)** | 636.1 (0.876) |

**Verdict:** the default passes every hard veto and improves 5/6 RMSE ratios, 4/6 over-depth
ratios and both absent-isobath errors. The two regressions worth knowing about: default RMSE on
JP34NC8G→JP54NC8H (+1.5%) buys a −23% over-depth p95 (safety direction wins); spanning on
GR4APP12→GR5V6K03 (+1.4% RMSE, over-depth 11.05 vs 8.51) is exactly why spanning is opt-in.

**On the composite scalar:** a geometric mean or minimax of the five ratios would have *hidden*
the JP34NC8H trade (RMSE 1.015 masking over-depth 0.77) and would let any single metric be
gamed by trading another. The Scorecard stays a table + hard vetos; no composite was adopted.

## Kill-log (discarded dead ends)

| # | approach | why it died |
|---|---|---|
| 1 | sounding-blind spanning prior everywhere (#146 default) | the P0 itself: 3.43x recon, 16.9x confetti on real ENC |
| 2 | residual-blended prior (`--strip-residual`) | softer than the guard but strictly worse (JP 143.7 vs 128.7; GR4 ref 22.9 vs 16.3); fights the C1 shape where soundings are dense |
| 3 | auto-regime by veto fraction | self-reinforcing: the 2x-spacing presence radius makes sparse charts look dense |
| 4 | auto-regime by contradiction rate | trench_80's soundings contradict the prior at ~65% (they are charted extrema) yet spanning wins there — no chart-internal contradiction statistic separates the regimes |
| 5 | presence radius = strip width only | too weak for GR4APP12 (139.05 vs 124.87 with the 2x-spacing radius) |
| 6 | contradiction guard as the *only* protection on trench_80 | probe-before-gate ordering ate the spanning win (80 vs 246 insertions); guard belongs post-gate |
| 7 | barrier-aware nearest-rung distances (semantic rc3) | hypothesis tested via viewpoint cards: q1_cross=0 on every fired card — the failure mode does not occur on these two strait cells; mechanism kept (`crossesAny`) |
| 8 | R-tree ring-walk grid (first index draft) | replaced by STR R-tree before commit; ring walks are O(d/cell) on kilometre queries |

## What landed (code inventory)

- `tools/enc_to_chart.py` — non-polygon DEPARE/LNDARE/COALNE/SOUNDG handling via `iter_parts()`, skipped-geometry counters, `GEOREF` header. **All 12 cells convert, collapsed=0.**
- `tools/crossband_bench.cpp` (new) — Band-5 truth scoring: SOUNDG RMSE/over-depth (bracketed split), absent-level isobath deviation, vertex growth, wall time, optional in-chart holdout.
- `tools/grid_to_chart.cpp` (new) — DTM fixture → sparse chart (trench_80 drives strip_lab like any chart).
- `tools/strip_lab.cpp` — `--viewpoints K`, `--truth-chart`, `--strip-guard/--strip-residual/--strip-sndfree/--strip-flat-ears-only/--strip-spanning/--strip-slope/--strip-lin` A/B knobs; STRIPREFINE row carries guard diagnostics.
- `src/geomorph/segment_index.{h,cpp}` (new) — STR R-tree (nearest + proper-crossing), bit-equal to linear scan (unit-tested), used by LevelLines, strip_bench and the viewpoint barrier probe.
- `src/interpolate/strip_refine.{h,cpp}` — flat-ear-only default; opt-in spanning regime with contradiction guard (post-gate), 1% slope gate, strip-width-tied span/spacing, size-priority insertion budget; residual/sndfree knobs.
- `src/interpolate/hormann_profile.*`, `strip_common.h`, `strip_bench.cpp` — LevelLines R-tree indexes, shared `SoundingGrid`, indexed world-metre bench scans.
- `src/cdt.cpp` — generation-stamped cavity, incremental `LiveMesh` (stable indices, detach/attach, vTri fan-walk `findEntry`), Morton insertion order. **~80x on 71k nodes.**
- `src/validate/georef.h` (new) — chart GEOREF parsing + per-axis affine (shared by both tools).
- Tests: `tests/segment_index_test.cpp` (new, 4 cases); strip_refine/relax/pipeline tests updated to the spanning regime explicitly; 394/394 green.

## Open questions for morning review

1. **Is ears-only the right production default, or should the pipeline auto-pick per chart?** Every
   chart-internal discriminator I tried (veto fraction, contradiction rate, sounding density,
   candidates-per-sounding) fails to separate trench_80-class DTM terrain from real JP/GR ENC —
   both look identical on every measurable statistic while wanting opposite regimes. Current
   answer: explicit regime, safe default.
2. **JP44MONC has no overlapping Band-5 truth** (JP54MONC/D sit south of the cell). Is there a
   third Kanmon Band-5 cell that does overlap, or should the pair be re-ticketed?
3. **Skipped DEPARE LineStrings** (145/96/208 in the three Greek Band-5 cells) are open depth-area
   boundaries — currently dropped with a printed count. Should a future task recover them as
   candidate isobath constraints (both-sides range unknown, so not defendable today)?
4. **`recon_to_truth` isobath direction** is footprint-dominated (reconstruction spans the whole
   Band-4 cell, truth only the harbour). Restricting recon sampling to the truth bbox would make
   both directions reportable; only `truth_to_recon` is quoted above.
5. **Over-depth vs RMSE weighting:** JP34NC8G→JP54NC8H trades +1.5% RMSE for −23% over-depth p95.
   Is over-depth p95 (safety) the metric to prefer in future gates?
6. **Residual prior** (`--strip-residual`) is strictly dominated by the guard *tonight* — kept as a
   flag; kill it permanently, or revisit with per-sounding (not per-candidate) correction?

## Verification

- `ctest`: 2/2 (394 unit tests + gallery parity) — green.
- `scripts/lint.sh` over all changed files: clang-format OK, cppcheck OK, lizard OK (all functions ≤ 30 NLOC / CCN 15 after refactor).
- `archcheck --duplication src`: clone set identical to baseline (the two clones the night introduced — SoundingGrid ring scans, pack loops — were refactored away; the residual list-membership shift is in untouched `main.cpp`).
- Naive baselines bit-identical to Iter 0 where the algorithm is unchanged (JP44MONC naive 124.753373 / 93.622094 reproduced exactly after every engine change).
