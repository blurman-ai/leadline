# 127 — Self-similar SHAPE TRANSFER of the between-contour profile, validated on REAL charts

**Status:** **COMPLETED — NEGATIVE (whole transfer arc closed).** The author's self-similarity
hypothesis, taken through every form it could take (shape, roughness, normals, cross-scale-band), did
not survive contact with the data or the literature. Kill criteria met (§4.1 + §4.3); the extended
arc is §9. · **Author steer:** 2026-07-12 ("нужной кривизны нет в данных — идея в том, чтобы подобрать
кривизну по типа фрактальной упаковке того, что есть … перенос ФОРМЫ по самоподобию именно! … поставь
задачу по исследованию на картах") · **Start:** 2026-07-17 · **Closed:** 2026-07-18 · **Owner:** —

## 0. Verdict (read this first)

**There is no transferable between-contour shape to learn.** The `(t, znorm)` cloud on real charts is
a near-shotgun, and the systematic "learnable" departure from HSS's linear diagonal that the mechanism
appears to find is **an artifact of the learning procedure itself**, not a property of the seabed.

The task's own kill criteria fire:
- §4.1 (learnability): on US409860 the cross-contour fraction `t` explains **8–40 %** of `znorm`
  variance in the navigationally relevant strips (0–30 m), leaving a residual sd of **1.2–2.3 m** for
  the best-possible `g(t)`. For scale: on the `slope` class — the class a between-contour prior
  actually serves — `case1_cv` measures naive at **0.21 m** (US5CA13M and US5NY1CM alike). The best
  shape `t` can buy is 5–10× coarser than the estimator it was meant to improve. (Populations differ —
  CV scores at held-out sounding locations, the residual is over a strip's whole cloud — but the gap is
  an order of magnitude, not a comparison artifact.)
- §4.3 (held-out CV): under an honest strip assignment the learned `g(t)` is **worse** than the
  HSS-linear it was supposed to beat (+25.9 % / +31.9 % / +17.3 % on US409860's shallow strips).

**Bonus finding, and the reason this task was worth running:** the CV design specified in §4.3 would
have **confirmed** the artifact and reported a win (−15…−26 %). The trap is documented in §3 below —
it is the transferable lesson here, more than the negative itself.

The escarpment problem that motivated this (#123: CT overshoots the shelf-break knee by +1.7 m inside
a bare 29 m strip) is therefore **not** solvable by supplying curvature from a learned profile: the
information is not in `t`. The "curvature-confidence gate" this task claimed to supersede stands
un-superseded.

## 1. The промер (instrument built by this task)

`tools/profile_shape.cpp` (+ CMake registration) — the eye. Reuses `hormann_profile.h` (`d1/d2/l1/l2`
already exposed) and `buildLevelLines`; reads cartographic soundings ONLY (no truth, no CV leakage).

```
./build/debug/profile_shape <v1|v2|chart-path> [bins=5] [--geo] [--cv]
```

- default: per strip, the `(t, znorm)` cloud + per-`t`-bin spread of `znorm` (read against
  `kShotgunSd`=0.289, the sd of a pure shotgun) + the signed departure `dev` from the diagonal, plus
  the learnability headline (what fraction of `znorm` variance `t` explains, and the residual in
  metres).
- `--geo`: assign each sounding's strip **geometrically** instead of by its own depth — the censoring
  control (see §3).
- `--cv`: fold-5 held-out CV, learned `g(t)` vs HSS-linear, **per strip** and in metres, under BOTH
  assignments.
- `straddleDeg` / the `straddling` subset: the premise-check on `t` itself (are the two rungs actually
  on opposite sides of the sounding, or is `d1`/`d2` measuring to an unrelated isobath branch?).

stdout = columns (`S` cloud rows, `B` bin rows); stderr = the human readout.

## 2. What was measured (steps 1–3)

**Step 1 — learnability on real charts: FAILS.** US409860, strip-by-own-depth:

| strip | n | `t` explains | resid sd | (metres) |
|---|---|---|---|---|
| [0,5] | 157 | 8.0 % | 0.233 | 1.16 m |
| [5,10] | 194 | 16.0 % | 0.259 | 1.29 m |
| [10,20] | 344 | 34.5 % | 0.230 | 2.30 m |
| [20,30] | 295 | 39.5 % | 0.232 | 2.32 m |
| [30,50] | 739 | 63.2 % | 0.184 | 3.69 m |

Per-`t`-bin sd runs **0.15–0.28 against a 0.289 shotgun**. Restricting to the soundings that genuinely
straddle their two rungs (55–72 % of them) does **not** tighten the cloud — so the spread is not a
broken-`t` artifact, it is real local morphology that the cross-contour position cannot see.

Note `profile_shape` needs no mesh (contours + soundings only), so it runs on US409860, where
`case1_cv` cannot: that chart's CDT throws `crossing constraints unsupported (v1, single chart)`. The
estimator baseline above is therefore quoted from the charts whose mesh does build (US5CA13M,
US5NY1CM), not from US409860 itself. **That throw is not a v1 limitation** — nothing on a published
S-57 crosses, so the crossing is ours, made somewhere between the file and the CDT; taking the
message's self-description at face value was a mistake made in this task and caught by the author
(→ **#129**, JOURNEY 2026-07-17). It also means the charts we routinely measure on are self-selected
to the ones our ingest doesn't break.

v2 could not serve as the learnability pre-check the brief expected: its [20,30] strip — the very
escarpment — holds **exactly 1 sounding**, because the verification fixture is *designed* with a
sounding-free strip ([[verification-fixture-recoverable-by-design]]).

**Step 2 — shape vs linear: the departure is manufactured.** The mean curve does depart from the
diagonal, systematically and consistently across strips: `dev` is **positive at low `t`, negative at
high `t`** (strip [10,20]: +0.138, +0.095, +0.004, −0.146, −0.218). That is a flatter-than-linear
profile — and it looks exactly like the learnable signal the task hoped for. It is not. See §3.

**Step 3 — the CV, per strip, in metres** (fold 5, US409860 — the only chart with real sample size;
US456612 gives n=13…25 per strip and disagrees with itself between modes):

| strip | by own depth (as specified) | by geometry (honest) |
|---|---|---|
| [0,5] | **−25.9 %** | **+25.9 %** |
| [5,10] | −3.8 % | +31.9 % |
| [10,20] | **−15.2 %** | +1.5 % |
| [20,30] | −1.8 % | −6.9 % |
| [30,50] | −2.6 % | +17.3 % |

The win **flips to a loss** when the censoring is removed. And `g` is worse than linear on ~50 % of
individual points *even in the rows where it wins on the mean* — per-point it is a coin flip.

**Step 4 — cross-chart transfer: moot.** There is no `g` worth transferring; and `g` is not even
self-consistent within one chart across assignments.

## 3. The trap (the real deliverable)

The mechanism, exactly as specified in the original §2, assigns each training sounding to the strip
that brackets **its own depth** (`hormannAtDepth(ll, s.pos, s.depth)`). That forces
`znorm = (depth−l1)/(l2−l1)` into `[0,1]` **by construction**. So near the shallow rung only soundings
*deeper* than `l1` survive into the strip (shallower ones are booked to the strip below), and near the
deep rung only *shallower* ones — a one-sided truncation at each end. It pushes the observed mean up
at low `t` and down at high `t`: a flatter-than-diagonal curve, out of nothing.

Proof that nothing else is needed to explain it — a pure-math simulation with **no geometry at all**,
where the profile is *exactly linear* (`znorm = t + N(0, σ)`, σ=0.23 as measured) and the only thing
applied is the strip-by-own-depth censoring:

```
truth is EXACTLY linear (znorm = t + noise); only censoring applied
  t-bin        n      mean z   mean t     dev
  [0.0,0.2)   264794   0.230    0.108   +0.122
  [0.2,0.4)   358392   0.346    0.303   +0.044
  [0.4,0.6)   386131   0.500    0.500   +0.000
  [0.6,0.8)   358932   0.654    0.697   -0.043
  [0.8,1.0)   265187   0.770    0.892   -0.123
```

versus measured on US409860 [10,20]: **+0.138, +0.095, +0.004, −0.146, −0.218**. Same sign structure,
same magnitude. A seabed with *no shape whatsoever* reproduces the "shape" the method would have
learned. (Independently: under `--geo` the monotone `dev` signature collapses to noise —
+0.031, +0.078, −0.006, +0.193, −0.073.)

**Why the specified CV would not have caught it:** train and test soundings are censored *identically*,
so `g` — being the censored cloud's own conditional mean — necessarily predicts censored held-out
soundings better than the diagonal does. The CV measures the artifact and calls it a win. The only
honest test is to fix the strip **without consulting the depth**, because that is all production can do
at a bare query (`point_probe.cpp` uses `zRef = naive TIN read`, never the truth — it has none there).
Under that assignment `g` loses.

## 4. Honest limits of this finding

- **What is refuted:** the mechanism as specified — learn `g(t)` from cartographic soundings, transfer
  it to bare strips of the same level-pair. It fails on real charts, for a structural reason.
- **What is NOT refuted:** seabed self-affinity as such. Fractal roughness is a statement about
  *roughness statistics*, not about a deterministic profile being recoverable from `t` — and the
  original §1 scope note already conceded roughness synthesis raises RMSE rather than lowering it.
  This task measured the deterministic-shape claim only.
- **Sounding selection bias is real and works against the method, not for it:** cartographic soundings
  mark hazards/extrema, so the cloud they form is *more* scattered than a dense survey's would be. But
  the method as proposed learns from exactly those soundings — so this is a property of the mechanism,
  not an excuse for it. (Same mechanism the 091 wiki entry already records: "held-out soundings sit at
  cartographic EXTREMA; a between-contour profile … cannot predict the very excursions soundings
  encode".)
- **`geoStrip` is a diagnostic, not production geometry.** Its max-straddle heuristic mis-assigns in
  two-bank channel geometry (nearest-`l1` and nearest-`l2` land on opposite banks → `znorm` up to 15.6
  in strip [20,30]). So the *absolute* `--geo` numbers are contaminated; the conclusion rests on the
  simulation in §3 and on the direction of the flip, not on those magnitudes.

## 5. What this closes and what it points at

- HSS's linear diagonal **is already the correct conditional mean** between contours. There is no bias
  left in it for a learned shape to remove; what remains is variance that `t` cannot see. This
  strengthens, rather than weakens, the existing ALGO_WIKI verdict (ADOPT-AS-PRIOR / never as a
  sounding-blind composite).
- The #123 escarpment overshoot needs a different lever. Supplying curvature by profile transfer is
  dead; the curvature-confidence gate (route CT off where curvature is unanchored) is back on the
  table as the cheap honest option.
- **Reusable:** `profile_shape --cv`'s two-assignment pattern is the general guard against this class
  of trap — whenever a prior is *learned* using a quantity the query will not have, score it under an
  assignment that does not consult it.

## 6. Changed files

- `tools/profile_shape.cpp` (new) — the eye described in §1.
- `CMakeLists.txt` — one registration block.
- No production/pipeline code touched; nothing to gate visually (no surface was changed).

## Re-baseline on the one-to-one grid (#133, 2026-07-18)

Both findings reproduce on the native-integer grid — the transfer being one-to-one, the (t, znorm) cloud is
the same seabed, so the verdict is unchanged:

- **Learnability, shallow strips** [0,5]/[5,10]/[10,20]/[20,30] on US409860: t explains **6.9 / 16.0 / 34.5 /
  39.5 %** of znorm variance (was "8–40 %"). Still a near-shotgun cloud where the estimator serves — no
  transferable shape. (Deep strips climb to 63–78 %, as before, but those are not where curvature must be
  invented.)
- **Estimator baseline**: `case1_cv` slope-stratum naive = **0.2095 m** (US5CA13M), **0.2112 m** (US5NY1CM) —
  the "0.21 m" of §4.2, reproduced exactly.

**Caveat now RESOLVED (#129/#133).** §4.2 had to quote the estimator baseline from US5CA13M/US5NY1CM because
"US409860's CDT throws crossing constraints". That throw was the #129 quantization bug; on the one-to-one
grid US409860 builds a 45 205-vertex mesh, and `case1_cv` runs on it directly: bank naive 7.87 / geo 8.21,
pit 10.97 / 10.82, slope 0.26 / 0.71, ALL naive 8.13 / geo 8.24. So the chart #127 was specified on now
carries its own estimator numbers, not borrowed ones.

## 9. The extended arc (#127b) — every OTHER form of the transfer idea, also closed

Once shape transfer (§0–§8) failed, the hypothesis was pursued through every remaining form it could
take, so the negative is a real dead-end and not a straw man. Each was measured on our own data or
settled by primary literature. All instruments are lab-only; production (`geomorphDepthAt`/stage4)
was never touched.

### 9.1 Roughness synthesis — PROVEN to raise error
Not a measurement but a theorem (`docs/refs/EXEMPLAR_FRACTAL_TRANSFER_DIGEST.md` §A):
`MSE_s = 2·σ²_k` (Marcotte-Allard 2018; Chilès-Delfiner 2012). Adding correctly-covarianced roughness
to the best estimate exactly **doubles** the error variance (+41% RMSE), for any covariance model.
Corroborated by every terrain-synthesis paper (Argudo 2018: example-based amplification is **2–3×
worse than plain bicubic** vs real 2 m truth; SRGAN scores below bicubic). Legit use of roughness =
the confidence field only (BRIEF §0.5), never the depth value.

### 9.2 Transfer better NORMALS/gradients — doubly closed
Instrument `tools/normal_gap.cpp` (thin a dense real chart, its own dense TIN = truth, compare the
CT spline's per-vertex gradients). On **production-realistic** input (all charted contours kept — they
are immutable, the pipeline never drops them — only soundings thinned, `keepLevel=1`):
- normals are already **directionally near-perfect: median angle ≈0°, magnitude ratio 1.00**;
- residual = collapse-to-flat far from soundings (~9→24% as distance grows) = a sounding-DENSITY
  problem (the escarpment), not a normals one.
And the ceiling above that: Renka-Cline 1984's "true-derivatives ORACLE" — *perfect* gradients buy
≈half a digit on the mean and WORSEN the max error. So the direction is closed from both ends: there
is almost no normal error to recover, and even a perfect oracle wouldn't help the worst case.
(Correction logged: a first pass used `keepLevel=2`, dropping contours too, and over-stated the gap —
that measured the decimation, not the estimator. Skeptic check with all contours kept halved it.)

### 9.3 Cross scale-band transfer — no shared seabed in our corpus
Instrument `tools/scale_band_subset.py` (reads RAW ENC lon/lat, bypassing our per-chart-localized
`.chart` frame). The IHO "ladder" (S-4/S-67, Skopeliti 2020) predicts a coarse chart's soundings are a
subset of the fine chart's. Measured on every cross-band overlap we have: coastal(band-3) and
harbour(band-5) soundings sit over **disjoint water** (US3CA14M has 2801/2804 points in the open
Pacific, **0** inside SF Bay where US5CA13M lives; NY identical). No band-4-approach cell overlaps
either band-5 harbour cell. **The transfer's geometry is simply absent from the data** — you cannot
apply a harbour-learned prior to a coastal chart when they never cover the same seabed.

### 9.4 The residual it pointed at — curvature-confidence gate — also a measured negative
The one thing left after transfer died: route CT off where curvature is unanchored. Instrument
`tools/curvature_gate.cpp` (v2, |err| by distance to nearest sounding). Signal is real (CT regresses
vs naive 14→17→35% as distance grows) but **no gate variant beats plain naive** (naive 0.374, ct
0.454, far→naive 0.426, far→mls 0.464), the worst CT regression sits 23 m from a sounding (distance
can't catch it), and mls — which wins the escarpment knee locally (0.17 vs ct 1.70) — is the WORST
method overall (0.523). It is a per-population **routing** problem (Case1Route's domain), not a single
gate; sounding-distance is not a clean router. Full state: [[case1-estimator-status]].

### 9.5 What survived
- HSS's linear diagonal **is** the correct conditional mean between contours; the residual is
  variance the cross-contour position cannot see, and no `g(t)` sees it either.
- Self-affinity is real but is a statement about *roughness statistics*, not a recoverable *shape*
  (Mandelbrot's own distinction); the seafloor has **no single transferable Hurst H** (bathymetry
  H≈0.46 but ν ranges 0.4–0.9, scale-broken, anisotropic, usually *assumed* not measured —
  Goff/Herzfeld/Gagnon/Mark-Aronson).
- One reusable guard (the real transferable lesson): **when a prior is LEARNED using a quantity the
  query will not have, score it under an assignment that does not consult that quantity** — else the
  validation inherits the very bias it exists to catch (the §3 censoring trap).

## 10. Cost accounting (this is the point of the record)

The shape of this task: **the author voiced one hypothesis and read one verdict.** Everything between
was delegated and measured.
- **Research (background agents): ~137 min wall-clock, ~505k tokens**, across 4 agents —
  chart-standards/generalization (13.5 min), fractal/exemplar/derivative-prior literature (73.9 min),
  seafloor-Hurst primary sources (41.5 min), PDF re-download+verify after a reboot (8.3 min).
- **Instruments built & driven (foreground):** `profile_shape.cpp`, `normal_gap.cpp`,
  `scale_band_subset.py`, `curvature_gate.cpp` — each deterministic, kept, self-documenting.
- **Knowledge captured:** 3 new/upgraded digests in `docs/refs/`
  (`EXEMPLAR_FRACTAL_TRANSFER_DIGEST.md`, `SCALE_BANDS_CROSS_SCALE_TRANSFER_DIGEST.md`,
  `CHART_STANDARDS_GENERALIZATION_DIGEST.md` §E upgraded to verified), 8 primary PDFs persisted in
  `data/refs/`, ALGO_WIKI verdicts, this task, and [[case1-estimator-status]].
- **Author time:** stating the idea, and reading this verdict. That asymmetry — one sentence of
  intent, a couple of hours of delegated adversarial research returning a defensible negative — is the
  method this repo is documenting.

## 11. Changed files (whole arc)

- `tools/profile_shape.cpp`, `tools/normal_gap.cpp`, `tools/curvature_gate.cpp` (+ CMake), and
  `tools/scale_band_subset.py` (new instruments).
- `docs/refs/EXEMPLAR_FRACTAL_TRANSFER_DIGEST.md`, `SCALE_BANDS_CROSS_SCALE_TRANSFER_DIGEST.md` (new),
  `CHART_STANDARDS_GENERALIZATION_DIGEST.md`, `TIN_INTERPOLATION_SMOOTHNESS_DIGEST.md`, `README.md`
  (updated); `data/refs/*.pdf` (8, gitignored).
- `docs/ALGO_WIKI.md`, `docs/JOURNEY.md`; `backlog/wip/123_*` (direction corrected).
- No production/pipeline code touched.
