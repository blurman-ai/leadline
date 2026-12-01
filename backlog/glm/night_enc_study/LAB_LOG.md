# Overnight Lab Log — Text Optics & Real-ENC Strip Densification

_Branch:_ `glm/night-enc-optics`  
_Clone:_ `/home/localadm/projects/leadline_glm_night_enc`  
_Started:_ 2026-12-01

Update this file after **every** iteration (keep failed/discarded attempts — they are as valuable as wins).

---

## Baseline (2026-12-01, commit `48c7b72`)

- `trench_80` (EMODnet, holdout `220 m`): Naive `recon=146.23 m` → `#146+#147` `recon=94.72 m` (`0.648`, `comp 1→1`, `flat 472→20`).
- `curvy` (synthetic, holdout `10 m`): Naive `recon=46.71 m` → `#146` `recon=45.58 m` (`0.976`, `turn 11.45°→3.99°`).
- `JP44MONC` (Kanmon Strait B4, holdout `5 m`): Naive `recon=124.75 m, comp=15, t=1.07s` → `#146+#147` `recon=427.94 m (3.43×), comp=254 (16.9×), inserted=57096, t=69.19s` — **HARD VETO FAIL**.
- `GR5QQK01`, `GR5V6K02`, `GR5V6K03`: `enc_to_chart.py` crash (`LineString` has no `.exterior`).

---

## Iteration Log

<!-- Append iterations below using this template:

### Iter N — <short title>
- **Hypothesis:** ...
- **What changed (code / optics):** ...
- **Scorecard summary (ratios vs Naive = 1.00, VETO pass/fail):**
  | Chart | recon_r | ref_r | b5_snd_r | b5_iso_r | shoal_p95 | comp_r | v_growth | wall_s | VETO |
  |---|---:|---:|---:|---:|---:|---:|---:|---:|---|
- **What text viewpoints revealed:** ...
- **What remained blind / optics improvement needed:** ...
- **Verdict:** KEEP / DISCARD / MUTATE → next hypothesis
-->

### Iter 0 — Baseline reproduction (no code change)
- **Hypothesis:** confirm the #150 numbers on this clone before touching anything.
- **What changed:** nothing; `strip_lab --chart data/enc/crossband/JP44MONC.chart --holdout 5 [--strip-refine --strip-relax]`, Release build.
- **Scorecard summary:**
  | variant | recon_br mean | ref_br mean | ISO comps | inserted | wall_s |
  |---|---:|---:|---:|---:|---:|
  | Naive P1 | 124.75 m | 93.62 m | 15 | 0 | 1.07 s |
  | #146+#147 | 427.94 m (3.43x) | 160.00 m (1.71x) | 254 (16.9x) | 57096 | 66.3 s |
- **What text viewpoints revealed (from POP/STRIPREFINE/ISO rows alone):**
  - `RELAX relaxed=30514` of 57096 inserted → relax only reaches vertices with a chart bracket near soundings; the other ~26.6k keep raw Hormann z untouched.
  - `recon_bracketed n=11920 -> 19598` at same step: the refined reconstruction is ~64% LONGER — the extracted 5 m line is wiggling between confetti bullseyes.
  - Explosion mechanism confirmed from params: dense-harbour `medianLinkM` is a few m, so `maxSpanM=0.25*link` admits every face and `spacing=min(0.15*width, 0.4*link)=<1 m` carpets the strait.
- **What remained blind:** WHERE the 254 loops sit, WHICH soundings conflict, WHETHER nearest-contour jumps cross land — no optic for that yet.
- **Verdict:** proceed to Iter 1 (ingest fix) with the perf + sounding guard as first code change.

### Iter 1 — #149 ingest fix (tools/enc_to_chart.py)
- **Hypothesis:** the GR5 crashes are non-polygon DEPARE/LNDARE geometry; a type-aware part iterator removes the crash without touching the exact-integer transfer.
- **What changed:** `iter_parts()` recursive Polygon/LineString extractor (Multi*/GeometryCollection-safe); DEPARE/DRGARE skip open LineString parts (counted, printed); LNDARE skips non-polygon features (counted); DEPCNT/COALNE/SOUNDG route through the same iterator; header line 1 now carries `GEOREF lon0 lat0 mx my` (readChart ignores line 1) so two cells can be aligned for cross-band metrics in world metres.
- **Result: all 12 cells convert, collapsed=0.** GR5QQK01 skips 145 DEPARE LineStrings, GR5V6K02 96, GR5V6K03 208, GR3CFQQK 18 LNDARE points. Bands/levels: JP B4 {0,2,5,10,20,30} vs B5 truth {0..30}; GR3CFQQK {5..200} vs GR5QQK01 {2..50} / GR5QQK08 {0..50}; GR4APP12 {2..1000} vs GR5V6K02/03 {2..200}.
- **What the text output made obvious:** skipped-DEPARE counts only appear on the 3 Greek B5 harbour cells — the "crash" cells are exactly the ones whose producer stores open depth-area boundaries; B4 input cells and JP cells are all-polygon. Loss is measurable and printed, not silent.
- **Verdict:** KEEP.

