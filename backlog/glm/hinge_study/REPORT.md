# #195 contour-hinge study — report (2026-12-13)

**Where.** Branch `glm/night-hinge` (worktree `.worktrees/night-hinge`) on top of `57b15d3`. Local commits only:
nothing is pushed, no PR, no merge. At the author's request (2026-12-13) the verdicts are also recorded in
`DECISIONS.md` and `docs/JOURNEY.md` (entries of 2026-12-13), in tickets #195 and #194, and as ticket #196;
`STATUS.md` is unchanged (it makes none of the withdrawn claims).

**Commits.** `de4e999` (Stage-4 zero-curvature mask moved into `interpolate/contour_hinge`), `c341a1e` (P1-kink
release behind `--tension-contour-kink-hinges`), `605484f` (hinge evidence file and oracle release set),
`c502474` (`--iso-lines` in the bench), then this report with the study scripts and ten evidence images. Debug `ctest` was green at
each of them (last run: 3 of 3 targets, `leadline_tests` 117 s). `c341a1e` (235 lines outside `tests/`) and
`605484f` (121) exceed the 50-line guideline of `AGENTS.md`: the rule, its flag, its schema entry and its tests
have no working intermediate state, and the two diagnostics are one change. Known lint note: archcheck
`--duplication` pairs `medianOf` in `contour_hinge.cpp` with a median helper in `geomorph/feature_support.cpp`
(similarity 0.75); extract one shared copy next time either module is touched.

## 0. Results in one page

1. **The dense solve is not converged at the product default of 250 PCG iterations**, and every "hinge off
   improves zone B" number is a transient of that solve. The configuration named in the task (dense, hinge off,
   FC 16, tensionScale 10) scores zone B 66.4 m at 250 iterations and **208.0 m at 5000**; the hinge-on control
   101.9 and 113.9. On the section, its 100 m crossing moves from s = 570 to s = 1753 and the profile grows a
   flat 50.0 m terrace. §2.
2. **Q1, a local hinge criterion: not found.** No chart-only rule and no oracle hinge set meets the success
   criterion, and none can: with a converged solve every hinge release is worse than the control in zone B and
   adds loops. The P1-kink rule (committed, default off) moves zone B by −3.4 m on dense nodes, adds three
   reconstructed components, and does nothing for zone B on default nodes. §2.
3. **Q4, both tripwire hits: found — instrument and population, not a layer.** US5BALAF: 90 % of canonical's
   positional excess comes from 74 truth samples next to one internal triangulation edge; the two surfaces
   differ by at most 8.6 mm. GR3: a tie on the hidden isobath sample by sample (84.7 % untouched); canonical is
   1–2 % behind naive there at every configuration. §3.
4. **Q3: tensionScale 10 is real but small; dense nodes carry more.** At converged default nodes it is better or
   equal on all six measurable charts by 1–2 % (geometric mean of every direction-1 row), mixed on bracketed
   means. Dense nodes are better than default nodes on every chart (about 10 % on bracketed means), at 2–8×
   the time, 3–7× the memory, 1–7 more components per chart, and unconverged on two charts at 2500
   iterations. §4.
5. **Q2: nodes are not what the zone-B shoulder lacks.** Ranked by resolution alone the scheduler puts 13 nodes
   on the shoulder instead of 0, and zone B gets 8 m worse; 200 000 nodes make it 13 m worse. The strip-profile
   heights are worth 8–11 m at the same nodes. The starvation is a design choice of the benefit estimator, not a
   scheduler bug. §5.
6. **The product default is converged** (default nodes): identical records at 250 and 2500 iterations on GR4;
   on US3EC08M 1.1 % of the samples move by more than 5 m. §4.
7. **Side finding.** The corpus chart AU439145 (3 of 17 pairs) cannot be triangulated on the current tree —
   `crossing constraints` abort for naive and canonical alike. The CDT code is `master`'s; the chart file on the
   machine predates the #194 ingest filter. §6. All corpus tables therefore cover 14 pairs. **Fixed on
   2026-12-14: §10 regenerates the corpus and measures all 17 pairs; the §4 values that move are listed there.**

## 1. Frame common to the tables

