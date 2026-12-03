# Greedy Free-Edge Split + Immediate Local Relaxation — Overnight Report

_Branch:_ `ds/greedy-edge-split` · _workspace:_ `/home/localadm/projects/leadline`
· _night of 2026-12-03_ · journal incl. every dead end: [LAB_LOG.md](LAB_LOG.md)
· reproduce: `matrix.sh` → `logs/` → `summarize.py`; full charts: `full_charts.sh` → `summarize_full.py`

**Verdict: the mechanism wins on the five patches — real EU/KINK/ISO gains with every hard
invariant and every fidelity guard satisfied (P1 grid −4.4%, P2 HOLDREF +0.28%, P3 SOUNDG +0.52%,
P5 grid +0.95%). On whole charts it is a fidelity-neutral smoothness win (SOUNDG +0.31% on GR,
HOLDREF +0.74% worst on NO, ISO mean falls on every level that moves, u45 falls at every level),
with two non-uniform cells: the shallow GR L=2 and NO L=0.5/L=2 mid-edge kink fractions rise while
deeper levels fall. It cannot claim the DECISIONS 2026-12-02 promotion rule: the corpus Band-5
scorecard was not run. so no `densify` default change; the lab tool and gates are the
deliverable.**

## 1. What the diagnosis got right, and what it missed

The `/ d_e` change was necessary for the *relaxation* to have a useful gradient, but it cannot
make an **edge split** reduce the energy — and this is provable, not empirical:

> Insert W on free edge AB with `z_W = ½(z_A+z_B)`, W on AB. Every sub-triangle is coplanar with
> its parent, so the P1 surface is **pointwise identical**. The new interior sub-edges W–C and W–D
> have zero gradient turn; the two sub-edges A–W and W–B carry the same φ as A–B with half the
> `|Δz|`, so their τ sum equals the original τ. EU is invariant — with or without `/ d_e`.

Measured on P1, 20 splits, no relaxation: `EU 8.96238 → 8.96226`, `TRUTH grid 0.2091` and both
`ISO` cards **byte-identical**. Split-only is a no-op on the surface and on every smoothness card
(sliver count even rises 4→5: splitting a long edge does not change the two sharp apex angles).

The previous insertion stalled for a stronger reason than the `/d` trap: a **surface-preserving**
insertion cannot move a surface functional. An insertion with a non-P1 height can, but then the
height choice — not the insertion — is doing the work; #146's Hormann heights were exactly that,
and the confetti came with them. Here the surface moves only through **height relaxation** (tilts
the four sub-faces) and **flips** (change the diagonal). The `/d` removal matters because it
reweights *who* gets relaxed and *which* flips look good: short wall edges no longer dominate (P4
EU 802 vs the old E 244 which was driven by 1.3 m edges), so long steep edges become the targets.

## 2. The selected mechanism

Greedy priority queue over free interior water edges, popped by `τ = |Δz|·max(0, φ)` (no `/d`):

1. split the snapped midpoint; initial z = ½(z_A+z_B), the exact edge-linear value (the snapped
   point is off the chord by ≤ one grid cell, ~0.4 mm on a GR chart); strict bracket `[min z, max z]`;
2. immediately relax the W star: **z descent** on W and free neighbours, bounded by a dimensionless
   prior `w = 1/(σ·span)²` (σ = prior std as a fraction of the local depth bracket);
3. **sliver-repair flips** only: flip iff the worse incident face is below 20° and the flip strictly
   raises the minimum angle (energy gain is not the criterion);
4. keep iff `ΔEU > μ_rel · EU0 / freeEdges` (dimensionless point cost).

Parameters: **σ = 0.05**, **μ_rel = 0.1**, flip threshold **20°**. No chart-specific constant, no
xy, no allowance, no hinge placement. Ablations that lost are listed in §5.

## 3. Answer to the headline question

**Sliver reduction.** Normalised sliver fraction (slivers / faces) falls on all five patches:
P1 4.65%→3.64%, P2 20.9%→15.5%, P3 9.44%→8.19%, P4 41.5%→36.3%, P5 51.3%→38.7%. Raw counts rise on
P1–P3 only because the split adds faces; they fall on P2 and P5. Micro-slivers (<1°) do not
explode: 2→2, 5→3, 18→18, 102→107, 85→74 (fractions fall on every patch). The flips are what
repair slivers; **energy-driven flips are not fidelity-safe** (P1 grid +3.3%) and were replaced by
the sliver rule.