### Iter 2 — R-tree segment index + O(n^2) CDT kills (perf, no algorithm change)
- **Hypothesis:** the 69 s wall is nearestPointOnLines linear scans; an index alone should recover seconds.
- **What changed:** new `geomorph/segment_index.{h,cpp}` (static STR-packed R-tree, deterministic best-first descent, double-coord overload) wired into `LevelLines` (rung distances + strip widths); verified **bit-equal** to the linear scan on 18k+ random probes over JP44MONC+GR4APP12 before use. strip_bench's per-sample world-metre scans routed through the same index.
- **Measured:** queries became negligible — BUT JP44MONC refine stayed ~62 s. Temp instrumentation (`LL_STRIP_TIME`, removed after diagnosis) split the cost: **`delaunayConstrained` = 24.3 s of 26 s inside stripRefine**. Three quadratic tails found in `src/cdt.cpp`:
  1. `Builder::cavity` allocated `vector<bool>(tris)` per insert → generation-stamp int buffer;
  2. `Builder::insert` allocated another `vector<bool>(tris)` per insert → same stamp reuse;
  3. constraint phase rebuilt the WHOLE edge map after every strip rebuild + `findEntry` scanned all triangles per constraint → `LiveMesh` with stable indices (mark-dead + append), incremental edge detach/attach, and vTri fan-walk entry search.
  Bonus: Morton (Z-order) insertion order in `delaunay()` (public practice: Shewchuk Triangle; Mücke et al. already cited) — coast-ordered input kept cavities large.
- **Scorecard impact (wall time only; metrics bit-identical on naive):** JP44MONC refine 66 s -> 13.5 s; naive GR3CFQQK 23.2 -> 5.8 s; naive JP44MONC 1.07 -> 0.45 s; CDT on 71k nodes 26.8 -> 0.33 s (~80x). ctest 2/2 green.
- **Blind spot fixed:** I *believed* the ticket's "nearestPointOnLines O(N)" root cause; the timer said the CDT was 90% of the cost. Measure, then cut.
- **Verdict:** KEEP (all three CDT fixes + index + bench index).
- **What remained blind:** the same graph on bigger cells still exploded (GR3CFQQK refine inserted **238 361** points, 168 s wall) — vertex budget, next iteration.

### Iter 3 — strip-width-tied span/spacing + insertion budget (#150 root cause 2)
- **Hypothesis:** carpet comes from thresholds scaling on `medianLinkM` (metres-scale in harbours). Tie them to the LOCAL STRIP WIDTH and cap insertions.
- **What changed:** `strip_refine`: span limit = max(0.25*link, 0.10*localWidth); spacing = 0.15*localWidth (old 0.4*link CAP deleted); hard `insertBudget` (0 -> max(1024, originals)) enforced with size-priority acceptance (coarsest chords first, deterministic sort); `tools/grid_to_chart.cpp` added so trench_80 drives strip_lab like any chart.
- **Scorecard summary (holdout recon/ref in world m; comps = ISO components of reconstructed holdout):**
  | chart | naive recon | new recon (r) | naive comps | new comps | inserted | wall |
  |---|---:|---:|---:|---:|---:|---:|
  | JP44MONC (5) | 124.75 | 167.48 (1.34) | 15 | 50 (3.3) | 12 005 | 6.1 s |
  | trench_80 (220) | 141.64 | **88.43 (0.62)** | 1 | 1 (1.0) | 317 | <1 s |
  | curvy (10) | 46.71 | 45.89 (0.98) | 1 | 1 (1.0) | 36 | <1 s |
- **What text viewpoints revealed:** the strait is still net-worse than naive (1.34) with 50 loops vs 15 — the remaining error is concentrated where Hormann-z fights pinned SOUNDG: **root cause 1 is now the dominant term** (approaches: sounding guard, residual-blended prior).
- **What remained blind:** WHERE the 50 loops sit and WHICH soundings conflict — optics iteration next; also no Band-5 truth yet in the loop.
- **Verdict:** KEEP width-tied thresholds + budget (trench_80 improved further, curvy holds, walls fixed).