- **Height reference (note of 2026-12-14).** Every run here used the original-TIN height reference, which was
  the branch default at the time. On master it is opt-in (#161); add `--tension-ref-originals` to reproduce.
- Hidden isobath, same chart: `crossband_bench --holdout 0 --holdout-records PATH`. Direction 1 = sample on the
  hidden rung → nearest reconstructed point, every row, deviation capped at 2 km. Direction 0 the same way (it
  catches spurious loops), reported with the number of reconstructed components (`comps`). "Bracketed recon /
  ref" are the `recon_br_mean` / `ref_br_mean` lines of the log, the form of the 2026-12-12 tables.
- Zone B = direction-1 rows with x ∈ [35, 36) km, y ∈ [41, 42) km (82 samples).
- Main frame: GR4APP12 → GR5V6K03, hidden 100 m rung. "Dense" = `--sched-budget 200000 --sched-spacing-width
  0.05`; "default nodes" = 4096 inserted. "250 iterations" is the product default (`--tension-pcg`).
- One bench run makes **two** solves: the guard solve on the full chart and the holdout solve on the chart
  without the hidden rung. The hidden-isobath numbers come from the holdout solve. `LL_DIAG=1` prints the true
  relative residual `rN/b = |b − Hz| / |b|` of each (`DIAG pcg` lines, guard first); "residual" below means the
  holdout one. The `hinge-rel` count of the `XB surface` line belongs to the guard solve; the evidence file
  (`LL_HINGE_DIAG`) is overwritten by the holdout solve.
- Launcher of every heavy run: `bash backlog/glm/hinge_study/run_capped.sh -m 4096 -t 1200 -n probe/NAME --
  ./build/release/crossband_bench ...`. Log `backlog/glm/hinge_study/runs/<group>/NAME.log`, first line = exact
  command. Summary of a recorded run: `python3 backlog/glm/hinge_study/scripts/summ.py NAME_rec:LABEL:NAME`
  (from the repository root, records under `diag/`).
- Caveat for all of it: zone B lies outside the truth cell (GR5V6K03 covers x 11.73–21.07 km, y 9.81–23.34 km
  of the coarse frame). Its "truth" is the full-chart surface, a denser construction from the same chart: a
  mirror, not independent truth. The coarse chart is also internally inconsistent there (a 93 m sounding east
  of its own 100 m contour). US3EC08M__US5BALAF belongs to the frozen hold-out split; §3.1 diagnoses it and
  tunes nothing on it.

## 2. Q1 — a local hinge criterion. Verdict: **not found**

**Hypothesis.** The hinge (zero curvature at a constrained contour vertex) is right where the depth profile
breaks at the contour and wrong where it continues across it; a per-vertex rule computed from the chart can tell
the two apart. Candidate measured: for a contour edge with a face on each side, compare the P1 gradients of the
two faces; release both endpoints when `|g_shallow − g_deep| ≤ ratio · max(|g_shallow|, |g_deep|)`.

**Code (committed, default off).** `src/interpolate/contour_hinge.{h,cpp}`: `constrainedVertexMask`,
`contourHingeMask`, `countReleasedHinges`; flags `--tension-contour-kink-hinges` and `--tension-contour-kink-ratio`
(default 0.5); diagnostics `LL_HINGE_DIAG=PREFIX` (one row per constrained vertex: `node wx wy cls level known cont
kinkmin gsh gdp release`) and `LL_HINGE_RELEASE=PATH` (a `node`/`release` TSV that overrides the verdicts — an
oracle hinge set). Four tests in `tests/contour_hinge_test.cpp`: the rule on two fixtures, the Stage-4 mask and
the always-hinged coastline, an end-to-end solve through `buildTensionSurface` (originals equal, CDT legal), and
the two diagnostics. Flag off leaves the surface bit-identical (canonical hash `345fb78864677246`, tension
`bed200742310a58d`; 41 `XB` lines and all 31 106 holdout rows equal on GR4). On real data,
`leadline densify GR4APP12.chart out.iso 10 200 --surface canonical` prints `dangling_interior_ends=0
isobath_on_land=0` with the rule off and on (57 024 and 57 067 segments); originals and bracket are covered by
the end-to-end test, not by a real-chart run.

### 2.1 Kink rule and oracle hinge sets at 250 iterations (dense, tensionScale 10)

| hinge set | released | zone B | dir 0 | dir 1 | comps |
|---|---:|---:|---:|---:|---:|
| control (all hinges) | 0 | 101.9 | 93.9 | 105.7 | 14 |
| walls only | 14 711 | 101.9 | 93.9 | 105.7 | 14 |
| walls within 2 km of zone B / within 0.5 km | 355 / 33 | 101.9 / 101.9 | 93.9 / 93.9 | 105.7 / 105.7 | 14 / 14 |
| contour vertices within 2 km of zone B | 366 | 95.3 | 94.5 | 106.3 | 13 |
| … within 4 / 8 / 16 km | 1 494 / 2 757 / 8 031 | 94.5 / 95.9 / 95.0 | 145.0 / 146.8 / 164.4 | 108.4 / 111.1 / 112.7 | 19 / 19 / 17 |
| contour vertices outside 2 km | 24 092 | 111.5 | 162.7 | 109.0 | 25 |
| non-ring contour vertices (`known > 0`) | 20 844 | 105.6 | 120.2 | 102.2 | 22 |
| ring vertices (`known == 0`; none inside zone B) | 3 614 | 67.9 | 156.9 | 110.6 | 19 |
| rings of level ≤ 50 m / ≥ 200 m | 2 262 / 1 352 | 108.6 / 159.4 | 100.8 / 140.2 | 108.7 / 109.0 | 15 / 16 |
| rings within 2 km of zone B | 38 | 102.3 | 93.9 | 105.8 | 14 |
| all contour vertices | 24 458 | 76.0 | 170.8 | 108.1 | 22 |
| all hinges (contours + walls) | 39 169 | 76.0 | 170.8 | 108.1 | 22 |
| kink rule, ratio 0.3 / 0.5 / 0.7 / 1.0 | 6 987 / 10 969 / 14 694 / 25 077 | 107.6 / 107.3 / 105.3 / 105.6 | 124.4 / 123.4 / 121.9 / 120.5 | 106.3 / 106.7 / 105.0 / 102.2 | 19 / 21 / 22 / 23 |
| kink rule 0.5 + FC 16 | 10 969 | 111.3 | 117.7 | 106.1 | 20 |

Released counts of oracle sets are those of the holdout chart; counts of the rule are those of the full chart,
which also has the vertices of the hidden rung.

**Reading.** Walls are irrelevant: identical to the control down to the last digit. Releasing vertices near zone
B moves it by −6.6 m at most. The only sets that reach ≤ 75 m are "all contour vertices" and "all ring vertices",
and no ring vertex lies inside zone B (nearest 474 m from its square, median 27 km): the "gain" is non-local. It
is also non-additive: rings of level ≥ 200 m alone give 159.4, rings of level ≤ 50 m alone 108.6, both together
67.9. Two sets that are each worse than the control cannot add up to a gain by geometry — that pointed at the
solver.

### 2.2 Control: does an effect survive a better-converged solve?

Zone B / dir 0 / dir 1 / comps, dense, tensionScale 10 unless stated, with the holdout residual in brackets.

| hinge set | 250 iterations | 1000 | 2500 | 5000 | 10 000 |
|---|---|---|---|---|---|
| control | 101.9 / 93.9 / 105.7 / 14 [1.29] | 112.9 / 92.8 / 105.8 / 14 [0.26] | 114.1 / 92.2 / 105.4 / 14 [0.096] | 113.9 / 92.2 / 105.4 / 14 [0.028] | — |
| all hinges released, FC 4 | 76.0 / 170.8 / 108.1 / 22 | 119.9 / 166.2 / 109.2 / 24 | 203.6 / 164.6 / 108.6 / 26 | 194.2 / 164.6 / 108.5 / 25 [0.046] | 193.9 / 164.8 / 108.6 / 25 [0.084] |
| all hinges released, FC 16 | 66.4 / 171.1 / 109.4 / 21 [1.77] | — | — | 208.0 / 162.7 / 109.8 / 23 [0.012] | — |
| ring vertices | 67.9 / 156.9 / 110.6 / 19 | 120.8 / 143.5 / 110.5 / 16 | 188.7 / 144.4 / 111.4 / 16 | 195.2 / 144.1 / 110.8 / 16 [0.025] | — |
| contour vertices within 2 km | 95.3 / 94.5 / 106.3 / 13 | — | — | 108.9 / 93.1 / 106.0 / 14 [0.056] | — |
| kink rule 0.5 | 107.3 / 123.4 / 106.7 / 21 [13.6] | 110.6 / 119.8 / 107.3 / 17 | 110.7 / 118.1 / 107.4 / 17 | 110.5 / 118.0 / 107.0 / 17 [0.021] | — |

Default nodes, 2500 iterations (converged): control 105.7 / 119.3 / 122.9 / 12; kink rule 0.5: 105.7 / 122.6 /
125.4 / 12.

At the product default the holdout residual is above 1 in every dense configuration (tensionScale 2.5: 1.02;
10: 1.29; 20: 1.23). The control is stable from 2500 iterations on. Every hinge release moves zone B the other
way as the solve converges, and all-released ends at 194–208 m against the control's 114, with dir 0 about
70 m worse and 9–11 more components. On default nodes, which are converged, the rule leaves zone B where it was
and makes both directions 2.5–3.3 m worse.

**Verdict: not found.** The success criterion (zone B ≤ 75, components ≤ base + 10 %, dir 0 / dir 1 not worse
than hinge-on with the same nodes) is met by nothing, and releasing hinges cannot meet it.

**Self-check.** (a) Control re-run is byte-identical to the first control (`o0_control` against
`ctrl_dense_hingeon`). (b) The 66.4 m cell was first produced by the 2026-12-12 draft build and was re-run on
the committed binary: identical to the last digit (171.067 / 109.394 / 21 / 66.4). (c) Zone B recomputed with a
second piece of code on the raw records: 113.9, 208.0, 101.9, 110.5. (d) Per sample, on the 18 410
direction-1 samples of the hidden rung (same positions for every run):

| change of a sample's deviation between two caps | unchanged (< 0.5 m) | moved > 5 m | moved > 50 m | median | p90 | max |
|---|---:|---:|---:|---:|---:|---:|
| control, 250 → 5000 | 9.4 % | 48.8 % | 3.9 % | 4.8 m | 28.1 m | 270 m |
| control, 2500 → 5000 | 56.1 % | 5.5 % | 0.2 % | 0.4 m | 2.8 m | 93 m |
| all released FC 4, 250 → 5000 | 16.5 % | 42.5 % | 6.1 % | 3.5 m | 32.5 m | 434 m |
| all released FC 4, 5000 → 10 000 | 60.7 % | 6.5 % | 0.6 % | 0.3 m | 3.4 m | 368 m |

**Not shown.** The *mean* of all-released is flat between 5000 and 10 000 iterations (194.2 → 193.9), but
locally 6.5 % of the samples still move by more than 5 m: the mean has plateaued, the isobath has not fully.
Ring vertices still moved +6.5 m in the mean between 2500 and 5000 iterations; FC 16 has no intermediate point.
The true residual is not monotone in the cap (tensionScale 2.5 control: 0.0255 at 2500, 0.222 at 5000;
all-released 0.046 at 5000, 0.084 at 10 000) while the isobath numbers are flat. The residual is not a usable
convergence certificate here; the plateau of the measured quantity is.

### 2.3 What it looks like

Plans of zone B and its surroundings (x 33–37.5 km, y 39.5–43.5 km; coarse contours, the hidden 100 m line with
its samples coloured by deviation, the reconstructed 100 m isobath as a black `+` line), from
`backlog/glm/hinge_study/scripts/plan.py COARSE TRUTH 33000 37500 39500 43500 OUT.png --rec RECORDS --levels
50,100,200`:

| image (in `backlog/glm/hinge_study/img/`) | run | what the reconstructed 100 m isobath looks like |
|---|---|---|
| `zoneB_a_control_250.png` | control, 250 iterations | one smooth line parallel to the hidden one, about 105 m to the deep side; no loops |
| `zoneB_c_control_5000.png` | control, 5000 iterations | the same |
| `zoneB_b_all_released_250.png` | all hinges released, 250 iterations (zone B 76.0) | large spurious loops, one around (35.2–35.9, 41.5–41.7) km, an excursion to x = 36.2 km at y = 40.5 km, meanders inside the window. The mean wins because a looping line wanders into the window |
| `zoneB_e_all_released_fc16_5000.png` | all hinges released, FC 16, 5000 iterations (208.0) | spurious loops of 0.8 × 1.3 km at (35.2–36.0, 41.6–43.0) km and (35.9–37.0, 40.5–43.0) km, a third at (35.3–35.6, 40.5–40.85) km. Visibly inadequate |
| `zoneB_f_kink_rule_5000.png` | kink rule, 5000 iterations | the control inside the window; a cusp at its south end |
| `zoneB_g_contours_within_2km_5000.png` | contour vertices within 2 km, 5000 iterations | the control inside the window |
| `zoneB_i_default_nodes_ts10_2500.png` | default nodes, tensionScale 10, 2500 iterations | runs along the hidden line through the window: the closest of all |

Every hinged dense variant is the same stiff line about 105 m to the deep side: releasing hinges does not bend
it, it breaks it.

The section s40 at convergence (`backlog/glm/hinge_study/img/zoneB_s40_section_converged.png`; table by `scripts/sections_plot.py`; `s` from the
start of the line the 2026-12-12 study used, extended by 300 m: charted 50 m contour near s = 300, charted
100 m contour at s = 520):

| surface | z(400) | z(500) | z(600) | z(700) | where it crosses 100 m |
|---|---:|---:|---:|---:|---:|
| full chart (reference) | 72.4 | 95.1 | 101.2 | 103.2 | 520 |
| default nodes, tensionScale 2.5 | 59.2 | 73.4 | 88.8 | 101.8 | 677 |
| default nodes, tensionScale 10 | 59.2 | 73.4 | 88.8 | 102.4 | 675 |
| dense, tensionScale 2.5, 5000 iterations | 62.9 | 76.5 | 88.3 | 97.7 | 726 |
| dense, tensionScale 10, 5000 iterations | 64.2 | 79.7 | 92.7 | 102.9 | 670 |
| dense, tensionScale 10, hinge off, FC 16, 5000 iterations | 64.6 | 80.2 | 91.0 | 93.3 | **1753** |

With the hinge on, the profile is one straight ramp from the 50 m contour to the 200 m contour: it crosses 100 m
150–206 m deeper-ward than the chart, and neither tensionScale 10 nor dense nodes move it (677 → 675 → 670).
The hinge-off configuration that crossed at s = 570 on 2026-12-12, at 250 iterations, crosses at s = 1753 at
5000 iterations: its profile rises to 93 m, falls back to a flat 50.0 m terrace from s = 1119 to s = 1579,
459 m wide (the lower bracket bound; 20 345 bracket clamps in that solve against 26 564 in the control, of
200 000 nodes), then climbs 150 m in 309 m. That is the converged state of the surface that scored 66 m.

**Next step I would take.** Stop hinge work until the solve has a convergence criterion (true-residual tolerance
with restarts, and the residual in the product log), re-take the dense baseline at convergence, and only then
ask whether any hinge release still has a local effect. The only candidate left is small: contour vertices
within 2 km, zone B 108.9 against 113.9 at 5000 iterations with the same component count.

## 3. Q4 — the tripwire hits. Verdict: **found**, both are instrument or population effects

### 3.1 US3EC08M → US5BALAF (positional truth-isobath metric)

```
./build/release/crossband_bench --coarse data-local/crossband_typed/US3EC08M.chart \
  --truth data-local/crossband_typed/US5BALAF.chart --densify-max-depth 0 --iso-records diag/q4/us5balaf_canon.tsv \
  --variant canonical            # and --variant naive; both again with --iso-lines diag/q4/isolines_<variant>.tsv
# the same pair with --section 24010 254332 23244 255504 PATH, both variants   (exact lines: runs/q4/sec1_*.log)
python3 backlog/glm/hinge_study/scripts/zones_ab.py data-local/crossband_typed/US3EC08M.chart diag/q4/us5balaf_canon.tsv diag/q4/us5balaf_naive.tsv
python3 backlog/glm/hinge_study/scripts/isoplan.py data-local/crossband_typed/US3EC08M.chart data-local/crossband_typed/US5BALAF.chart \
  22900 24400 254200 255100 diag/q4/us5balaf_zones.tsv diag/q4/isolines_canon.tsv diag/q4/isolines_naive.tsv diag/q4/us5balaf_isoplan.png 5.4
```

- 3160 bracketed truth samples. Levels 1.8 m (2025 samples) and 3.6 m (908) are not drawn by the coarse chart:
  canonical = naive there, exactly. Level 5.4 m (227 shared samples): canonical 291.1 m, naive 185.1 m.
- The 2026-12-12 cell "charts-agree zone, 178 points, 884 against 214 m" is **not reproduced** with this
  tooling. By agreement with the coarse 5.4 m contour: `dsame < 50 m`, n = 36: canonical 124.9, naive 162.3;
  `dsame` 50–300 m, n = 191: 322.4 against 189.4. The site sits in the disagreement zone.
- Split by which segment is nearest (recomputed from `--iso-lines`; agrees with the bench to 0.73 m):

| level 5.4 m, 227 samples | n | canonical | naive |
|---|---:|---:|---:|
| canonical closer | 80 | 87.3 | 109.8 |
| naive closer, nearest naive segment = one chord | 74 | 647.3 | 356.2 |
| naive closer, other segments | 73 | 153.6 | 94.4 |

  The chord group carries 21 540 of the 24 060 m·sample of canonical's total excess: **90 %**.
- What the chord is: one isobath segment of naive, 1111 m long, from (23302, 254556) to (24377, 254275). It is
  not a chart edge: the coarse 5.4 m contour has 24 segments with an endpoint in the window and none joins
  these two vertices. It is the ε-offset of an internal triangulation edge between two 5.4 m contour vertices at
  the mouth of a hairpin of that contour. Canonical has no 5.401 m segment at all in the window.
- The pocket inside the hairpin has zero soundings, zero land, zero walls; both surfaces are exactly 5.400
  there. Along the 1.39 km section the two surfaces are equal to better than 0.1 mm except in its first 60 m
  (13 samples), where naive runs 5.40857 → 5.40051 and canonical stays at 5.40000: **the largest depth
  difference is 8.6 mm**. Images, committed: `backlog/glm/hinge_study/img/us5balaf_isoplan_5.4m.png` and `us5balaf_section.png`.
- Canonical inserted 4096 nodes into 180 555 originals (growth 1.023). The face holding the start of the
  section has corners 5.4 / 5.4 / an inserted node at 5.4.

**Diagnosis.** No layer loses on depth. The positional metric extracts the isobath at L + 1 mm precisely so
that a flat false terrace is charged its width; inside a pocket that lies exactly at the level, that rule makes
the reported distance the distance to the *edge of the flat area*. Naive's flat area ends at the internal edge,
350 m from the truth line; canonical's ends 650 m away because one inserted node settled at exactly 5.400. A
depth difference of 8.6 mm is reported as 106 m of mean isobath displacement.

**Not checked.** Which mechanism puts that node at exactly 5.400 (the bracket clamp after the solve or the
settled value): there is no per-node clamp diagnostic.

**Next step I would take.** Flag truth samples whose containing face lies exactly at the level (a pocket, no
information) separately from terraces between two ladder rungs, and report `truth_iso_pos` without them.

### 3.2 GR3CFQQK (hidden isobath, 10 m rung, ladder 5–20 m)

```
./build/release/crossband_bench --coarse data-local/crossband_typed/GR3CFQQK.chart --truth data-local/crossband_typed/GR5QQK08.chart \
  --variant canonical --densify-max-depth 0 --holdout 0 --holdout-records diag/q4/g_GR5QQK08_canonical_rec.tsv \
  --iso-records diag/q4/g_GR5QQK08_canonical_iso.tsv --tension-pcg 2500        # and --variant naive; same for GR5QQK01
```

- The solve is converged (residual 7.8e-11 and 4.0e-12).
- 44 837 direction-1 samples: canonical 80.58 m, naive 79.15 m. Per sample the deviation is identical to better
  than 0.01 m on 37 999 (**84.7 %**); 6838 changed (15.3 %): canonical closer on 2976, farther on 3488; mean on
  the changed set 132.2 against 122.2 m. Components 63 against 65.
- Positional truth-isobath metric, canonical against naive: GR5QQK08 — 5 m 80.2 / 80.2, 10 m 67.8 / 77.5,
  20 m 229.6 / 341.8, 30 m 702.3 / 721.1, 50 m 60.6 / 69.1; GR5QQK01 — 5 m 33.0 / 33.0, 10 m 47.4 / 75.5,
  20 m 83.5 / 102.4, 30 m 145.5 / 148.3, 50 m 51.7 / 223.7.
- On the corpus (§4) canonical is behind naive on GR3CFQQK at every configuration: 1.012–1.018 on every row,
  1.010 on bracketed means with default nodes.

**Diagnosis.** Not a loss that a layer causes: 4096 inserted nodes on a chart with 70 165 originals (growth
1.058) leave most of the hidden rung untouched, and where they reach it the effect is mixed (46 % closer, 54 %
farther). On the truth-isobath measure canonical is closer at every level but one equal. Depth biases are
chart-level and shared (30 m: −9.4 m for both variants). It is the one chart where the tripwire stays marginally
lit; I did not find a site to cut.

## 4. Q3 — is tensionScale 10 real? Verdict: **yes, but small; dense nodes carry more than the tension length**

**Hypothesis to break.** A larger tension length makes the system harder, so the same cap stops the solver
earlier, and the earlier iterate merely looks better.

**GR4, dense (zone B / dir 0 / dir 1 / comps):**

| tensionScale | 250 iterations | 2500 | 5000 | residual at 5000 |
|---|---|---|---|---|
| 2.5 (product default) | 156.4 / 114.3 / 135.7 / 14 | 155.8 / 114.9 / 136.7 / 14 | 156.3 / 114.7 / 136.5 / 15 | 0.222 |
| 10 | 101.9 / 93.9 / 105.7 / 14 | 114.1 / 92.2 / 105.4 / 14 | 113.9 / 92.2 / 105.4 / 14 | 0.028 |
| 20 | 99.6 / 99.6 / 103.5 / 16 | — | — | — |

The hypothesis is literally true — at the same cap the holdout residual is 1.02, 1.29 and 1.23 for tensionScale
2.5, 10 and 20 — and the conclusion does not follow: tensionScale 2.5 is converged already at 250 iterations,
10 still moves (zone B 102 → 114) and stays well ahead of 2.5.

**Corpus, hidden isobath, 2500 iterations, 14 of 17 pairs.** Bracketed recon / ref (m), pairs of one coarse
chart pooled by geometric mean. Naive is the tripwire column, not a quality figure:

| coarse chart | naive | default nodes, tensionScale 2.5 | default nodes, tensionScale 10 | dense, tensionScale 10 |
|---|---:|---:|---:|---:|
| GR3CFQQK | 138.1 / 70.4 | 139.4 / 74.3 | 139.4 / 74.4 | 136.2 / 73.9 |
| GR4APP12 | 136.6 / 129.6 | 119.3 / 122.9 | 114.1 / 117.3 | 92.2 / 105.4 |
| JP34NC8G | 353.4 / 381.5 | 348.0 / 375.6 | 349.8 / 365.4 | 302.5 / 332.2 |
| JP44MONC | 123.7 / 95.4 | 118.8 / 93.7 | 124.1 / 93.5 | 114.3 / 77.5 |
| NO3B1208 | 47.7 / 71.8 | 47.4 / 71.7 | 47.4 / 71.7 | 45.4 / 69.8 |
| US3EC08M | 177.1 / 253.4 | 170.1 / 254.1 | 169.5 / 252.0 | 146.5 / 219.4 |
| AU439145 | aborts (§6) | aborts (§6) | aborts (§6) | aborts (§6) |

Ratio of the mean over every direction-1 row (cap 2 km), geometric mean over unique coarse charts:

| comparison | tune split | hold-out split | per chart |
|---|---:|---:|---|
| tensionScale 10 against 2.5, default nodes | 0.983 | 0.988 | GR4 0.951, JP34 0.985, US3 0.997, GR3 1.000, JP44 0.999, NO3 0.995 |
| dense against default nodes, both tensionScale 10 | 0.950 | 0.965 | GR4 0.906, JP34 0.937, US3 0.962, GR3 0.995, JP44 0.997, NO3 0.994 |
| product default against naive (tripwire) | 0.996 | 0.993 | GR3 1.018, US3 1.006, NO3 0.997, JP44 0.979, JP34 0.987, GR4 0.974 |
| default nodes + tensionScale 10 against naive | 0.979 | 0.981 | GR3 1.018, US3 1.003, JP44 0.978, NO3 0.992, JP34 0.973, GR4 0.926 |
| dense + tensionScale 10 against naive | 0.930 | 0.946 | GR3 1.012, JP44 0.974, US3 0.965, NO3 0.986, JP34 0.911, GR4 0.839 |

- **tensionScale 10 against 2.5:** better or equal on every chart on the all-rows measure, by 1.2–1.7 % as a
  geometric mean, concentrated in GR4 and JP34. On the bracketed means it is mixed: GR4 −4.4 %, JP34 +0.5 %,
  JP44 +4.5 %, the rest within 0.5 %. This agrees with the 2026-12-12 ablation ("tensionScale 10 alone: 0.984
  held-out"). With default nodes it is not a transient: on GR4 the records at 250 and 2500 iterations are
  identical (residual 2.2e-5 at 250).
- **dense against default nodes:** better on every chart at 2500 iterations on both measures (bracketed recon
  0.88 on tune, 0.90 on hold-out). "Dense + hinge + tensionScale 10 is better on all four test charts" stands
  for the whole hidden rung, with numbers close to those measured at 250 iterations. What does not stand is its
  use for zone B (§5) and its all-rows form on GR4: dir 0 is 93.9 at 250 iterations and 114.2 at 5000.
- Dense adds reconstructed components on every chart: GR4 12 → 14, JP34 65 → 68, JP44 17 → 24, US3 31 → 33,
  NO3 131 → 133, GR3 63 → 64.

**Cost and residual (one truth cell per chart; default column at tensionScale 2.5):**

| chart | default nodes: wall / RSS / residual | dense: inserted / wall / RSS / residual |
|---|---|---|
| JP34NC8G | 7.6 s / 125 MB / 8e-11 | 200 000 / 56 s / 823 MB / **0.186** |
| GR3CFQQK | 12.1 s / 165 MB / 4e-12 | 200 000 / 86 s / 1120 MB / 3.6e-4 |
| GR4APP12 | 9.7 s / 127 MB / 1.4e-11 | 200 000 / 74 s / 935 MB / **0.096** |
| US3EC08M | 35.4 s / 370 MB / 0.010 | 200 000 / 119 s / 1062 MB / 0.0059 |
| NO3B1208 | 122 s / 411 MB / 7e-12 | 200 000 / 250 s / 1487 MB / 4.5e-7 |
| JP44MONC | 4.0 s / 70 MB / 2.2e-5 | 106 038 / 31 s / 437 MB / 0.0020 |

Dense costs 2.1–7.7× the wall time and 2.9–7.4× the RSS of default nodes; on JP34NC8G and GR4APP12 its
2500-iteration solve is not converged (residual 0.19 and 0.096).

**Is the product default converged?** Yes, with default nodes. GR4APP12: records at 250 and 2500 iterations
identical to the last digit, at both tension scales. US3EC08M, the stiffest chart (144 242 wall nodes on
180 555 originals): residual 0.173 at 250 iterations, 0.010 at 2500, 1.3e-7 when the solver stops by itself
(before 20 000); between 250 and the converged solve 12 % of the hidden-rung samples move by 0.5 m or more,
1.1 % by more than 5 m (maximum 53 m), the mean by 0.2 m, and nothing after 2500. Residual and isobath disagree
here too.

**Is `--sched-profile` only a PCG init?** No. With `--no-sched-profile` (dense, tensionScale 10, 5000
iterations) the holdout solve has 149 560 free nodes instead of 175 626, nearly every node's height source
changes (`coarse-p1` 199 843 instead of `dean` 152 254), and there are 4× fewer bracket clamps (6847 against
26 564). At convergence the difference on GR4 is small: 114.0 / 90.6 / 105.3 / 13 against the control's
113.9 / 92.2 / 105.4 / 14. So `--no-sched-profile` helps neither because the profile heights are wrong nor
because it is only an init: it changes the allocation (§5), and the effect is neutral.

**Reproducibility.** The product default was run twice on the corpus, in different lanes: 14 of 14 record files
byte-identical (`cmp`).

**Verdict.** tensionScale 10 is real but small at converged default nodes (1–2 %, two charts carry it, one chart
gets worse on bracketed means). It is not promoted here: #161 requires a gate report and a DECISIONS entry, the
hold-out split carries it by 0.7–1.9 % only, and AU439145 is unmeasured. The large gains attributed to it on
2026-12-12 belong mostly to dense nodes, which cost 2–8× the time and 3–7× the memory, add components on
every chart and are unconverged on two of six at 2500 iterations.

Commands, one lane each (`backlog/glm/hinge_study/scripts/corpus.sh TAG PCG_ITERS [flags]`):
`d25 2500`; `d10 2500 --tension-scale 10`;
`z10 2500 --tension-scale 10 --sched-budget 200000 --sched-spacing-width 0.05`; `LL_VARIANT=naive … nv 2500`;
`dnp 2500 --no-sched-profile`; `d10np 2500 --tension-scale 10 --no-sched-profile`. Summary:
`python3 backlog/glm/hinge_study/scripts/corpsumm.py REF_TAG TAG ...`.

## 5. Q2 — shoulder allocation. Verdict: **found: a design choice, measured; nodes are not what the shoulder lacks**

**Design choice, not a bug — by the code's own words.** `soundingBlendAlpha`
(`src/interpolate/insert_generators.cpp:298`): "Weight of the strip profile relative to P1: 0 near charted
soundings (so soundings stay undisturbed), ramping smoothly to 1 in sounding-sparse spans where P1 has no
interior evidence." Inside `max(0.25 · width, 200 m)` of a sounding the proposal height is the P1 height, so
`cand.benefitM = isobathDefectM2(z − zP1, …)` is 0 and a benefit-ranked scheduler never reaches the face. The
scheduler does what it is told; what is missing is a benefit term for resolution need.

**What the scheduler inserts in and around zone B** (GR4, default nodes, tensionScale 2.5, `LL_SCHED_DIAG`;
`diag/q3/sched_*.0.audit.tsv` is the guard solve; window x 35–36 km, y 41–42 km):

| | product allocation | geometry-only control (`--no-sched-profile`) |
|---|---:|---:|
| nodes inserted in the chart | 4096 | 4096 |
| … of which with benefit 0 | 0 | 4048 |
| nodes inserted inside the zone-B window | 3 | 16 |
| … on the shoulder (depth 50–100 m) | **0** | **13** |
| … deeper (100–200 m), proposal depth | 3, at 136.5–142.0 m | 3, at 135.7–145.2 m |
| rejected inside the window: spacing / sounding guard | 29 / 2 | 35 / 6 |

The window holds 85 faces; its 35 shoulder faces (depth 50–100 m, mean edge 50–406 m, median 171 m) are all
`candidate_path`: eligible and never chosen. Ranked by resolution alone the scheduler puts 13 nodes on them,
and 4048 of its 4096 nodes have benefit 0: the ranking has degenerated into the zero-benefit class.

**Does it help?** No. GR4, zone B / dir 0 / dir 1 / bracketed recon / comps:

| nodes | tensionScale | strip profile | iterations | zone B | dir 0 | dir 1 | recon | comps |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| default | 2.5 | on | 2500 | 105.7 | 137.3 | 135.6 | 119.3 | 12 |
| default | 2.5 | off | 2500 | 117.2 | 134.1 | 137.0 | 114.7 | 12 |
| default | 10 | on | 2500 | 101.2 | 129.5 | 129.0 | 114.1 | 12 |
| default | 10 | off | 2500 | 109.3 | 127.3 | 126.1 | 114.3 | 13 |
| dense | 10 | on | 5000 | 113.9 | 114.2 | 116.7 | 92.2 | 14 |
| dense | 10 | off | 5000 | 114.0 | 106.0 | 116.9 | 90.6 | 13 |

The node allocation does not depend on the tension scale (insertion kinds and height sources identical at 2.5
and 10 on four charts), so the journal counts hold for both blocks.

- Resolution alone does not move the shoulder: 13 nodes on it make zone B 8 m worse, 200 000 nodes make it
  13 m worse. Every hinged variant is the same straight ramp across the strip (section in §2.3).
- Height evidence does: the strip profile is worth 8–11 m in zone B at the same nodes.
- On the corpus the geometry-only control is neutral: bracketed recon 0.985 against the same configuration
  with the profile, on both splits at tensionScale 2.5, and 0.994 / 0.991 at tensionScale 10; every row of
  direction 1: 0.995 / 1.000 and 0.982 / 0.992, the sign mixed per chart (tensionScale 2.5: JP34 0.970,
  GR4 1.010, NO3 1.015).
- Dense is not needed for the shoulder. For the whole hidden rung it is worth about 10 % on the bracketed
  measure on every chart.

**What this says about the 2026-12-12 "layer 1".** Scheduler starvation is real as a description (0 nodes on
the shoulder) and irrelevant as a cause: giving the shoulder nodes does not help. The zone-B displacement is
the shape between the 50 m contour and the soundings at 93 / 105 m — a straight chord where the chart has a
steep rise and then a flat terrace — and no hinge setting, tension length or node density changes a straight
chord between two pinned data.

**Not checked.** The journals of the other three test charts; the dense journals.

## 6. Side finding: AU439145 cannot be triangulated on the stale chart (resolved 2026-12-14, §10)

```
./build/release/crossband_bench --coarse data-local/crossband_typed/AU439145.chart --truth data-local/crossband_typed/AU5CPT01.chart \
  --variant naive --densify-max-depth 0 --holdout 0
# terminate called after throwing an instance of 'std::runtime_error'
# what():  delaunayConstrained: crossing constraints unsupported (v1, single chart)
./build/release/crossing_audit data-local/crossband_typed/AU439145.chart
# crossing pairs: 27   DEPCNT@0 x WALL 14, DEPCNT@2 x WALL 9, DEPCNT@5 x WALL 1, WALL x WALL 3
```

- Holds for naive and canonical, at tensionScale 2.5 and 10, at 250 and 2500 iterations, default and dense
  nodes: every run exits 134.
- `git diff --stat master..HEAD -- src/cdt_input.cpp src/cdt.cpp src/chart.cpp src/quantizer.cpp` is empty:
  the chart-to-CDT code is `master`'s; the hinge work did not touch it.
- **Cause: the chart file is stale, not the code.** No committed change to the chart-to-CDT code (`cdt.cpp`,
  `cdt_input`, `chart`, `quantizer`, `densify`, `crossband_bench`, `crossing_audit`) lies between `dc40ba2` (the
  tree of 2026-12-11/12) and `origin/master`. The shared copy was written on 2026-12-08 22:12 UTC, nine hours
  before the #194 filter (`a201127`, 2026-12-09 07:36 UTC), and has 375 `WALL` records (311 `COASTLINE`, 64
  `QUAY`) where the filtered chart has 319. The runs of 2026-12-11/12 did not use this set: their logs give
  `wall-nodes` 143 400 for US3EC08M against 144 242 in this study (GR4APP12 and JP34NC8G agree: 14 711 and
  26 986), and 37 297 for AU439145, where this file has 37 724 wall vertices. That set is gone. An earlier
  version of this section said the salvaged corpus had run "the same file on an older binary"; that was wrong.
- One pair of the tune split and two of the hold-out split are unmeasured until #196 regenerates the charts.

**Resolved 2026-12-14 (#196).** The charts are regenerated with the merged post-#194 converter (§10): AU439145
has 319 walls and `crossing_audit` reports 0 crossing pairs, every lane reaches its summary lines, and the
regenerated charts reproduce the `wall-nodes` counts of the 2026-12-11/12 set, so the corpus content behind §4 is
identified rather than missing.

## 7. What is not checked

- Q1 is GR4 only: the kink rule and the oracle sets were not run on JP34NC8G, JP44MONC or GR3CFQQK, nor on
  the corpus.
- The convergence plateau for hinge-off configurations other than FC 4; local motion behind the flat mean; why
  the true residual is non-monotone in the cap and why it stays at 1e-2 on US3EC08M with 4096 free nodes.
- Which mechanism puts the US5BALAF node at exactly 5.400 (§3.1).
- How the typed set of 2026-12-11/12 differed from the shared one on AU439145 and US3EC08M (§6): that set is
  gone.
- A site on GR3CFQQK where canonical loses to naive (§3.2): the corpus says 1–2 % behind, everywhere and
  nowhere in particular.
- Zone B has no independent truth (§1).
- The dense tensionScale 2.5 corpus; scheduler journals outside GR4; the positional metric on the corpus
  (records were written, `.iso.tsv`, not analysed).
- Product invariants with the rule on real charts beyond the two the CLI prints (originals, bracket): not run.

## 8. Proposed wording

### 8.1 `DECISIONS.md` entry (proposal; written on 2026-12-13 — the entry in the file adds the default-nodes
kink-rule result, the bracketed-means mix, the public source and the cost note)

> ## 2026-12-13 — a fixed PCG cap is not a convergence criterion (#195 contour-hinge study)
>
> **Decision.** (1) Nothing is promoted: no hinge release, no `tensionScale` change, no dense-node
> configuration; the product default is unchanged. (2) A tensioned solve with a dense node set may be quoted
> only together with the true relative residual of the holdout solve (`LL_DIAG=1`, second `DIAG pcg` line)
> and only after the measured quantity has stopped moving under a longer cap. (3) The 2026-12-11/12 results
> "zone B 106 → 66 m (dense, hinge off, FC 16, tensionScale 10)" and "the contour hinge is the layer that
> keeps the slope of the neighbouring strip from the free nodes" are withdrawn as solver transients: at the
> default cap of 250 iterations the holdout residual is above 1 and 49 % of the hidden-rung samples move by
> more than 5 m before the solve settles; at 5000 iterations hinge-off gives zone B 194–208 m against 114 for
> the control, draws spurious loops and puts a flat 50.0 m terrace on the section.
>
> **Evidence.** `backlog/glm/hinge_study/REPORT.md` §2 and §5; plans `backlog/glm/hinge_study/img/zoneB_*.png`; section
> `backlog/glm/hinge_study/img/zoneB_s40_section_converged.png`; exact commands in the first line of `backlog/glm/hinge_study/runs/*/*.log`.
>
> **Rollback condition.** None: the product is not changed.
>
> **Next.** Give the solve a convergence criterion (true-residual tolerance with restarts), print the
> residual in the product path, re-take the dense baseline, and only then re-ask the hinge question.

### 8.2 `#195` ticket (proposal; its findings are in the ticket since 2026-12-13 — the re-scope still needs the
author)

