# Evolutionary Lab Log — Elastic Vertices, 2D Edge-Kink Tension & Tension-Driven Insertion

_Branch:_ `glm/elastic-kinks`  
_Clone:_ `/home/localadm/projects/leadline_glm_elastic_kinks`  
_Started:_ 2026-12-02

Log EVERY cycle of the self-learning loop below:
- **Cycle N:** hypothesis / mechanism → text-eye observation → blind spot discovered & new diagnostic added (if any) → metrics across patches (internal energy `E` + external unjustified kinks / zig-zags / truth error) → lesson learned & next mutation.

---

## Starting Baseline (`97d51ca`: #151 continuity & land mask; densify default = naive, strip opt-in via `--strip`)

- Hard invariants active: `originals == 0`, `bracket == 0`, `dangling_interior_ends == 0`, `isobath_on_land == 0`.
- Current `strip_refine` + `strip_relax` places vertices at geometric centroids with Hormann/Laplace heights and never measures or optimizes 2D gradient-turn kinks across free TIN edges.

---

## Cycles

### Cycle 0 — patch extractor + v1 text kink-optics (commit `lab(cycle 0)`)

**Built:** `tools/patch_lab.cpp` (+ `backlog/glm/elastic_kinks/suite.sh`). Crop = face-subset of the
FULL-chart CDT (all 3 corners inside the world-metre window; original triangulation preserved — a crop
cannot create kinks). Patch edges classified: constrained / wall / crop-boundary; faces touching the
crop boundary FROZEN and excluded from tau. Energy exactly as briefed:
`tau(e) = |z_B - z_A| * phi(e) / d_e`, `phi = 1 - g1.g2/(|g1||g2| + eps^2)`, gradients in WORLD metres
(per-axis quant), flat side => phi := 0 (flat_faces is the standing plateau eye).

**Eyes added:** ENERGY (E, kinked/edges, mean/max/p90 tau, flat_faces, slivers<5°), TAU top-k cards
(with distance-to-nearest-source-corner ≥45°), ISO cards per level (comps/len/meanTurn/maxTurn/
kink30/kink45/zig-per-100), TRUTH grid / SOUNDG (GEOREF-affined Band-5) / ORIG (originals-exact) /
HOLD (held-out rung plan deviation), PROBE.

**Blind spots caught by the eyes on their first duty (this is why the discipline exists):**
1. Crop bug: vertex remap pushed one verts-entry per FACE corner while z was sized by UNIQUE count —
   z misaligned with verts (Release = NDEBUG, the alignment assert never fired). Every metric read
   garbage; PROBE(500,500)=outside on the curvy scene center gave it away. Fix: append verts/z exactly
   once per unique vertex at remap time.
2. ORIG eye non-zero on naive: two legitimate pipeline merge conventions — a contour vertex coinciding
   EXACTLY with a charted SOUNDING keeps the sounding depth (soundings are added first in
   `cdtInputFromChart`), and a position charted by contours of TWO levels keeps the first level. The
   eye skips both; after the fix ORIG == 0.0000 exactly on naive for every patch.
3. ORIG eye on `--strip` (my lab wrapper) showed rmse 0.78 / maxAbs 9.45 on GR4APP12: my buildStripMesh
   passed default `StripRelaxParams` — `originalNodeCount = 0` unpins EVERYTHING and stripRelax relaxed
   the original vertices. Production (`strip_bench::buildDensifiedMesh`) sets
   `rp.originalNodeCount = rr.originalNodeCount`. Fixed to mirror production. (The eye later also
   caught a real production-path subtlety, see Cycle 1.)