### Iter 4 — text viewpoints (`strip_lab --viewpoints K` + `--truth-chart`)
- **Hypothesis:** if I can SEE the failure sites as text cards (local strip, 1D profile, soundings, barrier crossings, failure tag), the next mechanism will be obvious instead of guessed.
- **What changed:** `tools/strip_lab.cpp`: round-robin viewpoint picker (worst-holdout / sounding-conflict / confetti-loop / best-win), 11-row cross-strip profile card with naive_z | strip_z | truth_z | near_snd, failure tags, `--truth-chart` (GEOREF-affine Band-5 truth, new shared `src/validate/georef.h`), confetti = endpoint-graph components of the reconstructed isobath.
- **What the cards made obvious (verbatim in REPORT.md):**
  1. **GR4APP12 VP3 confetti**: strip_z 41.55 m beside a pinned **29.0 m@116 m** sounding inside a 354 m strip — root cause 1 photographed in the wild (the 41 m is legal w.r.t. the [20,50] bracket and still a bullseye).
  2. **JP44MONC worst-holdout**: 3.1 km-wide, near-flat strips (profile 2.4→9 m over 4 km) hold the worst errors — isobath POSITION is slope-amplified there; no inserted prior can fix an ill-conditioned span.
  3. **Barrier crossings: q1_cross=0 on every card** — the cross-island nearest-rung jump hypothesis (#150 rc3, semantic part) never fired on JP44MONC/GR4APP12. Mechanism shipped (`SegmentIndex::crossesAny` over LAND+WALL), un-triggered here.
- **What remained blind:** nothing for these failures — cards drove iters 5-7 directly.
- **Verdict:** KEEP (the optics paid for themselves in one iteration).

### Iter 5 — sounding contradiction guard (approach: sounding-guarded insertion)
- **What changed:** `strip_refine`: veto a spanning candidate when a charted Cartographic sounding within max(0.5x width, median sounding spacing) disagrees with the Hormann prior there by > 0.25 x (L2-L1). `SoundingGrid` (bucket ring-scan) extracted into `strip_common.h`, shared with relax.
- **Result:** JP44MONC recon 167.48 -> 128.66 (1.03x), comps 50 -> 17, inserted 12 005 -> 2 361. GR4APP12 130.21 -> 127.54. trench_80 + curvy unchanged.
- **Verdict:** KEEP as spanning-mode protection (never default alone — see Iter 7).

### Iter 6 — residual-blended prior (approach: sounding-blended prior) — DISCARDED
- **What changed:** instead of skipping, correct the prior by IDW(sounding_z - hormann_z(at sounding)) within 0.75 x width, re-clamped into the bracket.
- **Result:** JP44MONC 143.72 (worse than guard's 128.66); GR4APP12 ref_br 22.88 vs guard 16.29 (much worse). The blend fights the profile's C1 shape exactly where soundings are dense.
- **Verdict:** DISCARD (kept behind `--strip-residual` for the record; flag off by default).

### Iter 7 — regime matrix: flat-ears-only, slope gate, presence veto, spanning (approaches: flat-ear control, barrier-aware n/a, regime-switched hybrid)
- **Matrix on JP44MONC (recon / ref / comps / inserted):** baseline 167.48/98.08/50/12 005; guard 128.66/94.22/17/2 361; **flat-ears-only 125.73/93.45/14/1 048**; guard+slope-gate 129.42/93.64/16/1 811; residual 143.72/98.94/36/11 776. Naive: 124.75/93.62/15.
- **Slope gate** (skip spanning where |L2-L1|/width < 1%): trench_80 keeps 88.43 (-38% vs naive 141.64); JP44MONC 129.42 — still worse than ears-only. Physics: flat wide strips amplify tiny depth noise into isobath wander (VP1 evidence).
- **Presence veto** (any sounding within strip width): JP44MONC == ears-only (125.73), GR4APP12 124.87 (0.991x) — but trench_80 collapses to 147.83 (its 20 soundings sit inside the strips; the win NEEDS spanning there).
- **Auto-regime attempts (both KILLED):** veto-fraction rule — self-reinforcing on sparse charts (2x spacing term); contradiction-rate rule — trench_80's soundings contradict the prior at 65% (they are charted extrema!) yet spanning still wins there, so no chart-internal contradiction statistic separates the regimes.
- **Decision (evidence-based):** production DEFAULT = flat-ears-only + relax — the only config that never regresses a real cell (ratios below); spanning = explicit `--strip-spanning` regime (contradiction guard + 1% slope gate + budget) for sounding-sparse steep terrain (trench_80 -38%, curvy bend recovery 11.45 -> 3.95 deg). JP54MONC/D have no overlap with JP44MONC (mapped bbox south of the cell) — recorded as a data fact; 6 of 8 ticketed pairs validate cross-band.
- **Verdict:** KEEP both regimes; defaults flipped.

### Iter 8 — gates + deliverables
- ctest 2/2 (394 unit tests green, incl. 4 new `segment_index` cases); scoped `lint.sh` green (clang-format-18 / cppcheck / lizard); `archcheck --duplication` clone set = baseline (the night's two clones refactored away); naive baselines bit-identical to Iter 0 everywhere the algorithm is unchanged.
- Final walls: JP44MONC default 3.5 s (was 69 s), JP54NC8J (51k vertices) 13.5 s, GR3CFQQK (71k) 10.2 s — all inside the 20 s veto.
- REPORT.md written with verbatim cards, both scorecard tables, kill-log, open questions. Committed on `glm/night-enc-optics` (no push).