> **Re-scope after the 2026-12-13 contour-hinge study.**
> - The three "layers" of zone B (scheduler starvation, contour hinge, harmonic share) were measured on a
>   dense solve that is not converged at the default cap. Layer 2 does not hold as stated; layer 1 is real as
>   a description and irrelevant as a cause; layer 3 holds in part (tensionScale 10: 1–2 % at converged
>   default nodes).
> - With default nodes, which are converged, the hidden 100 m isobath of GR4APP12 deviates by 105.7 m in
>   zone B at tensionScale 2.5 and 101.2 m at tensionScale 10. Dense nodes make it worse (113.9 and 156.3).
>   Releasing contour hinges makes it worse again (194–208) and creates spurious loops. The P1-kink rule
>   (`--tension-contour-kink-hinges`, default off) moves zone B by −3.4 m on dense nodes and adds three
>   reconstructed components.
> - Giving the zone-B shoulder the nodes the scheduler was refusing (13 instead of 0) makes zone B 8 m worse.
>   The shoulder needs a height source, not nodes.
> - The positional truth-isobath tripwire at US3EC08M__US5BALAF is a pocket artefact (one internal edge
>   1.1 km long; the two surfaces differ by at most 8.6 mm). At GR3CFQQK canonical is 1–2 % behind naive on
>   the hidden isobath at every configuration; no site found.
> - New definition of done:
>   1. Solver: a convergence criterion, and the true residual in the product log.
>   2. Instrument: truth samples inside a pocket that lies exactly at the level are flagged and reported
>      separately from ladder terraces.
>   3. AU439145 aborts in `delaunayConstrained` (`crossing constraints`) on the current tree, naive included:
>      fix before any corpus claim is repeated.
>   4. Only then: a height source for shoulders between a contour and nearby soundings, judged at
>      convergence on the four test charts.