4. GEOREF affine: `georefAffine(to, from)` maps FROM world -> TO world; truth soundings need its
   INVERSE. First attempt passed the pair in the wrong order; JP44MONC accidentally still sampled 181
   points (partial overlap) — a false positive the NO3B1208→NO5D1211 rmse=34.2731 bit-match against
   enc_breakthrough's scorecard finally pinned down. After the fix: GR4APP12 samples ALL 294 GR5V6K02
   soundings (rmse 4.3133), and crossband_bench itself confirms JP44MONC->JP54MONC n=0 (truth cell
   outside the coarse water hull — holdout is JP44MONC's fidelity metric).

**Patch suite (final windows, world m; naive P1 numbers = the baseline of record):**

| patch | window | tris | E | kinked/edges | maxTau | flat | sliv | fidelity |
|---|---|---:|---:|---|---:|---:|---:|---|
| P1 curvy | whole scene | 86 | 0.0315 | 27/30 | 0.0062 | 3/86 | 4 | grid 0.2091 |
| P2 JP44MONC bank | 600..1700 × 3500..4300 | 339 | 0.507 | 101/291 | 0.0364 | 217/339 | 71 | HOLD5 50.98 (p95 227.8) |
| P3 GR4APP12 strait | 3900..6900 × 10400..12300 | 1960 | 34.37 | 1068/1860 | 0.816 | 784/1960 | 185 | SOUNDG 4.3133 (n=264) |
| P4 NO5D1211 wall | 1900..2400 × 3000..3700 | 931 | 244.5 | 264/869 | 36.16 | 547/931 | 386 | (no charted rung in-window: stress patch) |
| P5 trench_80 | whole chart | 1090 | 0.345 | 429/1032 | 0.0107 | 612/1090 | 559 | grid 0.9762 |

Full-chart `--strip` (production opt-in, ears-only) baseline: E WORSE on every patch it inserts into
(P2 0.507→1.221, P3 34.4→36.7, P4 244.5→258.2, P5 0.345→0.585); fidelity mixed (P3 soundg 4.2365 better,
P5 grid 0.9564 better, P2 HOLD5 61.33 worse than naive 50.98). First lesson: **the strip path adds
kinks — insertion is not kink-aware; ears-only reduces flat faces (P2 217→134 of 382) but bends harder
across the new edges.** Suite runtime 2.5 s (whole loop = seconds; cycles are cheap).

Also: P4 window contains NO charted rungs (the reconstruction crosses levels 2/5/20 there between
sparse rungs — the absent-isobath regime), so P4 is the wall/sliver stress patch; truth is carried by
P1/P2/P3/P5. Known pre-existing lizard debt in `src/validate/profile_chain.cpp` (filed task #144) —
untouched tonight.

**Next (cycle 1):** first mechanism — kink-driven EDGE FLIPS with the 2D gradient-turn cost (DDT
family, Dyn-Levin-Rippa 1990, new cost = sum of tau over quad edges), no insertion, z untouched.
Question: how much E is releasable by topology alone on each patch, and does the truth move?

### Cycle 1 — kink-driven edge flips (DDT family with the 2D gradient-turn cost)

**Mechanism:** greedy flip scan (deterministic, restart-on-flip; a flip's GLOBAL ΔE equals its local
5-edge ΔE exactly — diag + 4 outer edges — so greedy is monotonically E-decreasing). Guards: quad
strictly convex (exact orient2d over the TRUE boundary cycle c1->u->c2->v), flip rejected if the new
pair's min angle < 20° AND worse than the old pair (Rippa 1992 thin-along-feature exception),
--flip-gain significance floor, crop-frozen faces never flip.

**Blind spots the funnel eye exposed (two of them mine):**
1. FLIPDIAG funnel card added (edges -> cands -> convex -> gainPos -> sliverRej). First run: convex=0
   EVERYWHERE -> my convexity test used the wrong vertex order (u,c1,v,c2 = a butterfly path, signs
   always mixed). Correct boundary cycle: (c1,u,c2,v).
2. Before that: quadOfEdge searched the ORDERED pair (u,v) in face 2, which stores (v,u) -> ok=false
   for every quad -> 0 flips silently. Text-eyes discipline caught both.
3. Also caught mid-cycle: my rebuildEdges refactor dropped WALL edges from the excluded set (walls
   went to wallSet only) -> P3/P4 E silently tripled with flips=0. Walls are constrained -> excluded
   from tau. The suite's baseline E values (cycle-0 card) are the tripwire that caught it.

**Numbers (suite, naive-flip vs naive):**

| P | gainPos/flips | sliverRej | dE | truth | verdict |
|---|---|---|---|---|---|
| P1 curvy | 10 / 2 | 6 | -8.8% | grid 0.2091->0.2201 (**+5.3%**) | **FIDELITY VETO FAIL** |
| P2 JP44MONC | 36 / 4 | 31 | -7.7% | HOLD 50.98 unchanged | neutral |
| P3 GR4APP12 | 507 / 63 | 448 | -4.4% | SOUNDG 4.3133->4.3093 (-0.1%) | ok, tiny |
| P4 NO5D1211 | 124 / **0** | **124/124** | 0% | - | fully sliver-blocked |
| P5 trench_80 | 160 / 2 | 158 | -0.05% | grid 0.9762->0.9859 (**+1.0%**) | veto-marginal |

**Lessons:**
- **The kinks live on slivers.** tau ~ |dz|*phi/d explodes on small-d edges; on the fjord wall patch
  every gain-positive flip is sliver-rejected (124/124). Flips alone cannot touch the big energy.
- Guard-off probe on P4 (diagnostic only): E 244.5 -> 103.8 (-58%) with 192 flips — but slivers
  386->426, flat_faces 547->619. The energy IS releasable by re-slivering along the gradient —
  exactly the Rippa trade: thin ALONG feature. Whether that is honest smoothing or Goodhart needs
  the isobath/truth eyes on a truth-bearing patch (P3 next cycle).
- FLIPE trace on P1: the two applied flips sit at SPARSE CHART CORNERS (quads spanning contour
  corner vertices) — without a corner allowance phi_allow, the energy fights REAL data turns, and
  the P1 fidelity veto fails. **phi_allow is not optional: it is what makes tau truthful.**

**Next (cycle 2):** the main DOF — tension-driven INSERTION of free vertices + z-only coordinate
descent on E with bracket clamps (brackets from the rung ladder, Hormann prior heights). Insertion
sites = residual-tension edges e* that flips cannot relieve; keep-if dE > mu. Corner allowance
phi_allow arrives with cycle 3 or together (measure first: how much E sits near source corners?).
### Cycle 2 — tension-driven Steiner insertion + z-only kink descent

**Mechanism:** greedy insertion at the worst-tension face's snapped centroid (fan split, exact
orient2d, dedup on the integer grid); height = Hormann C1 prior clamped strictly inside the ladder
bracket (l1,l2 from `hormannAtDepth`); local z-descent (fractional bracket steps), keep iff dE > mu;
undo otherwise. Global z-descent over free vertices (`--relax-z`). Originals pinned via
`origCount` (z-descent only touches v >= origCount).

**Eyes added:** INSERTV rows (face, tau, hs_ok, bracket, zP1 vs Hormann zW) — caught two things:
1. The INSERT card's "E before" printed the RUNNING post-keep baseline, not the start total —
   looked like "E unchanged by 12 kept insertions". Relabelled reading: P3 actually went
   34.3669 -> 33.80 (-1.7%, 31 kept of 200 budget, mu=1e-6).
2. Bracket plumbing works (ladder rungs, e.g. (30,50) at the strait wall; hs_ok=1 everywhere).

**Numbers (mu small, budget-bounded):**

| P | kept/budget | dE | truth | ISO cards |
|---|---|---|---|---|
| P1 curvy | 9/60 | -3.0% | grid 0.2091->**0.2085 (-0.3%, SAFE)** | L=10 maxTurn 58.71 **BIT-IDENTICAL** |
| P3 GR4APP12 | 31/200 | -1.7% | SOUNDG 4.3133->4.3177 (+0.1%, in veto) | (unchanged) |

**Lessons (the important cycle so far):**
- **z-descent is INERT on top of the Hormann prior** (RELAXZ moved=0 everywhere, local descents keep
  the prior): the prior already sits at the local optimum of the kink energy. z-freedom matters only
  to REPAIR a bad prior, not to find better heights. The prior is not the bottleneck.
- **Insertion with a profile prior releases only -2..-3% E and moves NO isobath card.** Why: a
  centroid insertion with z ~ on-plane reproduces the same P1 surface (gradients unchanged); the
  Hormann prior is off-plane by only +-0.01..0.25 m on these faces. The visible kinks (58.7 deg on
  P1 L=10) persist bit-exactly.
- **Physics read of why:** a kinked edge (a,b) is FORCED by pinned corner depths; a single free
  vertex w adjacent to it can align g(a,b,w) with the far side (killing that crossing kink) but
  creates counter-kinks at (a,w),(b,w) — and tau's |dz|*phi/d weighting prices the trade as
  roughly neutral. The landscape is honest; the DEFAULT TARGETING is wrong: tau/d clusters
  insertions at short wall-sliver edges (huge |dz|/d) while isobath fairness cares about theta per
  crossed edge regardless of d.
- mu=0.01 (default) exceeds P1's ENTIRE energy scale (max tau 0.0062) — a fixed mu does not
  transfer across patches; either mu shrinks to ~0 (budget-bounded) or scales with the patch.

**Next (cycle 3):** (a) the DIRECT objective as an eye — per extracted level, kinks on CROSSED edges
with distance-to-source-corner classification (justified vs unjustified); (b) targeted insertion AT
crossed kinked edges (insert into the adjacent face, z solves the alignment) instead of generic
worst-tau; (c) formulation experiment: drop the /d weighting (tau = |dz|*phi) and see where
insertions land. Corner allowance phi_allow lands with the corner-distance data of (a).
### Cycle 3 — the DIRECT objective as an eye + edge-directed insertion with a count keep-rule

**New eyes:**
- `KINK L=...` cards: the direct objective with NO marching/stitching — every edge whose depths
  straddle the level (half-open span; the strict version silently dropped ALL vertex-on-level edges
  — on charts every contour vertex sits exactly ON a rung, killing the whole card: caught on first
  run) is crossed by the isobath; per level: crossed / k30 / k45 / u30 / u45 (unjustified =
  farther than --corner-m 100 m from any charted >=45 deg source corner) / max / mean theta.
  CAVEAT learned by comparing with ISO stitched cards: a crossing NEAR AN ENDPOINT of the edge
  turns less than theta(e) (the polyline blends through the vertex), so KINK overestimates those;
  ISO stitched cards stay the report metric, KINK is the targeting metric.
- P3 baseline KINK exposed the real population: **u45 = 132-139 on a 1960-tri patch** (L=2 alone:
  48, max theta 176-178 deg = near-FOLDBACKS — gradients anti-parallel across an edge, the same
  fold-backs the LREC stitching shows). These are the target population.

**New mechanism (directed insertion):** target = worst unjustified crossed kink; insert into one of
the edge's two faces at 50% toward the centroid from the edge midpoint; z = CLOSED-FORM gradient
alignment `alignZ` (solve g(a,b,w) = A + z*D parallel to the far-side gradient; exact linear algebra,
clamped into the ladder bracket; Hormann C1 as fallback) + local descent. Keep-rule REFORMULATED
after the energy-only rule kept nothing: **keep iff dE > mu OR the unjustified-kink count drops**
(the count is the actual objective; spending energy to remove a kink is the point of mu).

**Spaghetti check (self-caught):** first attempt threaded count-deltas through out-params with a
placeholder — stopped, reverted, rewrote attemptInsert/undoInsert as a clean mutate-then-decide pair.

**Numbers:**

| P | kept/budget | dE | truth | unjustified |
|---|---|---|---|---|
| P1 curvy | 1/100 (then converged) | -4.1% | grid +0.8% (in veto) | u45 1->**0** (55.3->37.1 deg); L=10 kink NOT relievable |
| P3 GR4APP12 | 33/100 | **+0.8%** (count rule spends E) | SOUNDG +0.3% (in veto) | u30 243->**235**, u45 139->**132** |

**Lessons:**
- Directed insertion is the first mechanism that moves the ACTUAL objective (u45 1->0 on P1, -5..6%
  u30/u45 on P3) with fidelity inside the veto. Energy-only keep-rules are blind to it; count-aware
  keep is required.
- Most kinks are NOT relievable by one vertex: after the first keep, every remaining >30 deg target
  was tried and rejected (the alignment z trades the removed kink for counter-kinks at net-zero or
  worse). P3's u45 population (132) is dominated by pinned-data layout — dense 2 m rungs on steep
  strait walls make gradients turn at nearly every vertex. **The "unjustified" classifier (distance
  to a charted corner) is too crude: between-rung kinks 100+ m from a corner vertex are still
  data-forced.** The corner-allowance formulation must be about the source's own turning density,
  not corner proximity alone.
- E is the wrong ONLY ruler: on P3 the winning moves RAISE E (+0.8%) while improving the count.

**Next (cycle 4):** insertion placement — the hinge variant: insert ON the kinked edge itself (exact
edge split, quad -> 4 triangles), z redistributing the bend into two half-bends; compare against the
centroid-fan variant (the task's "midpoint? circumcenter? between centroids?" question).
### Cycle 4 — mid-edge targeting + near-edge hinge placement

**Changes:** KINK cards gain u45m (crossings with t in [0.2,0.8] along the edge — near-endpoint
crossings blend through the vertex and never become stitched turns; cycle-3's L=5 "55 deg" was one
of those, which is why the ISO stitched card never showed it); targeting and the count objective
switch to u45m; placement moves from 50% to 20% toward the centroid (near-edge hinge).

**P3 numbers (naive -> directed insert, kept=16/rejected=58):**
- u45m 65 -> **54 (-17%)** (23->17, 16->13, 6->6, 10->9, 10->9)
- E 34.367 -> 36.026 (**+4.8%** — the count rule is buying counts with energy)
- TRUTH SOUNDG **bit-identical 4.3133** (insertions landed away from the 264 truth soundings)
- ISO stitched L=5: kink45 60 -> 58, meanTurn 39.32 -> 38.45 — barely moves

**Lessons:**
- The count objective I can steer (u45m) and the stitched objective (ISO turns) are only loosely
  coupled: reducing mid-edge theta>45 counts by 17% moved stitched kink45 by ~2-3.
- The u45m population is dominantly on the 2/5 m rungs of the strait walls (23+16 of 65) — dense
  shallow rungs on steep terrain. These are chart-data layout, not interpolation failure.
- Fidelity is untouched everywhere (veto never in danger), but NOTHING improves truth either —
  four mechanisms, zero truth wins, consistent with the enc_breakthrough ceiling finding.

**Next (cycle 5):** the missing baseline — the C1 Clough-Tocher display surface's own isobath
fairness on the same patches (the honest "is the smoothness problem already solved in display
space?" row), plus the full composition matrix on all 5 patches.
### Cycle 5 — CT baseline + composition matrix + phi_allow (source-turning density): THE STRATIFICATION

**CT display-surface baseline (`--ct K`)**: K-lattice per face sampled through the product C1
Clough-Tocher, marched with the same ISO cards. P1 L=10: meanTurn **10.19 deg vs naive 25.12** — CT
really is ~2.5x smoother in the mean — but its lattice marching shows foldback artifacts
(maxTurn 139-180 deg) and fragments (comps 3 vs 1). The display smoothness problem is already solved
in display space.

**Composition matrix (4 variants x 5 patches)**: NO configuration beats naive meaningfully anywhere.
Flips: P1 truth +5.3% (VETO FAIL), P5 +1.0%. insertK: truth-neutral, E up. P1/P2/P5 insertK kept 0
(no mid-edge u45m targets). The matrix is FLAT.

**phi_allow implemented properly (`--allow A`)**: source contour segments are UNCHAINED in the chart
file (corners=0 was the tell), so the field is built from STITCHED polylines: per source vertex,
its direction change; per edge, allowance = min(90 deg, A * sum(turnDeg * exp(-d/R))) with
R = 2 x median contour link; phi(e) -= phi_allow_units (1-cos form). tauPair (flip energy) honors it.

**The stratification result (E surviving the allowance, A=1.0):**

| patch | naive E | allowed E | reading |
|---|---:|---:|---|
| P1 curvy | 0.0315 | **0.0 (100% exempt!)** | smoothed-chart isobaths turn continuously; EVERY kink is data-forced; the elastic program has nothing legitimate to do |
| P3 GR4APP12 | 34.37 | 15.50 (55% exempt) | HALF the tension is not explainable by local source turning |
| P4 NO5D1211 | 244.53 | 244.38 (0.1% exempt) | wall bending sits between sparse rungs — no source vertices nearby; the tension IS the terrain layout |
| P5 trench_80 | 0.345 | 0.341 (1.3% exempt) | same regime |

**Mechanisms on the ALLOWED tension (P3):** flips 23, E 15.50->15.16, truth +0.35% (**veto now PASSES**
— without the allowance the same flips broke P1's veto by +5.3%; the allowance is what makes the
mechanism truthful). insertK on allowed tension: E still rises (+9.9%), truth neutral.

**Lessons (the night's central finding):**
1. **The 2D kink tension is real and measurable, but it is ~mostly DATA, not defect.** The allowance
   converts tau from "total bending" into "bending NOT explained by the chart's own turning" — and
   that quantity is 0% on a smoothed chart, ~45% on the strait, ~0% on sparse-rung walls.
2. With the allowance, flips become truth-safe (veto passes everywhere) but release only ~2% of the
   surviving energy. Nothing releases more: the surviving kinks are one-vertex-unrelievable.
3. Nothing improves truth anywhere (ceiling confirmed by 4 independent mechanisms).

**Emerging verdict (to be confirmed by cycles 6-7):** naive default stands (DECISIONS 2026-12-02
promotion rule not met — no corpus Band-5 win possible from these numbers); CT already owns display
smoothness; the durable value of this night is the ALLOWANCE-AWARE KINK AUDIT as a chart-QC eye
(it found foldbacks, wall-population tension, and fully-explained charts) plus a truth-safe opt-in
flip relief that nobody needs yet.
### Cycle 6 — xy-move ablation + winner veto table

**MOVEXY (±1 grid-cell moves of free vertices, exact-orient2d degeneracy guard):** moved=0 on P3
with 16 inserted vertices present. The xy DOF is INERT: the snapped centroid/edge-hinge placements
already sit at grid-local energy optima. (Ablation verdict: delete — nothing earns it.)

**Winner candidate (allow 1.0 + flips) full suite veto table:**

| patch | flips | truth vs naive | verdict |
|---|---|---|---|
| P1 curvy | 0 (nothing to relieve) | bit-identical | safe |
| P2 JP44MONC | 2 | HOLD 50.981 bit-identical; ISO L=10 meanTurn 21.18 -> **17.57 (-17%)** | safe, one real stitched win |
| P3 GR4APP12 | 23 | SOUNDG +0.35% | in veto |
| P4 NO5D1211 | 0 (all sliver-guarded) | n/a | safe |
| P5 trench_80 | 2 | grid +1.0% | in veto, negative |
| all patches | - | ORIG eyes 0.0000 everywhere | invariants hold |

**Verdict locked:** allow+flips releases ~0-56% of the ALLOWED energy per patch but the absolute
gains are ~0-2% of naive E; stitched-isobath improvement exists only on P2's mean turn; truth never
improves and sometimes pays. Not promotable under DECISIONS 2026-12-02 (and no plausible Band-5
effect). The durable product-shaped output is the AUDIT (allowance-aware kink census), not a densify
change.
### Cycle 7 — full-chart scale test (winner: allowance + flips)

| chart (full) | nodes | naive E | allowed E | +flips E | flips | wall | fidelity |
|---|---:|---:|---:|---:|---:|---:|---|
| trench_80 | 563 | 0.345 | 0.341 | 0.340 | 2 | 0.02 s | grid +1.0% |
| NO5D1211 | 12.9k | 663.95 | 663.95* | 655.66 (-1.2%) | 315 | 17.9 s | ORIG 0.0000 |
| JP44MONC | 17.7k | 59.35 | 41.21 (-30.6%) | **33.24 (-44% vs naive)** | 869 | 82 s | **HOLD 198.28 -> 197.76 (-0.26%, BETTER)**, ORIG 0.0000 |

*NO5D1211's full-chart allowance exemption is negligible (wall regime), consistent with patch P4.

Read-outs: the mechanism SCALES (deterministic, invariants hold, fidelity neutral-to-better) but the
82 s JP44MONC wall is the restart-on-flip scan (O(flips x E)); a production version would use a
touched-edge queue (~0.5-2 s projected). The energy released is real but the fidelity/smoothness
story does not change with scale: no Band-5 argument, marginal stitched gains (P2 meanTurn -17%).
### Cycle 8 — src/ integration: kink_audit module + unit tests (and the segfault the gates caught)

**Landed in src/ (per the ablation purge):** `src/validate/kink_audit.{h,cpp}` — the allowance-aware
kink census ONLY. `TurnField` (stitched source-turning), `kinkAudit(tin, quant, chart, params)` ->
energy totals + per-level cards (crossed/k30/k45/u30/u45/u45m) + worst edges. Flips, insertion,
z/xy descent, count-rule keepers all STAY OUT of src/: the purge showed none earns a multi-patch
improvement (flips: one stitched meanTurn win on P2, truth cost up to +1%; the rest inert or vetoed).
Deduplication: the median-contour-link helper reuses `strip_detail::medianSegmentLenM` (archcheck
found my copy of it as the 67th clone — back to the master baseline of 66).

**Unit tests (tests/kink_audit_test.cpp, 5 cases):** plane -> E == 0; bend -> energy/turn counted,
worst[0] == maxTau; allowance exempts source turns (same bend -> E == 0 with A=1); half-open
crossing span (level AT the deep endpoint does NOT count); determinism (byte-equal reruns).

**Two bugs the final gates caught (both after earlier "green" runs — the discipline exists for this):**
1. **eps^2 denominator bias**: phi = 1 - dot/(|g1||g2| + eps^2) makes EXACTLY parallel gradients
   carry phantom tension (~eps^2/m^2). The plane fixture failed `energy == 0`. Fixed in BOTH the
   module and the lab tool: the flat guard (magnitude floor) already keeps the division safe; suite
   numbers changed only in phantom-kinked counts (P3 1068 -> 1065).
2. **Segfault in the refactored kinkAudit**: finalizeCards wrote res.cards[i] on an EMPTY vector
   (accumulation had moved into CardSet; res.cards was never copied back). Shipped between test
   runs; a full `./leadline_tests` run segfaulted at the kink tests. GDB -> 3-line fix -> 408/408.

**Gate state at end of cycle 8:** ctest 408/408 green (5 new kink_audit cases); lint OK
(cppcheck, lizard); clang-format-18 clean on all touched files (lint.sh's format step fails on THIS
box only — ~/.local/bin/clang-format is a broken python shim; the real binary passes --dry-run
--Werror on every file); archcheck duplication = 66 pairs == master baseline, 0 new clones.
Suite reproduces all baseline cards (ORIG 0.0000 everywhere).