**Isobath smoothness.** Real gains where the source has free interpolation room:
P3 stitched `ISO L=5 meanTurn 39.32°→33.55°`, `kink45 87→76`, `u45 35→24`, `u45m 16→7`;
P4 `ISO L=5 meanTurn 46.33°→32.29°`, `kink45 50→42`, `u45 27→20`;
full JP44MONC `KINK L=2 u45m 124→70 (−44%)`, `u45 428→345`, `ISO L=2 meanTurn 27.18°→24.96°`.
The stitched `maxTurn` is unaffected on most patches (P3 150.9°→154.9° slightly worse, P5
50.1°→30.2° better): the worst turns sit on charted corners/originals, which are immutable.
The ISO card only moves where a level crosses **free** edges; on P1/P2/P5 those cards are charted
contours and stay identical by construction, so the KINK (per-crossed-edge) card is the eye there.
On the **full GR4APP12** chart the gain is not uniform across levels: ISO mean falls at L=2/10/20
(50.48→47.11, 44.01→39.72, 33.60→31.03) and KINK L=10/20 u45m falls (1113→765, 466→292), but
L=2 u45m rises 1227→1351 (17.4%→18.7% of crossed edges). The shallow level is dominated by coastal
detail where the τ-weighted queue spends little budget. NO5D1211 repeats the pattern at L=0.5/2
(u45m 9→30 and 81→91) while its ISO means fall sharply (38.25→34.66, 25.90→20.92, 22.73→17.40).
`u45` (all crossings) falls at every level on every full chart; `u45m` is the mixed one.

**Fidelity (guard ≤ +2% on every patch).** P1 grid **0.2091→0.1998 (−4.4%, better)**;
P2 HOLDREF 143.696→144.093 (**+0.28%**); P3 SOUNDG 4.3133→4.3359 (**+0.52%**);
P5 grid 0.9762→0.9855 (**+0.95%**); P4 has no truth (originals exact).
**Confetti: none observed.** Flat-face count is identical in count and lower in fraction; SOUNDG and
grid errors do not jump; no new dangling/land violations.

**Hard invariants, every run (5 patches × 15 variants + full charts):**
`originals_moved=0`, `bracket_violations=0`, `inverted_tris=0`,
`dangling_interior_ends=0`, `isobath_on_land=0`.

**Budget sensitivity.** The guard is not a knife-edge: P5 at 150/200/300 splits reads grid
0.9847/0.9872/0.9873 (+0.9/+1.1/+1.1%), EU →110/101/80, sliver fraction →33%/31%/28%;
P3 at 200/300 reads SOUNDG 4.3170/4.3161 (+0.09/+0.07%). P1 saturates at 12 kept points under
μ_rel=0.1 — the point cost stops it before the truth turns, which is the mechanism the parameter
exists for.

## 4. Patch table — baseline vs selected

Budget 20 on P1, 100 elsewhere. `sel` = σ0.05 + sliver flips + μ_rel0.1.

| patch | EU0 → EU1 | KINK u45/u45m (level) | KINK max | stitched ISO mean (level) | slivers | micro | fidelity |
|---|---|---|---|---|---|---|---|
| P1 curvy | 8.962 → 5.814 (−35%) | 0/0 → 0/0 (L10) | 36.56→28.20° | 25.12→25.12 (L10) | 4/86→4/110 | 2→2 | grid 0.2091→**0.1998** |
| P2 JP44MONC bank | 59.36 → 27.84 (−53%) | 5/0 → 2/0 (L2) | 76.76→65.37° | 21.44→21.44 (L2) | 71/339→65/419 | 5→3 | HOLDREF +0.28% |
| P3 GR4APP12 strait | 2046.7 → 1426.2 (−30%) | 35/16 → 24/7 (L5) | 150.9→154.9° | 39.32→**33.55** (L5) | 185/1960→177/2160 | 18→18 | SOUNDG +0.52% |
| P4 NO5D1211 wall | 802.1 → 542.9 (−32%) | 27/13 → 20/14 (L5) | 174.21° | 46.33→**32.29** (L5) | 386/931→411/1131 | 102→107 | originals exact |
| P5 trench_80 | 333.4 → 125.0 (−63%) | 2/0 → 0/0 (L200) | 50.09→30.19° | 10.04→10.04 (L200) | 559/1090→499/1290 | 85→74 | grid +0.95% |

