# Pit/Overdeep Census — Overnight Report (backlog/glm/pit_census)

Autonomous idle run of 2026-12-10/11 (branch `glm/night-pit-census`, base `origin/master` `8ea0e20`).
Mandate: `IDLE_TASK.md` (session prompt). The author's flat-floor rule (flat_floors night, 2026-12-09)
has two halves: "no flat floors between isobaths" AND "no pit deeper than the chart evidence allows".
The first half got its instrument (`flat_floor_census.cpp`) and corpus last night. The second half —
overdeepened open slopes, manufactured pits — had none. This run built it (`pit_census.cpp`), measured
the corpus-wide distribution on the **committed baseline**, and settles where the author's GR4
open-slope defect actually lives.

**Headline (reads first).** The +28..+44 m GR4APP12 open-slope overdeep cluster at (18889, 20956)
does **not exist on the committed baseline**. It is manufactured by the main clone's **uncommitted**
sounding-broadcast term in the tension solve, and the main clone's **uncommitted** enclosure gate
removes it back to baseline level. The committed `canonical` (the #161 product default) overdeeps
that slope only by +10..+13 m vs truth (+10.5 m beyond the strip-proportional read at the worst
point) — present, modest, and roughly tripled by the uncommitted broadcast. Corpus-wide (7 typed
coarse charts × naive/canonical/tension): TODO-FINAL.

## 0. Where the author's GR4 defect lives (measured, read-only)

Reference: main clone's `flat_floors/corpus_candidate/GR4APP12__GR5V6K03.canonical.records.tsv.gz`
(`git_describe=8ea0e20-dirty` — the uncommitted broadcast present, gate absent) vs this tree's clean
baseline (`8ea0e20`), same charts, same bench:

| point (coarse frame) | truth | naive | canonical CLEAN 8ea0e20 | tension CLEAN | canonical DIRTY (broadcast) | canonical GATED (main clone corpus_gated) |
|---|---:|---:|---:|---:|---:|---:|
| 18889.1, 20955.9 | 122 | 131.783 (+9.78) | 132.517 (+10.52) | 134.969 (+12.97) | 165.989 (+43.99) | ≤ +15 (no overdeep rows) |
| 19056.4, 21012.6 | 126 | — | 139.261 (+13.26) | — | 170.846 (+44.85) | ≤ +15 |
| 18745.6, 20811.7 | 130 | — | — | — | 169.147 (+39.15) | ≤ +15 |
| 19317.6, 21033.8 | 154 | — | — | — | 181.423 (+27.42) | ≤ +15 |

Three readings:

1. **Clean baseline**: no sample in the reference box exceeds +15 m vs truth — the box that the
   dirty tree fills with +16..+45 is empty at `8ea0e20`.
2. **Gated dirty tree** (main clone, `corpus_gated/`, untracked, gate active): same empty box — the
   gate returns the surface to baseline level exactly where the candidate broadcast manufactured
   the cluster.
3. So the cause is inside the uncommitted diff (sounding-bracket broadcast in the tension solve),
   and the committed baseline never had the defect the gate is being verified against. The baseline
   DOES carry a smaller same-class departure at the same slope (below), which the broadcast
   amplifies ~3–4×.

## 1. The instrument (deliverable 1, commit 1)

`pit_census.cpp` next to `flat_floor_census.cpp` (same standalone build), one chart + one registry
surface:

- **MINIMA** — inserted-node strict 1-ring local minima, split by enclosure evidence: closed chart
  ring at/below the claimed depth / deeper-or-equal charted sounding within range / neither, plus
  height-evidence bits. Naive is the control.
- **HOLDOUT** — surface-minus-truth at the paired fine chart's soundings (crossband affine),
  8-connected clusters ranked worst-first; per-sample record carries the **strip read** so
  chart-vs-truth friction (`z ≈ lin ≠ truth`) separates from surface-vs-strip departure
  (`z − lin` large).
- **STRIP** — lattice excess over the Hörmann strip-proportional read (`hormannAt` eq. 2, the
  project's own machinery), threshold calibrated by the **naive null distribution of the same
  chart** (p99); overdeep samples classified by enclosure evidence; clusters ranked.
- **RUNGSIT** — flat-at-rung samples **away from that rung's own geometry** (>2 lattice steps),
  split into strip-justified / near-sounding / unexplained.
- `--profile` rows (downslope section) for the Python figure; `plot_cluster.py` only draws.

Validation (acceptance gates from the mandate, all on GR4APP12):

1. **Naive minima control**: naive inserts nothing → `inserted=0 minima=0` on every chart so far;
   canonical GR4 3/4096 (2 snd-enclosed, 1 neither; max local drop 2.5 m) — near zero.
2. **Truth-bearing replication**: `pit_census` records reproduce `crossband_bench` records to the
   last digit at matched points (z=139.261/+13.2613 and z=132.517/+10.5174, even dsnd 262.6).
3. **Unaided cluster discovery**: the instrument independently surfaced the baseline's canonical
   overdeep places (e.g. +28.4 vs truth at (19877,21472), +38.1 chart-friction cluster at
   (19322,21712)) without being told coordinates.

Three instrument bugs were caught by the skeptic pass on the first runs and fixed before any
measurement was reported: (a) the minima test compared against the DEEPEST neighbour instead of the
SHALLOWEST (4094/4096 false minima); (b) a purely geometric nearest-rung strip pick fabricated
reads in contour-free deep plains (lin≈10 m on a 1660 m plain — fixed by the project's
`hormannAtDepth` convention: bracket from the naive P1 reference depth, mark outside-ladder as
no-strip); (c) lattice index misalignment made pass-1 read heap garbage past the strip vector.

## 2. Corpus-wide distribution (deliverable 2)

Full per-chart blocks: `census/summary.md`; machine table: `census/summary.tsv`. Runs: 21 corpus
(7 typed coarse charts × naive/canonical/tension through `census_all.sh`) + 15 channel-chart runs
(`census_channels.sh`), all capped through `run_capped.sh`. Charts in `corpus_full.txt` pair order.

TODO-CORPUS-TABLE

Readings on the completed charts so far (JP34NC8G, GR3CFQQK, GR4APP12; the rest fill in at
TODO-FINAL):

- **The naive zero-control holds everywhere**: naive inserts no nodes → `minima=0` on every chart.
  Canonical minima are rare (GR3 1/4096, JP34 6/4096, GR4 3/4096, all snd-enclosed except one GR4
  "neither" with 2.5 m local drop); tension has more inserted minima (JP34 20, GR3 8, GR4 17 — all
  snd-enclosed at the default radius) because its ODT mesh carries ~8× more free nodes.
- **The strip axis separates surfaces**: JP34 canonical max strip departure 29.74 m vs naive 9.89 m
  (the 47 m sounding spread at (69325,22525), §3); tension 59.51 m and 5.5 % of lattice over
  threshold (canonical 1.4 %). GR3: canonical 121.80 / naive 86.93 / tension 118.62 — all one
  evidence-bearing volcanic-slope cluster where the strip read cannot see charted deep soundings.
- **GR4's strip axis is coarse by nature**: the naive null is huge (p99 = 173.09 m — deep plain,
  200→500→1000 rungs), so canonical and naive populations are nearly identical (22 652 vs 22 655
  over threshold; worst row byte-identical z=469.659 excess=222.214). The fine product-side signal
  on GR4 lives in the vs-truth + strip-read columns of the holdout records (§3), not in the lattice
  threshold axis. Honest caveat: on charts with large naive nulls the strip axis only catches gross
  departures.
- **Rung-sitting (the flat-floor half, measured away from contour geometry)**: naive JP34 89 219
  unexplained sits vs canonical 73 921 vs tension 140 847 — on GR4 naive itself "sits" 53 796 times
  (the coarse strip read disagrees with rung-level evidence there), so the unexplained bucket needs
  the per-chart naive baseline for interpretation; the surfaces' own sits must be read as deltas.
  NYC below is the clean case.

## 3. Cluster-level verdicts

1. **GR4APP12, the author's reference slope** — committed baseline verdict, measured unaided:
   - (19322, 21712) truth 51 → z 89.14, **lin 89.74**: chart-vs-truth friction (the coarse chart's
     own evidence says ~89; the fine cell measures 51). Naive identical; NOT a product artifact.
   - (19877, 21472) truth 154 → naive 171.10 (lin 171.94, −0.8), **canonical 182.43 (+10.5 beyond
     the strip read)**; tension carries the same-magnitude departure at its own site
     (17271, 21868): truth 56 → z 85.89, lin 75.37 (+10.5). **Both product surfaces carry the same
     ~+10.5 m open-slope departure from the strip-proportional evidence profile on GR4; the
     uncommitted broadcast amplifies the canonical one to +44 m at the author's coordinates.**
   - Enclosure-radius sensitivity: at the default 757 m radius these samples classify "snd"
     (deep soundings 262–618 m away); at 300 m they classify "neither" (suspect). The radius
     materially changes the suspect label, not the measured excesses (records carry both).
2. **JP34NC8G, evidence spread by densification** — a charted 47 m sounding at (69832, 22381) sits
   against a 5 m shelf; naive's P1 influence fan keeps the lattice max at 9.89 m, canonical
   reproduces the sounding exactly (46.996 at the vertex) and spreads it through the densified mesh
   (36.36 at 527 m distance). No truth covers the site (the two fine cells leave a coverage gap
   x∈[45.9k, 74.4k]) — recorded as evidence-following, unverifiable here. Profile: naive 19.6 m vs
   canonical 38.0 m at t=−120 m on the downslope section through (69325, 22525).
3. **GR3CFQQK, volcanic slope** — canonical max strip departure 121.80 m at (55450, 16500) where
   lin=97.20, naive 86.93 in the same bbox (53.6k–57.5k, 14.2k–18.0k): deep soundings against a
   shelf, evidence-following, all snd-classified. Top vs-truth clusters are chart friction:
   (35444, 47858) truth 6.9 → z 21.39, lin 32.25 (both surface and strip read above truth — the
   coarse chart disagrees with the fine cell), same in naive.


## 4. Phase 3 (enclosure-gate before/after): skipped, condition absent

`src/interpolate/tension_surface.cpp` at `8ea0e20` contains NO `enclosedSoundingMask` / enclosure
gate (grep empty) — the gate exists only as uncommitted work in the main clone. Per the mandate,
phase 3 is skipped entirely and the baseline measured. The main clone's own `corpus_candidate/`
(broadcast, no gate) vs `corpus_gated/` (gate active) pairs provide its before/after; **this run's
clean-baseline corpus tables are the no-broadcast control those comparisons should be read
against** — on GR4APP12 the gated dirty tree equals the clean baseline in the reference box, so the
gate's GR4 effect is "remove a regression the broadcast itself introduced".

## 5. What this means for the enclosure-gate class of fixes and for #170 — TODO-FINAL

## 6. Bonus — the two open flat-floor oddities, classified

**NYC harbour (`enc_us5ny1cm_sub`, the 1 616 flat-at-rung / zero-DEPARE oddity of the flat-floors
report).** The pit census adds the missing axes (strip read + sounding proximity + surface
comparison; the chart's ladder starts at 3.6 m, hence larger absolute counts than the flat census's
rung list):

| surface | rung-sits away from contour geometry | strip-justified | near sounding (<100 m) | unexplained | strip excess p50 | over threshold |
|---|---:|---:|---:|---:|---:|---:|
| naive | 136 | 29 | 8 | 99 | −0.50 m | 398 |
| canonical | 13 898 | 101 | 6 | 13 791 | **−2.49 m** | 4 452 |
| tension | 3 045 | 91 | 4 | 2 950 | −0.37 m | 30 |

Verdict: **canonical manufactures evidence-free flats in the dredged harbour at scale** — 13 791
flat-at-rung places away from contour geometry that neither the strip-proportional read nor a
charted sounding within 100 m (only 6!) nor a DEPARE declaration explains. But the deviation
direction is overwhelmingly **shallowward** (median surface-minus-strip = −2.49 m): this is the
FIRST half of the author's rule (artificial floors), not the second (manufactured pits) — the
deepward side stays small (max excess +11.23 m vs naive null max 8.48). The flats are NOT
reproduction of fairway soundings; the tension solve's rung-seeking height allocation creates them.
The `tension` ODT variant does the same 4.7× less (2 950) but still ~30× naive.

**Baltimore channels (`US5BALAD/E/F`) — the honest counterpoint.** Their channel flats ARE the
strip read: US5BALAD 12 606/13 004 rung-sits strip-justified (97 %), US5BALAE 4 297/4 945 (87 %);
strip thresholds are tight (0.88/1.63 m) and canonical barely exceeds them (max 2.41/2.62 m,
873/922 samples ≈ the naive null). Flats between closely spaced channel contours are the honest
interpolation — no defect on either half of the rule.

**`trench_80`** — census-clean on both halves (minima 0; canonical max strip excess 4.86 m vs null
4.42; rung-sits 145 with 137 strip-justified), confirming the flat-floors report's reading.

**US3EC08M (the 550k-vs-504k flat-at-rung and 78k DEPARE-vs-evidence conflicts).** The pit census
settles both halves:

- **Pit half: clean.** All three surfaces hold the fine cells (US5BALAD/E/F) to within
  +2.04 / +2.04 / +3.43 m max overdeep — not one truth sounding anywhere exceeds +10 m, for naive,
  canonical, or tension. The 78k DEPARE-vs-own-evidence conflicts of the flat census are the chart
  contradicting itself, as suspected there; the surfaces follow the evidence, not the coding.
- **Flat half: mostly chart-coding friction, small solve contribution.** Rung-sits away from
  contour geometry: naive 64 252 unexplained, canonical 86 777, tension 87 841 — while TOTAL sits
  *fall* from naive 1 454 200 to canonical 1 378 866 to tension 1 192 190 (the solve moves heights
  OFF rung levels in most places; strip-justified share 95.6 % → 93.7 % → 92.6 %). So the flat
  census's canonical-vs-naive count reversal is dominated by the chart's own close-rung evidence,
  plus a ~+22.5k-sample solve contribution of rung-level flats away from the strip read.
- The largest product-side strip departure on US3 belongs to `tension`: +16.74 m at
  (18503, 172950), a 2 229-sample cluster (canonical max 8.10, naive 7.30). No fine cell covers
  that spot (US5BALAD/E/F sit in the bay), so it stays untruthed; soundings within the (huge,
  2 674 m) default radius classify it snd.

## 7. Reproduce

```
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE_RELEASE -DLEADLINE_BUILD_LABS=ON
cmake --build build/release --target crossband_bench -j6
c++ -std=c++20 -O2 -I src backlog/glm/pit_census/pit_census.cpp build/release/libleadline_lab.a \
  build/release/libleadline_product.a -o build/release/pit_census
bash backlog/glm/pit_census/census_all.sh        # 21 corpus runs through run_capped.sh
bash backlog/glm/pit_census/census_channels.sh   # channel charts + NYC fixture
bash backlog/glm/pit_census/summarize.sh         # census/summary.md
```

## 8. Disputable judgement calls (not questions)

- TODO-FINAL
