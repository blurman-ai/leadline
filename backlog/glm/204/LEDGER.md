# LEDGER — #204 Scheduler budget starvation and flat-sounding fake islands

> **All surface results are labelled "with answer" (BRIEF §7, AGENTS.md §5).** Frozen sites and inputs of
> #201: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`, measurer `crossband_bench`
> + `iso_quality --chart <cell> --holdout <L>` (#198/#199), raw runs under `data-local/inverse204/`.
> The product default is unchanged (#161): both mechanisms are opt-in flags with default off.

## Frozen sites (unchanged from #201)

- **Site 1 — JP44MONC, hidden 10 m** (`ref_sample_n=5930`, `hash=728a922beb8e30dd`): focus sounding
  `(11136.15, 11839.27)` `z=10.00`; plot crop `[7136.15, 7839.27, 15136.15, 15839.27]`; local positional
  window `[9136.15, 9839.27, 13136.15, 13839.27]` (4 × 4 km); 4×4 km site-insertion window in the scheduler
  audit `wx ∈ [9136, 13136], wy ∈ [9839, 13839]`.
- **Site 2 — GR4APP12, hidden 100 m** (`ref_sample_n=10873`, `hash=588d4595e7573a40`): plot crop and
  positional window `[26807.44, 32365.42, 34807.44, 40365.42]`; bend spike `(29874, 37204)`.

## Instrument added here (base `src/validate/iso_quality.*`)

`closedLoops(segs)` returns the stitched **closed** components of a measured isobath with centroid, perimeter,
area and bbox; `iso_quality --loops` prints them per group. The reference (`REF`, hidden truth) has **0 closed
loops** inside the JP44 crop, so every closed `RECON` ring there is a fake island. Test:
`iso_quality_closed_loops_census` (one rectangle loop is found; an open line is not; order/orientation
invariant).

---

## Defect 1 — scheduler budget starvation under `--sched-profile`

- **Root cause (confirmed on the journal, `LL_SCHED_DIAG`):** with the Dean strip profile ON, a coarse face
  whose height evidence collapses onto P1 carries `benefitM = 0` and ranks behind **every** positive-benefit
  candidate of the whole chart. On JP44MONC's wide shelf the `z = 10.00` soundings are dense enough that the
  sounding blend turns the profile off (`alpha = 0`), so the site's faces have benefit 0
  (`meanEdge 1080–1490 m`, `target ≈ 1000 m`, oversize ratio `1.0–1.44`); at `budget = 4096` the journal had
  **4006 positive / 90 zero** insertions and **0** in the 4×4 km site; at `budget = 16384` still **0**.
- **Mechanism (`SchedulerParams::needGain`, `--sched-need-gain`, default 0 = frozen #161 order):**
  the queue metric becomes `rank = max(benefitM, needGain × max(0, meanEdgeM − targetM))` — the measured
  isobath defect and the isobath length the face cannot resolve (metres) share one scale; with
  `needGain = 0` the rank is exactly `benefitM` and the order is byte-identical to the default. The audit
  journal gains a `rank` column and `SchedulerStats::insertedNeed` counts insertions the need term ordered.
  Test: `insert_scheduler_need_gain_unstarves_a_zero_benefit_face` (need term fires the zero-benefit face at
  gain 1.0, the measured defect still wins at gain 0 and at gain 0.01).

### Site 1 — JP44MONC (canonical, profile ON, `--holdout 10 --sample-step 25`)

| needGain | budget | site insertions | crop `segs` | `unexc50` | local `ref→rec` mean / p95 / max (m) | wall |
|---:|---:|---:|---:|---:|---|---|
| 0 | 4096 | 0 | 13 | 3 | 454.7 / 1085.2 / **1181.3** | 8 s |
| 10 | 4096 | **5** | 16 | 3 | 458.9 / 1085.2 / 1181.3 | 9 s |
| 0 | 16384 | 0 | 13 | 3 | 454.7 / 1085.2 / 1181.3 | 24 s |
| 10 | 16384 | **8** | 15 | 5 | 291.1 / 651.5 / **813.6** | 26 s |
| 100 | 16384 | 9 | 15 | 7 | 291.2 / 651.5 / 813.6 | 26 s |

`gain = 10` is the chosen exchange rate (priority ties; `gain = 1` gives the same 3–5/8 insertions, `gain = 100`
only 1 more at 16384 and more unexcused breaks). At 4096 the crop still fails the gate — 5 nodes lift one
corner of the missing 10 m branch, not the whole 1.2 km gap; the promер asks for insertion into the site at
`budget = 4096..16384`, and 16384 already recovers most of the `--no-sched-profile` gain measured in #201
(local max `1181 → 814 m` vs `611 m` for `--no-sched-profile` at 32768).

### Site 2 — GR4APP12 (canonical, profile ON, `--holdout 100 --sample-step 25`)

| needGain | budget | crop insertions | crop `segs` | `unexc50` | `maxUnexc10` | crop `ref→rec` mean / p95 / max (m) |
|---:|---:|---:|---:|---:|---:|---|
| 0 | 4096 | 122 | 248 | 11 | 133.79° | 161.1 / 543.2 / **964.9** |
| 10 | 4096 | **169** | 285 | 12 | 122.85° | 139.6 / 395.2 / **526.5** |
| 10 | 16384 | **903** | 368 | **1** | 55.43° | 106.6 / 295.0 / **498.0** |
| — (`--no-sched-profile`, #204 control) | 4096 | 180 | 280 | 12 | 123.61° | 141.1 / 404.3 / 628.5 |
| — (`tension` reaching reference, pcg=5000) | — | — | 605 | 0 | 0.00° | 108.7 / 305.9 / 513.9 |

The starved bend (`965 m`) at the default `canonical` budget drops to `526.5 m`, slightly **better** than
`--no-sched-profile` at the same budget (`628.5 m`), and `498 m` at 16384 with one unexcused break left.
**Defect 1 closed.**

---

## Defect 2 — biharmonic fake islands around isolated pinned `z ≈ L` soundings

Reproduced (`tension --tension-max-spacing 100 --tension-max-free 150000 --tension-scale 10 --tension-power 1.5
--no-tension-adaptive-power --tension-pcg 5000`, `rN/b = 6.6e-11`): crop `unexc50 = 1 (57.52°)` at
`(10091.3, 12286.2)`, **2 closed loops** in the crop:
- `(10002, 12204)` perimeter `551 m`, area `21 201 m²` — a **+1.7 mm** bump over the 10.00 m sounding
  `(10095.34, 12285.78)` (section `y = 12286`: `9.93 → 10.0017 → 10.0 → 9.997 → 9.69`);
- `(9739, 14410)` perimeter `2 858 m`, area `552 397 m²` — a **+7 cm** lens around the 10.00 m sounding
  `(9817.1, 14056.7)` (section `y = 14410`: peak `10.0705` between soundings all at `10.00`).

Both are **above the local chart data range**: every sounding within the rings is 10.00 m or shallower, so an
interior value of 10.0017 / 10.0705 is a biharmonic overshoot, not chart relief. `REF` has 0 loops in the crop.

### Mechanism A — flat-sounding tension (`--tension-flat-sounding-tension G`, default 0 = off)

`tests/tension_surface_test.cpp: tension_surface_flat_sounding_tension_is_opt_in_and_harmonises_a_plateau`:
on a synthetic 6 km wide 5–20 m strip with two 12.50 m soundings 800 m apart, the plain solve departs
`1.83 m` from the plateau level inside 800 m of the pins; with `G = 100` the departure is `0.13 m`.
Gate: a charted sounding whose base-TIN patch is flat (every neighbour departs by less than the strip's own
mean slope `gap × d / width` predicts — threshold 1.0, no tunable constant) gets a harmonic-term edge-weight
boost `1 + G·exp(−(d/R)²)` inside `R` = its distance to the nearest base-TIN neighbour (the chart's own
sounding spacing there), implemented as a **symmetric weighted harmonic Laplacian** (Smith & Wessel 1990
tension length as a field; Ciarlet & Raviart 1973 maximum principle as `Lt → 0`). The bending term and the
PCG are untouched. On JP44: `1391` flat pins / `3547` slope pins, `flatSoundingNodes` free nodes boosted;
the site sounding is a slope pin in the holdout solve (neighbour `11.7 m` at `506 m` departs `1.7 m` over the
`0.72 m` the strip slope predicts) and keeps the unchanged operator.

### Site 1 — JP44MONC fake islands (`tension`, ms=100, ts=10, p=1.5, pcg=5000)

| flat-sounding tension | closed loops | `unexc50` | `maxUnexc10` | `maxTurn10` | `unexc` at `(11136,11839)` | `wiggleRatio` | local mean / p95 / max (m) | gate |
|---:|---:|---:|---:|---:|---|---:|---|---|
| 0 (off) | **2** | 1 | 57.52° | 57.52° | 0 | 1.460 | 329.2 / 741.4 / 878.6 | PASS |
| 3 | 2 | 1 | 79.84° | 79.84° | 0 | — | — | FAIL |
| 10 | 1 | 1 | 55.12° | 55.12° | 0 | — | 295.7 / — / 612.4 | — |
| 30 | 1 | 2 | 80.24° | 80.24° | 0 | — | 298.3 / — / 616.3 | — |
| **100** | **0** | **0** | **0.00°** | **32.16°** | 0 | 2.056 | **296.4 / 606.5 / 624.2** | **FAIL(wiggleRatio)** |
| 300 | 0 | 0 | 0.00° | 43.53° | 0 | 2.413 | 283.4 / — / 625.9 | FAIL(wiggleRatio) |
| 1000 | 0 | 0 | 0.00° | 38.39° | 0 | 2.525 | — | FAIL(wiggleRatio) |

**Verdict: the промер bar is met by `G = 100`** — the spike at `(11136, 11839)` is gone (`unexc50 = 0`,
`maxTurn10 = 32.16° < 40°`), **0 fake islands** around both `(10095, 12286)` and `(9820, 14060)`, and the
local worst position improves `878.6 → 624.2 m` (best of every option measured on this site).
**Cost, stated plainly:** `wiggleRatio` (`inflection density / REF`) rises `1.460 → 2.056`, over the #198 gate
threshold `1.6`, so the guarded run fails `gate` on `wiggleRatio` alone. The guard trades worst-case turn and
the fake rings for more sign flips in the reconstructed 10 m line; it is therefore **opt-in** and no promotion
evidence.

### Site 2 — GR4APP12 regression check (`tension` default, pcg=5000, holdout 100)

| flat-sounding tension | `unexc50` | `maxUnexc10` | crop `ref→rec` mean / p95 / max (m) | gate |
|---:|---:|---:|---|---|
| 0 | 0 | 0.00° | 108.7 / 305.9 / 513.9 | PASS |
| 100 | 0 | 0.00° | 123.3 / 334.4 / 576.5 | PASS |

517 flat pins vs 2701 slope pins qualify on GR4APP12; the reachable bend stays smooth and inside the gate,
its worst positional error rises ~50 m. Recorded, not tuned away.

### Rejected guards (measured, removed from the tree)

1. **Hard local-bounds clamp** (free node clamped into the depth range of the original-TIN face star around
   it, Ciarlet & Raviart): JP44 `ms=100 ts=10 p=1.5` went from `unexc50=1 (57.52°)` to **`unexc50=18
   (111.74°)`** with **loops still 2** — clamping to the chart range flattens a patch to exactly `10.000` and
   puts gradient jumps on its boundary. Reverted, code removed.
2. **One-ring no-new-extrema projection** (free nodes clamped into their own 1-ring's depth range, iterated):
   JP44 `unexc50=1 (65.87°)`, **loops still 2** — the >10 region is a ridge/plateau, no interior node of the
   free triangulation is a strict local extremum of its ring, so the projection never fires at the rings.
   Reverted, code removed.

---

## Side finding 3 — `DIAG pcg` relative residual (`src/interpolate/tension_surface.cpp`)

`reportPcgResidual` divided `rN` by `max(1e-300, ||b||)`, so a solve with `fcNormalWeight = 0` (empty
penalty RHS, `||b|| = 0`) printed `rN/b = 1e+290` for a **converged** `rN = 3.9e-9`. The ratio is now
`pcgRelativeResidual(rN, ||b||)` (`src/interpolate/tension_surface.h`), returning `nullopt` for a
non-positive/non-finite `||b||`; the diagnostic prints `rN/b=n/a (no rhs)` instead. Test:
`tension_pcg_relative_residual_is_undefined_without_a_rhs`. Verified on JP44 `t_nofc` (`fcNormalWeight = 0`):
the line now reads `rN/b=n/a (no rhs)`.

---

## Files, tests, flags

- `src/interpolate/insert_scheduler.{h,cpp}`, `src/densify.cpp` (journal `rank` column),
  `tools/insert_lab.cpp` (same): `SchedulerParams::needGain`, `unresolvedIsobathM`, `rankOf`, `AuditRow::rank`,
  `SchedulerStats::insertedNeed`.
- `src/interpolate/tension_surface.{h,cpp}`: `TensionSurfaceParams::flatSoundingTension`, flat-patch gate +
  weighted harmonic Laplacian (`flatSounding*`, `scaleGraphForTension`, `solveWithTensionField`),
  `pcgRelativeResidual`, stats `flatSoundingPins / flatSoundingSlopePins / flatSoundingNodes`.
- `src/params/param_schema.cpp`: `--sched-need-gain`, `--tension-flat-sounding-tension` (both default off);
  `tests/param_schema_test.cpp` hashes updated for the two added off-by-default fields.
- `src/validate/iso_quality.{h,cpp}`, `tools/iso_quality.cpp`: `closedLoops`, `--loops` census.
- `tools/plot_inverse204_gallery.py`: gallery renderer; gates in `gates/204/`.

## Промер (exact commands)

```bash
# Defect 1 — site insertions (journal) + surface metrics
LL_SCHED_DIAG=out ./build/debug/crossband_bench --coarse $D/JP44MONC.chart --truth $D/JP54MONC.chart \
  --variant canonical --sched-budget 16384 --sched-need-gain 10 --holdout 10 --sample-step 25 \
  --densify-max-depth 0 --plot-center 11136.15 11839.27 --holdout-plot jp.plot --holdout-records jp.tsv
awk -F'\t' 'NR>1&&$4=="inserted"&&$6>=9136&&$6<=13136&&$7>=9839&&$7<=13839' out.1.audit.tsv | wc -l   # 8
./build/debug/iso_quality --chart $D/JP44MONC.chart --bbox 7136.15,7839.27,15136.15,15839.27 jp.plot
# Defects 2/3
./build/debug/crossband_bench --coarse $D/JP44MONC.chart --truth $D/JP54MONC.chart --variant tension \
  --holdout 10 --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 \
  --holdout-plot t.plot --tension-max-spacing 100 --tension-max-free 150000 --tension-scale 10 \
  --tension-power 1.5 --no-tension-adaptive-power --tension-pcg 5000 --tension-flat-sounding-tension 100
./build/debug/iso_quality --loops --bbox 7136.15,7839.27,15136.15,15839.27 t.plot   # RECON loops=0
```