P4 has no charted rung in the patch window (stress patch). P5 `ISO L=200` is the charted contour
itself, hence unchanged; the KINK card (gradient turn at crossings) is the sensitive eye there.

## 5. Ablation — what earns its keep, what was purged

`ΔEU` = relative to that patch's baseline; `fid` = worst fidelity change vs baseline. All options
run on all five patches; raw cards in `logs/`.

| mechanism | P1 | P2 | P3 | P4 | P5 | fidelity | verdict |
|---|---|---|---|---|---|---|---|
| split only | −0.0% | −0.0% | −0.0% | −0.0% | −0.1% | 0 | theory: surface-invariant; **purged as an objective**, kept as the placement |
| z only, σ0.05 | −19% | −33% | −19% | −16% | −31% | P1 +2.3%, P3 +0.4%, P5 +0.2% | P1 **veto** at σ0.05 without flips; σ0.02 passes (P1 −0.1%) |
| energy flips only | −31% | −51% | −33% | −28% | −49% | **P1 +3.3% veto** | purged |
| z + energy flips | −39% | −57% | −31% | −29% | −61% | **P1 +3.9% veto** | purged |
| z + **sliver flips** (`sel`) | −35% | −53% | −30% | −32% | −63% | P1 −4.4% | **selected** |
| + xy, 1000-cell step | −44% | −59% | −30% | −45% | −67% | P1 −0.4%, P5 +0.95% | works at a coarse step, but extra DOF and worse P5 truth → purged |
| hinge placement (20% inward) | −34% | — | −32% | — | −65% | P1 −2.4%, P3 +0.4%, P5 +0.5% | slightly better on P3/P5; extra placement DOF + loses exact split invariance → purged |
| `--allow 1.0` (φ_allow) | — | — | −47% of allowed EU | — | −63% | P3 +0.5%, P5 +0.9% | no gain over σ prior → purged |
| order `len` | −25% | −36% | −11% | −5% | −11% | P1 +1.1% | weaker than τ → purged |
| order `sliver` | −16% | −33% | −13% | −4% | −9% | P1 −0.7% | weaker and slow (many rejects) → purged |
| μ_rel 1.0 | −24% | −48% | −36% | −29% | −61% | P1 −3.8% | prunes P1/P2 hard (4/16 points), no gain on P3–P5; μ_rel 0.1 selected |
| minlen floor 1–2 m | — | — | — | −0.1/−1.2% | 0% | — | P4 historical E halves (465→276) but the gain is one patch and the floor is dimensional; left off |

**Greedy vs batch** (same budget, same σ/flips). Greedy reaches a lower EU with fewer points:
P5 greedy 50 points → EU 146.4; batch needs >150 points (EU 155.7) and at 250 points *raises* EU to
169.6. P3 greedy 50 → 1553; batch 150 → 1582. On equal counts greedy EU is lower on every patch
(P2 28.99 vs 41.84; P5 129.3 vs 163.3; P3 1484 vs 1611; P4 584 vs 684). Immediate local relaxation
is what buys the point efficiency; batch is dominated.

## 6. Full real charts

| chart (budget) | verts | ΔEU | stitched ISO mean (levels) | KINK u45/u45m (levels) | fidelity | slivers | #151 | wall |
|---|---|---|---|---|---|---|---|---|
| JP44MONC (1000) | 14043→15043 | −20.3% | L2 27.18→24.96, L10 13.69→13.53 | L2 428/124→345/70, L10 240/5→222/4 | HOLDREF +0.38% | 17.0%→15.5% | 0/0 | 132 s |
| GR4APP12 (1000) | 44994→45994 | −22.8% | L2 50.48→47.11, L10 44.01→39.72, L20 33.60→31.03 | L2 2644/1227→2462/1351, L10 2200/1113→1924/765, L20 1295/466→1111/292 | SOUNDG +0.31%, HOLDREF +0.004% | 14.1%→13.6% | 0/0 | 524 s |
| NO5D1211 (1000) | 11808→12808 | −35.9% | L0.5 38.25→34.66, L2 25.90→20.92, L10 22.73→17.40 | L0.5 206/9→168/30, L2 191/81→151/91, L10 137/68→97/65 | HOLDREF +0.74% | 19.2%→18.4% | 0/0 | 96 s |
| US5BALAD (500) | 7082→7582 | −30.1% | L1.8 17.30→17.30, L3.6 16.23→15.95 | L0 23/0→18/0, L1.8 10/0→5/0, L3.6 118/2→54/0 | originals exact (no L=5 rung) | 20.1%→17.9% | 0/0 | 35 s |
| trench_80 (100) | 563→663 | −62.5% | L160/180/200 unchanged (charted) | L160 0/0, L180 3/0→1/0 max 55.88→46.51, L200 2/0→0/0 max 50.09→30.19 | grid +0.95% | 51.3%→38.7% | 0/0 | 0.5 s |