## 9. Files

- Evidence images (committed, `backlog/glm/hinge_study/img/`, ten files, 0.6 MB): the seven zone-B plans of
  §2.3, the section `zoneB_s40_section_converged.png`, and for US5BALAF `us5balaf_isoplan_5.4m.png` and
  `us5balaf_section.png`. Full-size renders and every other image stay in `diag/`.
- Study scripts (committed), `backlog/glm/hinge_study/scripts/`: `summ.py` (one recorded run), `corpsumm.py`
  (corpus tables), `plan.py` (plan of a window with a holdout record), `chartwin.py` (chart features in a
  window), `sections_plot.py` (zone-B section), `zones_ab.py`, `section_plot.py`, `isoplan.py` (truth-isobath
  A/B, section, isobath plan), and the lane scripts that hold the exact commands: `batch8.sh`, `batch9.sh`
  (PCG sweep), `laneA.sh` … `laneG.sh`, `corpus.sh`, `build_test.sh`. Added by this study; the 2026-12-12
  scripts (`multi.py`, `tune.py`, `zb_scan.py`, `zb_trace.py`, `pos_ab.py`) stay as they were. The scripts read
  exported records and draw; they compute no geometry.
- `run_capped.sh`: the launcher every heavy run went through. `IDLE_TASK.md`: the task this study answers.
- Records (untracked, about 950 MB, not for git): `diag/q1/` (hinge sets, PCG sweep), `diag/q2/` (zone-B
  sections), `diag/q3/` (corpus records, scheduler journals), `diag/q4/` (US5BALAF and GR3 records).
