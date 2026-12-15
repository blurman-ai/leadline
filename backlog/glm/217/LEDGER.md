# LEDGER — #217 audit of #142/#143 and soft local regime features for LocalRelaxer

- Scope: read-only audit of existing geomorph/channel mechanisms + source-chart-only regime
  features. No edits to `src/interpolate/local_relax.*` or `src/interpolate/insert_scheduler.*`
  (`#216` owns them).
- Frozen inputs: `/home/localadm/projects/leadline/data-local/crossband_typed_194/{GR4APP12,
  GR3CFQQK,JP44MONC,AU439145,US3EC08M,NO3B1208,JP34NC8G}.chart`,
  `/home/localadm/projects/leadline/data/enc/crossband/trench_80.chart`, lab scenes `v1`/`v2`.
- Raw artifact: `backlog/glm/217/audit_raw.txt` (`raw/*.txt` per chart). Tool: `regime_audit.cpp`
  (`run_audit.sh`, g++ `-O2 -fopenmp`, links existing `leadline_lab`/`leadline_product`).
  Summary generator: `summarize.py` → `tables.md`.
- Determinism: `regime_audit v2 ...` repeated twice diffed byte-identical (the only difference
  vs `raw/v2.txt` is the `RUN v2` echo line added by the shell runner).
- Populations: whole-chart (all faces) for the audit census; deterministic face-centroid samples
  inside named control zones for feature quantiles (`--maxsamples`, seed/step fixed).

## 1. Audit of existing #142/#143 mechanisms on real charts

Whole-chart census table is in `tables.md` §1. Key measured facts:

1. **`classifyAll` keeps exactly the #108 network Channel marks, and discards every corridor-only
   Channel candidate.** On every chart `classifyAll Channel == network channelFaces`: AU 1234,
   GR3 748, GR4 328, JP34 2040, JP44 328, NO3B 2372, US3E 1760, trench 26, v1 232, v2 20.
   The multi-scale corridor witness fires on far more faces: AU 47 626, GR3 14 310, GR4 10 326,
   JP34 10 865, JP44 3 548, NO3B 55 285, US3E 9 672. That is the #143 product-rule veto measured
   again, now on real charts: one witness's zero erases the other's Channel label.
2. **Skeleton/thalweg on the product TIN is dominated by inter-contour medial strips.** Raw
   `contourSkeleton` / `thalwegOnFlats` segments: AU 337 093 / 96 108, NO3B 205 014 / 36 017,
   GR3 56 354 / 10 645, GR4 32 488 / 4 077, US3E 36 179 / 11 837, JP44 8 444 / 2 564. Connectivity
   pruning at `4 * medianLink` removes almost nothing (AU 337 093 → 337 093; GR4 32 488 → 32 488;
   US3E 36 179 → 36 177) because components are large. `skeletonPolylines` still yields 23 165
   (AU), 18 963 (NO3B), 10 337 (GR3), 4 915 (GR4), 1 664 (JP44). This is a strip network, not a
   channel detector. `thalwegFromChart` was not called: #141 records it does not terminate on v2.
3. **#142 profile chains are accurate on v2 but sparse/fragmented on real charts.** `v2`: 2/2
   pockets seed-pass, 2 chains, 790 m max, 24 crossed faces; `v1`: 12 pockets, 8 seeds, 8 chains,
   208 crossed faces. Real charts: seed-pass / chains / crossed faces = GR4 223/223/840,
   GR3 291/291/769, JP44 41/41/174, JP34 154/154/513, AU 478/478/9538, NO3B 376/376/808,
   **US3E 6/6/14** (1 431 pockets), **trench_80 0/0/0** (41 pockets). The chain covers a tiny
   fraction of the chart: 0.9 % GR4, 0.5 % GR3, 0.5 % JP44, 0.2 % NO3B, 0.004 % US3E.
4. **Why the recognizer breaks on coarse real charts.** The seeding step relies on flood-flat
   pit pockets (`floodFlatClass == 1`). On coarse real charts the flat classes are huge and
   broken up (pit/bank faces: AU 108 537 / 157 632, GR4 7 004 / 3 820, GR3 17 277 / 8 669,
   US3E 15 195 / 11 881; flat faces share AU 54 %, US3E 86 %, JP44 40 %, NO3B 37 %). This is the
   `#127b` flat-triangle / Ware-1998 gradient-collapse regime: the corridor witness and local
   curvature see many near-flat/ambiguous faces (corridor nonzero 47 626 AU, 10 326 GR4), while
   the #142 chain needs a coherent deepened pocket and rim pair at the fixed 200 m / 50 m scale.
   On `trench_80` (wavy survey-stripe contours, no channel) seeds pass 0; on US3E only 6 of 1 431
   pockets seed, so a 1 760-face network Channel population has almost no #142 chain support.
5. **#143 sum-rule fusion was calibrated on v2 only and does not transfer to real charts.**
   At the #143 best cell (`weightNetwork=0.5, weightChain=2.0, theta=1.0`) our audit reproduces
   the v2 behaviour (fusionBest Channel 39/374; default cell 60/374; chain 24 crossed faces), but
   on real charts the corridor witness alone exceeds `theta` on thousands of faces:
   fusionBest Channel = **27 111 AU (4.8 %)**, **31 141 NO3B (8.8 %)**, **4 787 GR4 (5.2 %)**,
   **6 378 GR3 (4.5 %)**, **5 512 JP34 (5.7 %)**, **4 840 US3E (1.3 %)**, **1 477 JP44 (4.2 %)**;
   changed labels vs `classifyAll` are 16–50 % of all faces (e.g. 198 146/559 293 AU,
   76 393/355 777 NO3B, 16 124/92 890 GR4). The sum rule itself works; its real-chart witness
   calibration (corridor false-positive floor, network flat-1.0 fallback, missing chain on
   coarse charts) is the gap. This is the L2 precondition for #142/#143 wiring.