## 7. A fidelity-metric defect the owner should decide on

The lab's HOLD card samples the **reconstructed** polyline (`deviationStats(recon, ref)`), restarting
the step at every segment. Subdividing an identical polyline changes the sample positions and hence
the number: split-only — a provably surface-invariant refinement — moved P2 HOLD `50.981 → 46.230`
with no geometric change. The production `StripBench` uses the same recon→ref direction.

The subdivision-invariant direction is `ref → recon` (fixed reference points, nearest distance to a
polyline). Added as `HOLDREF` in the lab; it reads 143.696 on both baseline and split-only, and all
variants stay within −0.2%/+0.3%. **Recommendation:** before comparing any two refinement variants on the
hold-out scorecard, switch to `ref → recon` (or to fixed sample points). This changes reported
headline numbers, so it is the owner's call; nothing in production was changed overnight.

## 8. Honest limits

- One night, one operator, fixed budgets (20/100 on patches, 1000/1000/1000/500/100 on full
  charts). No corpus Band-5 run, so the DECISIONS 2026-12-02 promotion rule (geomean < 1.0, no
  cell > +2%, gate image) is **not evaluated**; promotion is not justified. P5's truth is +0.95%
  (inside the guard, worse than naive).
- P1 is an analytic synthetic scene; its truth improvement is real but not evidence about real ENC.
  P4 has no truth in-window. HOLDREF means are large (94–144 m) — only the *stability* of the number
  is used, not its absolute value.
- `maxTurn` stays at charted corners; the mechanism cannot and should not move originals.
- The full-chart loop is O(local) per insertion but rebuilds the whole edge table per mutation:
  JP44MONC 1000 insertions take 132 s, GR4APP12 1000 take 524 s. A production implementation would
  need incremental topology (the lab measures the mechanism, not the final engine).
- No reusable `src/` module was added: the conditional ("if it genuinely wins") is not met against
  the promotion rule, and extracting a generic API from a lab `Patch` would be a YAGNI refactor. The
  lab tool + gates are the artifacts.

## 9. Verification

- `ctest` (build_rel): **2/2 suites pass** (`leadline_tests` 21 s, `gallery_profile_parity`); the
  source tree was not modified, so this is the master baseline.
- `clang-format-18 --dry-run --Werror tools/patch_lab.cpp`: clean. `scripts/lint.sh` scopes
  cppcheck/lizard to `src/` and was not triggered (no src change); the old 5-patch suite
  (`backlog/glm/elastic_kinks/suite.sh`) still prints **byte-identical** historical `E`/`PATCH`
  cards, so the lab changes are additive.
- `archcheck --duplication src`: **66 pairs = master baseline, 0 new clones**.
- Determinism: the selected configuration reruns byte-identically on P3 (only the wall-time field
  differs); all containers are ordered and the queue tie-break is the canonical vertex pair.
- Invariants: every patch run and full-chart run prints `bracket_violations=0`,
  `originals_moved=0`, `inverted_tris=0`; all `--inv` cards read `0/0`.

## 10. Files

- Solver + eyes: `tools/patch_lab.cpp` (`--gs`, `--gs-sigma`, `--gs-flip-sliver`, `--gs-mu-rel`,
  `--gs-xy`, `--gs-batch`, `--gs-order`, `--inv`, `--iso-out`, `HOLDREF`, `micro`).
- Suite: `backlog/glm/greedy_edge_split/matrix.sh` + `summarize.py` (5 patches × 15 variants, 38 s);
  `full_charts.sh` + `summarize_full.py`.
- Raw text eyes: `backlog/glm/greedy_edge_split/logs/`.
- Human-review gates: `gates/greedy_split/P3_GR4APP12_{base,win}.png` and the zoom pair
  `P3_GR4APP12_zoom_{base,win}.png` (the clearest change: the synthetic isobaths around the
  strait wall lose their elbows), `P4_NO5D1211_{base,win}.png`,
  `P5_trench80_{base,win}.png`.
- Journal with every dead end: `backlog/glm/greedy_edge_split/LAB_LOG.md`.