- Logs of every run, first line = exact command: `backlog/glm/hinge_study/runs/` (ignored, as
  `backlog/glm/channel_study/runs/` is).
- Salvage of the 2026-12-11/12 session, read only: `data-local/ref_195_diag/`.
- Deleted: `CONTINUATION.md` of the interrupted run (this report replaces it) and the draft patch
  `q1_draft_2026-12-12.patch` (every row measured with the draft was re-run on the committed binary).

## 10. Addendum 2026-12-14 (#196): the corpus is regenerated, all 17 pairs measured

Supersedes the "AU439145 aborts" row of §4 and the side finding of §6; §5's conclusions are untouched.

**Chart set.** `data-local/crossband_typed_194/` (gitignored), 24 cells converted from `data/enc/crossband/*.000`
by the merged post-#194 `tools/enc_to_chart.py`, plus AU439145 again through `tools/ingest_s57.py` as #194 did.
AU439145: SHA-256 `1b639d8dbc5c238819a3d8fb341ad0e80857b4226eb6945639ec258b9748e913`, 319 `WALL` records
(311 `COASTLINE`, 8 `QUAY`) against 375 (311 + 64) in the copy §4 used. `crossing_audit`: `crossing pairs: 0`
over 277 385 constraint segments (shared copy: 27), and 0 on all seven coarse charts. All three AU pairs reach
their summary lines in all four lanes — #194's open smoke item.

