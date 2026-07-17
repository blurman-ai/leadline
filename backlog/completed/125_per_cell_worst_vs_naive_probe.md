# 125 — Per-cell worst-vs-naive probe: find where naive fails hardest, test geomorph THERE

**Status:** wip · **Start Date:** 2026-07-17 · **Author steer:** 2026-07-12 ("возьми в разных участках,
например 25 точек — в центрах ячеек 5 на 5; и найди там точку сетки максимально отстоящую от наива; и там
посчитай геоморф. сделай отдельную задачу для сонета") · **Owner:** —

## 1. Context and goal

An average hides the point. The full-field eye (`case1_field v2`) reports, over all 40 401 v2 truth
nodes, **mean |err|: naive 0.374 m, geo(mls) 0.521 m, case1 0.556 m** — i.e. both estimators are, on
average, WORSE than plain naive. That looks like "naive wins," but it is the wrong question. Naive is
exact at chart nodes and near-linear-good on gentle slopes, so a mean over the whole field is dominated
by easy terrain where naive cannot lose. The estimator only has something to prove **where naive is
bad**: in the middle of a large sounding-free face, over a curved feature, where linear interpolation
cuts the corner.

Measured this session (hand sweep, uncommitted `point_lab --method`): naive's worst spots are the pit
flank (**naive −0.86 m**, while mls over-deepens to −1.33 and Clough-Tocher recovers to **+0.01**), the
escarpment knee (**naive +0.74**), the bank flank (**naive +0.47**). These are the nodes that matter,
and a hand sweep finds them by luck. This task **mechanizes** the search so no region is missed and the
verdict is falsifiable: partition the domain into cells, in each cell find the truth node where naive is
**maximally wrong**, and report every estimator there. The trap this closes is the one the author caught
this session — sampling a densely-supported column (isobaths crossing every few metres → tiny faces)
made naive look "almost ideal" at ±0.03 m. The per-cell argmax makes that bias impossible by
construction (memory: worst-case-not-average).

## 2. The idea, precisely

```
cells = partition domain into cellsX × cellsY rectangles (default 5 × 5 = 25)
for each truth-grid node (i, j) inside the mesh hull:
    naive = baryDepth(face, q);  err = | naive − truth(i,j) |
    cell  = (floor(x / cellW), floor(y / cellH))
    keep, per cell, the node with the MAX err          # "точку максимально отстоящую от наива"
for each cell's winning node q*:
    report truth, naive, and each estimator at q*:      # "там посчитай геоморф"
        geo   = geomorphDepthAt(q*)                     # production Stage-4 read (mls today)
        hss   = zByRule(Hss,  q*)
        case1 = zByRule(Case1, q*)
    (optional --method: geo = tangent / clough-tocher variant, §8)
```

The metric is **max |naive − truth| over truth-grid nodes in the cell** — the author's exact wording,
not a proxy (do not substitute "max |geo − naive|", "face size", or "distance to nearest node"; those
are different questions — see §8 for the one legitimate variant, gated behind a flag). The output answers
the one question the mean cannot: **at the point where naive is worst in each region, does geomorph
recover it, and by how much?**

## 3. Glossary (for the executor — do not assume repo jargon)

- **naive / P1** — `baryDepth(tin, face, q)` in [src/interpolate/sample.cpp](../../src/interpolate/sample.cpp):
  linear barycentric interpolation of the containing face's 3 corner depths. The no-geomorph baseline.
- **geo / geomorph** — `geomorphDepthAt(mesh, wf, face, q)` in [src/stage4.cpp](../../src/stage4.cpp):
  the production Stage-4 depth read (wall-aware; else the anisotropic-MLS estimator).
- **truth** — held-out dense ground truth, `LabScene.truth` (a `TruthField`, 401×401 @ 2.5 m for v2),
  never a pipeline input. `truth.at(i,j)`, `truth.worldX(i)`, `truth.worldY(j)`.
- **scene / LabScene** — `buildLabScene("v2")` in [src/validate/lab_scene.cpp](../../src/validate/lab_scene.cpp):
  bundles the BEFORE `Stage4Mesh mesh` and its `TruthField truth`.
- **ProbeEnv** — the bundle one probe reads: `{mesh, wf, ll, truth}`
  ([src/validate/point_probe.h](../../src/validate/point_probe.h)). `wf = buildWallField(...)`,
  `ll = buildLevelLines(mesh.chart)`.
- **zByRule / ZRule** — the estimator selector (P1/Geo/Hss/Case1/Explicit) in
  [src/validate/point_probe.cpp](../../src/validate/point_probe.cpp); `zByRule(env, rule, face, q)`.
- **fieldAudit** — the EXISTING whole-field walk in point_probe.cpp that buckets every truth node by
  the Case1 route and sums errors. **This task's walk is a sibling of `accumulateFieldNode`** — reuse
  its node-evaluation shape, do not paste a second copy (archcheck `--duplication`; memory #110 dedup).
- **locateFace** — `locateFace(dcel, q, hint)` walks to the face containing grid point `q`; `<0` outside
  the hull. Pass the previous face as `hint` for a warm walk (the field walk is index-ordered, so the
  hint is almost always adjacent — keep it, it is the difference between O(n) and O(n·√n)).

## 4. Architecture

- **New library function** in `src/validate/point_probe.{h,cpp}` (same module as `fieldAudit`, its
  natural sibling):
  ```cpp
  struct CellWorst {
    int col = 0, row = 0;         // cell indices (col in x, row in y)
    int n = 0;                    // truth nodes seen in this cell (0 => cell all land/outside hull)
    double x = 0.0, y = 0.0;      // world coords of the worst-naive node
    double truth = 0.0, naive = 0.0;
    double absNaiveErr = 0.0;     // = |naive − truth|, the per-cell maximum
    double geo = 0.0, hss = 0.0, case1 = 0.0;  // estimator VALUES at that node (agent computes err = est − truth)
  };
  // Row-major, size cellsX*cellsY; a cell with n==0 is still emitted (absNaiveErr=0) so the grid is complete.
  [[nodiscard]] std::vector<CellWorst> worstVsNaivePerCell(const ProbeEnv &env, int cellsX, int cellsY);
  ```
  Cell bounds from the truth field extent (`truth.worldX(0)..worldX(nx-1)`, same in y). Assign a node to
  a cell by `col = clamp((x−x0)/cellW, 0, cellsX−1)`. Single index-ordered walk with a warm `hint`,
  exactly like `fieldAudit`. Report estimator **values** (not pre-differenced errors) so the tool stays a
  pure measurer and the agent forms `err = value − truth` and the verdict (canon #100 — the instrument
  never prints "better/worse").
- **New thin CLI** `tools/worst_cell.cpp` (mirror `tools/case1_field.cpp` — read scene, build env, call
  the function, print), registered in CMake next to `case1_field`. Args: `worst_cell [v1|v2] [cellsX]
  [cellsY]` (default `v2 5 5`). No plotting, deterministic.

## 5. What to report (stdout, agent-operable)

Two blocks:
1. **The 5×5 grid** — one glyph per cell laid out row×col, each showing `absNaiveErr` (so the spatial
   pattern of naive's failure is visible at a glance): e.g. a fixed-width table of `%.2f`.
2. **Per-cell detail lines**, one per cell, sorted by `absNaiveErr` descending:
   ```
   cell(col,row) worst@(x,y) n=... | truth T | naive +e_na | geo +e_geo | hss +e_hss | case1 +e_c1
   ```
   where `e_* = value − truth` (signed). End with a summary the agent reads for the verdict:
   `cells where geo beats naive at the worst node: K/25 | mean absNaiveErr over cells | max absNaiveErr @cell`.

The tool prints numbers only. The agent writes the verdict row into this task's session table (§7) and
decides "does geomorph earn its keep where naive is worst?" — the tool must NOT.

## 6. Промер (the verification instrument — this task is under-specified without it)

`tests/point_probe_test.cpp` gains cases asserting the finder does what it claims (memory:
task-needs-check-sounding):
- **argmax correctness (synthetic):** on a hand-built tiny env where naive error is known to peak at one
  node, `worstVsNaivePerCell(...,1,1)` returns exactly that node and `absNaiveErr` equal to the known
  peak (±1e-9). This is the load-bearing test — it proves the tool finds the MAX, not just some node.
- **partition completeness:** `cellsX*cellsY` cells returned; every in-hull truth node falls in exactly
  one cell (sum of per-cell `n` == count of in-hull nodes).
- **determinism:** same scene, same (cellsX,cellsY) → byte-identical result twice.
- **flat cell:** a cell whose truth sub-region is flat and chart-node-supported yields `absNaiveErr ≈ 0`
  (naive is exact there) — the finder must not manufacture error where none exists.

A stage/tool does not exist without both its output AND its invariant test (CLAUDE.md acceptance bar).

## 7. Commit sequence (each names its промер; CLAUDE.md limits: ≤50 new lines, ≤2 files, ≤1 class/commit)

| # | commit | промер |
|---|---|---|
| 0 | this task file | — |
| 1 | `worstVsNaivePerCell` + `CellWorst` in point_probe.{h,cpp} (reuse accumulateFieldNode's node eval) | argmax + completeness + determinism tests (commit together — the function does not exist without them) |
| 2 | `tools/worst_cell.cpp` CLI + CMake registration | run `worst_cell v2 5 5`, paste the 5×5 grid + top-3 detail lines into the session table below |
| 3 | (optional, §8) `--method mls\|tangent\|ct` on worst_cell | re-run per method, one comparison row per method |

### Session table (agent fills — the tool never writes a verdict)

`worst_cell v2 5 5` output (n sums to 160801 = the full 401×401 v2 truth grid — partition
completeness holds on real data, not just the unit test):

```
=== absNaiveErr (m), row 0 = south ===
  1.32  1.63  1.07  1.12  1.32
  2.46  2.51  3.03  1.15  1.08
  0.33  0.81  2.71  2.25  2.25
  0.13  0.15  3.46  3.91  2.12
  0.30  0.30  5.11  7.28  0.30

top 3 by absNaiveErr:
cell(3,0) worst@(605,70) n=6400 | truth  12.00 | naive  -7.28 | geo  -6.04 | hss  -9.69 | case1  -9.69
cell(2,0) worst@(598,70) n=6400 | truth  12.00 | naive  -5.11 | geo  -4.89 | hss  -6.36 | case1  -6.36
cell(3,1) worst@(700,278) n=6400 | truth   5.29 | naive  +3.91 | geo  +2.95 | hss  +3.80 | case1  +3.80
```

| # | cellsX×Y | max absNaiveErr @cell | geo beats naive at worst: K/25 | which method wins most worst-nodes | note |
|---|---|---|---|---|---|
| 1 | v2 5×5 | 7.28 @ cell(3,0) (605,70) | 23/25 | geo (strict min in 21/25; hss/case1 tie-win the other 4, incl. the 2 where naive already wins — flat-backshore control cells (0,1)/(1,1), naive err <0.15 m) | Reverses the whole-field-mean verdict: on the node where naive is worst PER REGION, geo recovers most of the error (mean cell absNaiveErr 1.92 m). But at the single worst cell overall (3,0), case1/hss are *worse* than naive (-9.69 vs -7.28) while case1 fails to veto via shoal-anchor/bridge — a real gap in the #123 composite worth a follow-up task, out of scope here (§9: measurement instrument only). |

## 8. Resolved defaults & the one legitimate variant

- **Cells:** default 5×5 over the full truth extent. Land cells (all y<coastY) will report `n>0` with
  small err (naive is exact-ish on the linear backshore) — keep them, they are a control.
- **"distant from naive" = max |naive − truth|** (naive's error) is the PRIMARY metric and the default.
  The ONE legitimate variant, gated behind `--metric geo-naive`, is **max |geo − naive|**: the node where
  geomorph *disagrees* with naive the most — then report the sign vs truth to see whether geomorph's
  boldest corrections are right or wrong. Do NOT silently switch metrics; default stays truth−naive.
- **geo method:** default `geomorphDepthAt` = production mls. The gradient-primary variants (TangentBlend,
  Clough-Tocher) are reachable this session via `point_lab --method tangent|ct` (uncommitted knob); if
  commit 3 is done, add the same `--method` to worst_cell so the per-cell winner can be a gradient method.
  Measured motivation: on the pit flank ct recovered naive −0.86 → +0.01 where mls made it −1.33.
- **Scene:** v2 is the target (it has the curved features). v1 is allowed for the flat-control test.

## 9. Guardrails against softening (memory #110/#111 — a weaker model simplifies the quantifier)

- The metric is **max |naive − truth|**, computed over **every** in-hull truth node in the cell — not a
  sampled subset, not a face-centroid shortcut, not "distance to nearest chart node." If performance
  bites, keep the full walk (memory slow-means-dont-do-it: first suspect the work is wrong, not that it
  needs a cap) and `log()` any cell that had to be approximated — never a silent sample.
- **Every** cell is emitted (n==0 included) so the 5×5 grid is complete; do not drop empty cells.
- The tool reports **values**, the agent computes err and the verdict; do not move the "better/worse"
  judgment into C++ (canon #100).
- Reuse `accumulateFieldNode`'s node evaluation; a near-twin copy is a defect this task explicitly
  forbids (archcheck `--duplication`; CLAUDE.md "check the module's shared header first").
- Do not "improve" the fixture or the estimator inside this task — this is a measurement instrument only.
  Making naive's worst spots worse (adding terrain irregularity so isobaths are curvy) is a SEPARATE
  concern (author steer 2026-07-12 "напиши в синтетику неровностей, чтобы изобаты были кривые") — a
  future fixture task, not this one. This tool will simply find more headroom once that lands.

## 10. Why this task exists (one line for the article log)

The mean said "naive wins." The author's instinct — look where naive is *worst*, per region, and test
geomorph there — turns a misleading average into a falsifiable, spatially-complete worst-case probe.