6. **Side finding — network persistence still unexposed.** `persistentNetwork` returns no per-path
   persistence, so both `feature_support.cpp` and the fusion candidate assign a flat 1.0 to every
   network-marked face (the #143 L2 adaptation note). Real-chart network Channel count is exactly
   the `classifyAll` Channel count, confirming the binary veto is still the product authority.

## 2. Four source-chart-only local regime features

Definitions implemented in `regime_audit.cpp` (all from chart contours/soundings/walls + product
P1 depth; no held-out answer):

- **F1 strip geometry:** bracketing chart rungs around local P1 depth (nearest segment per rung);
  `w` = distance between the nearest points on the two rungs, `steep = Δz / w`.
- **F2 contour shape:** length-weighted axial resultant of contour segments within a smooth radius
  `clamp(2w, 300, 3000 m)` on each bounding rung gives `bendLo/bendHi`; `parallel` = angle between
  the two mean axial tangents.
- **F3 interior soundings:** cartographic soundings in R = 1 km: count/density, nearest distance,
  plane-fit RMS residual; plus `p1ChordDev = |P1 depth − linear interpolation between the two
  nearest contour points|`.
- **F4 channel + barriers:** #143 witness memberships (`mCorr`, `mNet`, `mChain`, `mFlood`);
  channel axis angle from the nearest #142 chain point; distances to nearest wall/land segment.

Measured distributions are in `tables.md` §2. What separates the four regimes without fitting
to the hidden answer (`tables.md` §3 uses fixed geometric ramp thresholds and a partition of
unity):

| control population | n | shelf | linear | curved | channel |
|---|---:|---:|---:|---:|---:|
| JP44 shelf (10 m) | 120 | **100 %** | 0 % | 0 % | 0 % |
| trench_80 linear slope | 300 | 0 % | **86 %** | 12 % | 2 % |
| GR4 bend (hidden 100 m) | 120 | 6 % | 21 % | **72 %** | 1 % |
| GR3 basin (source-visible depression crop) | 120 | 21 % | 14 % | **64 %** | 1 % |
| v2 channel zone (all faces) | 120 | 0 % | 17 % | 65 % | 18 % |
| v2 channel-positive | 22 | 0 % | 0 % | 0 % | **100 %** |
| v1 whole | 200 | 0 % | 4 % | 91 % | 6 % |
| v1 channel-positive | 11 | 0 % | 0 % | 0 % | **100 %** |
| US3EC08M whole | 300 | **86 %** | 5 % | 8 % | 1 % |
| AU439145 whole | 250 | 14 % | 28 % | 54 % | 4 % |
| NO3B1208 whole | 250 | 10 % | 15 % | 71 % | 4 % |
| JP34NC8G whole | 250 | 64 % | 2 % | 30 % | 4 % |

Honest reading: shelf (`w` 5.7 km, steep 0.001, plane RMS 0.28 m, density 2.5/km²), linear slope
(`parallel` 3.1°, `p1ChordDev` 0.39 m) and channel-positive rows separate cleanly. Curved/basin
and linear overlap in 12–21 % of faces on GR4/GR3 because per-face `parallel` is noisy on
irregular volcanic contours; the smoothed features are a soft prior, not a hard label, and must
stay continuous in `#218`. On US3EC08M the sampled population is mostly wide flat sparse-contour
shelf (w 15 km, no soundings) with only weak corridor/flood Channel evidence; the strong chain
witness is absent (6 chains chart-wide), so the channel regime must not rely on corridor alone.
`GR3` crop used the source-visible depression capsule from `backlog/glm/derivative_height_contract/REPORT.md`
(around `(35340,51695)–(36160,51666)`, bbox `34340,50665..37161,52696`); the first crop at the
#205 median-strip centre `(41035,54701)` sits on a different slope and was discarded as a
population definition error, not tuned.

## 3. Design handoff to #218

`backlog/new/218_soft_regime_modulation_for_local_relaxer.md` defines the continuous map from
`(m_shelf, m_slope_linear, m_basin_curved, m_channel)` to #216's `LocalRelaxer` fields:
`L_t(x) = L_t^base(x) * Σ m_r t_r`, contour slope-target factor `Σ m_r s_r`, P1-pull diagonal
`μ_i` (linear-precision-safe, zero on affine P1), and directional curvature anisotropy
`Σ m_r γ_r (D_{t_r}² z)²` with per-regime axis (contour strike for shelf/linear/curved, #142
chain axis for channel). All maps are weighted sums of C1 smooth ramps, so regime transitions are
seamless; walls/coast distance attenuates smoothing and raises P1 pull locally.

## Files

- `backlog/glm/217/regime_audit.cpp`, `run_audit.sh`, `summarize.py` — reproducible audit.
- `backlog/glm/217/audit_raw.txt`, `raw/*.txt`, `tables.md` — raw and summarized numbers.
- `backlog/new/218_soft_regime_modulation_for_local_relaxer.md` — engineering design ticket.