**This content is what §4 measured.** `wall-nodes` from the regenerated charts: US3EC08M 143 400, GR4APP12
14 711, JP34NC8G 26 986, AU439145 37 297 — the counts in the 2026-12-11/12 logs, not the shared copy's
144 242 and 37 724.

**Difference from the shared set, all 23 charts.** 10 byte-identical: GR3CFQQK, GR4APP12, JP34NC8G, NO3B1208,
NO5E1209, GR5QQK01, GR5V6K02, GR5V6K03, JP54MOND, US5BALAE. The other 13 differ only by removed `QUAY` records —
the open CATSLC 4 piers of #194 — with no added wall and byte-identical `CONTOUR`/`SOUNDING`/`DEPARE`/`LAND`
blocks (block-level diff, not hash-only): AU439145 −56 (375 → 319), AU5CPT01 −11 (17 → 6), AU5HAS01 −125
(151 → 26), AU5HIN01 −5 (27 → 22), GR5QQK08 −33 (231 → 198), JP44MONC −25 (205 → 180), JP54NC8H −10 (302 → 292),
JP54NC8J −60 (262 → 202), JP54MONC −1 (6 → 5), NO5D1211 −1 (106 → 105), NO5D1311 −1 (96 → 95), US3EC08M −316
(845 → 529), US5BALAD −5 (11 → 6), US5BALAF −216 (382 → 166). The two converters also agree on AU439145's wall
count (319 each). One converter-internal note: the `distinct source vertices` line of `enc_to_chart.py` now
counts SLCONS parts that are still dropped (CATSLC 1/12/13 and unset), because #194 moved the `grid()` call into
`line_parts`; it is a diagnostic counter, no chart content depends on it.

**Lanes.** Same commands as §4's `corpus.sh`, with `--tension-ref-originals` added: on `master` the original-TIN
height reference is opt-in since #161, and §4 ran it as the branch default. 2500 PCG iterations,
`--densify-max-depth 0 --holdout 0`, `LL_DIAG=1`, each run through `run_capped.sh -m 4096` (wall time and peak
RSS in the log, `runs/q3/<tag>__<pair>.log`).

Hidden isobath: direction-1 mean / direction-0 mean / reconstructed components / wall seconds. Direction-1
samples and the deviation of a coarse chart do not depend on the truth cell, so pairs sharing a coarse chart
share those columns:

| pair | split | d1 samples | naive | default 2.5 | default 10 | dense 10 |
|---|---|---:|---|---|---|---|
| `JP34NC8G__JP54NC8H` | tune | 35166 | 417.0 / 591.9 / 61 / 2 | 411.8 / 588.9 / 64 / 7 | 405.6 / 589.7 / 65 / 11 | 380.0 / 471.3 / 68 / 55 |
| `GR3CFQQK__GR5QQK01` | tune | 44837 | 79.1 / 249.3 / 65 / 4 | 80.6 / 250.4 / 63 / 12 | 80.5 / 250.4 / 63 / 18 | 80.1 / 248.9 / 64 / 83 |
| `GR4APP12__GR5V6K02` | tune | 18410 | 139.3 / 153.4 / 13 / 2 | 135.6 / 137.3 / 12 / 10 | 129.0 / 129.5 / 12 / 10 | 116.8 / 114.4 / 14 / 72 |
| `AU439145__AU5CPT01` | tune | 109747 | 164.5 / 182.0 / 111 / 15 | 164.7 / 186.5 / 110 / 105 | 165.4 / 186.9 / 110 / 98 | 159.5 / 195.9 / 109 / 241 |
| `US3EC08M__US5BALAD` | tune | 68188 | 411.8 / 247.5 / 33 / 7 | 414.2 / 248.3 / 31 / 34 | 413.0 / 248.7 / 31 / 37 | 397.9 / 228.0 / 33 / 126 |
| `NO3B1208__NO5D1211` | hold-out | 184546 | 405.0 / 211.5 / 133 / 24 | 403.9 / 212.3 / 134 / 131 | 401.7 / 209.8 / 131 / 126 | 399.3 / 198.4 / 133 / 257 |
| `NO3B1208__NO5D1311` | hold-out | 184546 | 405.0 / 211.5 / 133 / 29 | 403.9 / 212.3 / 134 / 118 | 401.7 / 209.8 / 131 / 123 | 399.3 / 198.4 / 133 / 263 |
| `NO3B1208__NO5E1209` | hold-out | 184546 | 405.0 / 211.5 / 133 / 22 | 403.9 / 212.3 / 134 / 129 | 401.7 / 209.8 / 131 / 119 | 399.3 / 198.4 / 133 / 259 |
| `JP44MONC__JP54MONC` | hold-out | 11572 | 95.3 / 184.8 / 14 / 1 | 94.3 / 179.4 / 18 / 4 | 94.1 / 179.1 / 17 / 4 | 92.9 / 178.3 / 23 / 33 |
| `JP44MONC__JP54MOND` | hold-out | 11572 | 95.3 / 184.8 / 14 / 1 | 94.3 / 179.4 / 18 / 4 | 94.1 / 179.1 / 17 / 4 | 92.9 / 178.3 / 23 / 33 |
| `JP34NC8G__JP54NC8J` | hold-out | 35166 | 417.0 / 591.9 / 61 / 2 | 411.8 / 588.9 / 64 / 7 | 405.6 / 589.7 / 65 / 7 | 380.0 / 471.3 / 68 / 58 |
| `GR3CFQQK__GR5QQK08` | hold-out | 44837 | 79.1 / 249.3 / 65 / 4 | 80.6 / 250.4 / 63 / 13 | 80.5 / 250.4 / 63 / 12 | 80.1 / 248.9 / 64 / 86 |
| `GR4APP12__GR5V6K03` | hold-out | 18410 | 139.3 / 153.4 / 13 / 2 | 135.6 / 137.3 / 12 / 10 | 129.0 / 129.5 / 12 / 10 | 116.8 / 114.4 / 14 / 72 |
| `AU439145__AU5HAS01` | hold-out | 109747 | 164.5 / 182.0 / 111 / 15 | 164.7 / 186.5 / 110 / 99 | 165.4 / 186.9 / 110 / 98 | 159.5 / 195.9 / 109 / 239 |
| `AU439145__AU5HIN01` | hold-out | 109747 | 164.5 / 182.0 / 111 / 15 | 164.7 / 186.5 / 110 / 97 | 165.4 / 186.9 / 110 / 98 | 159.5 / 195.9 / 109 / 234 |
| `US3EC08M__US5BALAE` | hold-out | 68188 | 411.8 / 247.5 / 33 / 7 | 414.2 / 248.3 / 31 / 34 | 413.0 / 248.7 / 31 / 34 | 397.9 / 228.0 / 33 / 122 |
| `US3EC08M__US5BALAF` | hold-out | 68188 | 411.8 / 247.5 / 33 / 7 | 414.2 / 248.3 / 31 / 35 | 413.0 / 248.7 / 31 / 36 | 397.9 / 228.0 / 33 / 132 |

Bracketed recon / ref (m), pairs of one coarse chart pooled by geometric mean — the form of the §4 table:

| coarse chart | naive | default nodes, tensionScale 2.5 | default nodes, tensionScale 10 | dense, tensionScale 10 |
|---|---:|---:|---:|---:|
| GR3CFQQK | 138.1 / 70.4 | 139.4 / 74.3 | 139.4 / 74.4 | 136.2 / 73.9 |
| GR4APP12 | 136.6 / 129.6 | 119.3 / 122.9 | 114.1 / 117.3 | 92.2 / 105.4 |
| JP34NC8G | 353.4 / 381.5 | 348.0 / 375.6 | 349.8 / 365.4 | 302.5 / 332.2 |
| JP44MONC | 123.5 / 95.4 | 117.8 / 94.6 | 122.5 / 94.4 | 118.3 / 81.6 |
| NO3B1208 | 47.7 / 71.8 | 47.4 / 71.7 | 47.4 / 71.7 | 45.4 / 69.8 |
| US3EC08M | 177.0 / 253.2 | 170.7 / 254.1 | 170.3 / 253.8 | 144.9 / 218.8 |
| **AU439145** | **147.1 / 62.2** | **147.3 / 59.8** | **147.2 / 59.9** | **159.8 / 67.7** |

Ratio of the mean over every direction-1 row, geometric mean over pairs of a coarse chart, then over charts.
The §4 values (14 pairs) are in parentheses where they change:

| comparison | tune | hold-out | per chart |
|---|---:|---:|---|
| tensionScale 10 against 2.5, default nodes | 0.987 (0.983) | 0.993 (0.988) | JP34 0.985, GR3 0.999, GR4 0.951, **AU 1.004**, US3 0.997, NO3 0.995, JP44 0.998 |
| dense against default nodes, both tensionScale 10 | 0.940 (0.950) | 0.964 (0.965) | JP34 0.923, GR3 0.994, GR4 0.861, **AU 0.968**, US3 0.961, NO3 0.989, JP44 0.985 |
| product default against naive (tripwire) | 0.997 (0.996) | 0.997 (0.993) | GR3 1.019, US3 1.006, **AU 1.001**, NO3 0.997, JP44 0.990, JP34 0.988, GR4 0.973 |
| default nodes + tensionScale 10 against naive | 0.984 (0.979) | 0.990 (0.981) | GR3 1.018, **AU 1.005**, US3 1.003, NO3 0.992, JP44 0.987, JP34 0.973, GR4 0.926 |
| dense + tensionScale 10 against naive | 0.938 (0.930) | 0.961 (0.946) | GR3 1.013, NO3 0.986, JP44 0.975, **AU 0.970**, US3 0.966, JP34 0.911, GR4 0.838 |

**AU439145, the pair that had no number.** 109 747 direction-1 samples, 240 119 contour segments, 2687 soundings.

| lane | wall | RSS | PCG iterations (guard / holdout) | holdout residual rN/b |
|---|---:|---:|---|---|
| naive | 14.5–14.9 s | 378 MB | — | — |
| default 2.5 | 97–105 s | 598–617 MB | 143 / 149 | 4.7e-11 / 3.0e-11 |
| default 10 | 98 s | 611–617 MB | 426 / 446 | 3.5e-11 / 2.5e-11 |
| dense 10 | 234–241 s | 1.87 GB | 2500 / 2500 (cap) | 7.0e-4 / 1.1e-3 |

It is the only chart where dense is worse than default nodes on the bracketed measure (recon 159.8 against
147.3, +8.5 %) while better on direction 1 (0.968). Like JP34NC8G and GR4APP12, its dense solve is unconverged at
the 2500-iteration cap.

**What this changes in the §4 verdicts.**

1. "tensionScale 10 is better or equal on every chart" becomes **six of seven**: AU439145 is 0.4 % worse on
   direction 1 and −0.1 m on bracketed recon. The split geometric means and the "real but small, 1–2 %" reading
   hold.
2. Dense against default nodes is still better on every chart (AU 0.968). Dense against naive now carries
   AU439145 (0.970) and the hold-out split moves 0.946 → 0.961; still not a promotion case at 2–8× the cost,
   an unconverged 2500-iteration cap on three charts, and more components on every chart.
3. The tripwire reading is unchanged: product default 0.997 on both splits, half the charts within ±1 %.
4. Four cells moved because their charts lost pier walls, not because of a layer: JP44MONC bracketed d25
   118.8 → 117.8, d10 124.1 → 122.5, dense 114.3 → 118.3; US3EC08M dense 146.5 → 144.9 and 219.4 → 218.8;
   NO3B1208 and GR3CFQQK by ≤ 0.1. No comparison changes direction.
5. §4's reproducibility check extends to the new chart: a second `d25` run of `AU439145__AU5CPT01` wrote a
   byte-identical `.rec.tsv` and `.iso.tsv` (`cmp`).

**Reproduce.**

```
/tmp/leadline-s57-venv/bin/python tools/enc_to_chart.py data/enc/crossband/CELL.000 \
  data-local/crossband_typed_194/CELL.chart      # OGR_S57_OPTIONS="SPLIT_MULTIPOINT=ON,ADD_SOUNDG_DEPTH=ON"
ln -s crossband_typed_194 data-local/crossband_typed
bash backlog/glm/hinge_study/scripts/corpus.sh nv  2500 --tension-ref-originals
bash backlog/glm/hinge_study/scripts/corpus.sh d25 2500 --tension-ref-originals
bash backlog/glm/hinge_study/scripts/corpus.sh d10 2500 --tension-scale 10 --tension-ref-originals
bash backlog/glm/hinge_study/scripts/corpus.sh z10 2500 --tension-scale 10 --tension-ref-originals \
  --sched-budget 200000 --sched-spacing-width 0.05
python3 backlog/glm/hinge_study/scripts/corpsumm.py d25 d25 d10 z10 nv   # and with nv as REF_TAG
```

The conversion environment is a throwaway venv (pyogrio 0.13.0, geopandas 1.2.1, shapely 2.2.0, numpy 2.5.5 on
Python 3.14), outside the repository.

**Not checked.** Shape quality of an AU439145 surface by eye (no gate image; only the corpus scalars); the
`.iso.tsv` positional metric on the corpus, as before; nothing of the pinned product default changed, so no
promotion evidence is claimed here.
