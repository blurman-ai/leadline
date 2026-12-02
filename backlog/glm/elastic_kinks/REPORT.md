# Overnight Report — Elastic Vertices, 2D Edge-Kink Tension, Tension-Driven Insertion

_Branch:_ `glm/elastic-kinks` · _clone:_ `/home/localadm/projects/leadline_glm_elastic_kinks`
· _night of 2026-12-02_ · full iteration journal incl. dead ends: [LAB_LOG.md](LAB_LOG.md) ·
suite runner: [suite.sh](suite.sh) · lab tool: `tools/patch_lab.cpp` · product module: `src/validate/kink_audit.{h,cpp}`

## Executive summary

1. **The 2D edge-kink tension is real, measurable, and — the night's central finding — mostly DATA,
   not defect.** tau(e) = |z_B − z_A|·phi(e)/d_e over free interior edges (phi = 1 − cos of the
   world-metre gradient turn) built cleanly and reproducibly (suite: 5 patches, 2.5 s, byte-stable).
   But the phi_allow stratification (source-turning-density allowance) shows the tension is ~100%
   data-justified on the smoothed synthetic chart, ~45% data-justified on the GR strait, and ~0%
   addressable on sparse-rung fjord/trench walls. **No DOF set — flips, z, xy, directed insertion —
   releases more than ~2% of the surviving energy without either breaking the fidelity veto or
   trading energy for marginal kink-count gains.**
2. **Verdict against the DECISIONS 2026-12-02 promotion rule: DO NOT change the `densify` default.**
   Nothing here can approach corpus Band-5 geomean < 1.0: across every variant and all 5 patches the
   Band-5/grid truth never improved beyond noise (best: P1 grid −0.3%; worst: flips +5.3% without the
   allowance), and the rule needs every cell ≤ +2% with a gate image. **The honest verdict is
   "audit/diagnostic only, not a densify step"** — stronger even than "display/.iso only": for display
   smoothness the C1 Clough-Tocher surface already delivers (mean isobath turn 10.2° vs naive P1's
   25.1° at P1-curvy L=10), so the remaining P1/.iso gap has no consumer tonight.
3. **What DID work and landed:** `src/validate/kink_audit.{h,cpp}` — the allowance-aware kink census
   (energy, per-level crossed/k30/k45/u30/u45/u45m cards, worst edges, foldback detection) with 5
   unit tests. It is a chart-QC eye: it found and quantified 178° foldback kinks (P3 L=2: 48 u45),
   the wall-population tension (P4 max tau 36.2 on 1.3 m edges), and fully-explained charts (curvy
   E → 0 under the allowance). Plus `tools/patch_lab.cpp` + `suite.sh` as the reusable 5-patch lab.
4. **Gates:** ctest **408/408 green** (5 new kink_audit cases); cppcheck + lizard clean;
   clang-format-18 clean on all touched files (lint.sh's format step fails on this box only —
   `~/.local/bin/clang-format` is a broken python shim; the real binary passes `--dry-run --Werror`);
   archcheck duplication **66 pairs = master baseline, 0 new clones**; originals-exact eyes 0.0000 on
   every patch and every variant; no push to master.

## The five patches (cycle-0 suite, naive P1 = baseline of record)

| patch | window (world m) | tris | E | kinked/edges | maxTau | flat | slivers | fidelity |
|---|---|---:|---:|---|---:|---:|---:|---|
| P1 curvy | whole scene | 86 | 0.0315 | 27/30 | 0.0062 | 3/86 | 4 | grid RMSE 0.2091 |
| P2 JP44MONC bank | 600..1700 × 3500..4300 | 339 | 0.507 | 101/291 | 0.0364 | 217/339 | 71 | HOLD5 50.98 m (p95 227.8) |
| P3 GR4APP12 strait | 3900..6900 × 10400..12300 | 1960 | 34.37 | 1068/1860 | 0.816 | 784/1960 | 185 | Band-5 SOUNDG 4.3133 (n=264) |
| P4 NO5D1211 wall | 1900..2400 × 3000..3700 | 931 | 244.5 | 264/869 | 36.16 | 547/931 | 386 | (no charted rung in-window: stress patch) |
| P5 trench_80 | whole chart | 1090 | 0.345 | 429/1032 | 0.0107 | 612/1090 | 559 | grid RMSE 0.9762 |

Truth validation of the eyes themselves: NO3B1208→NO5D1211 SOUNDG RMSE **34.2731 reproduces the
enc_breakthrough scorecard's 34.273 bit-exact**; ORIG (originals-exact) eyes read exactly 0.0000 on
every patch/variant once the two legitimate node-merge conventions (sounding-first, first-level-wins)
are excluded by construction.

## Which degrees of freedom contributed what (ablation across all 5 patches)

| mechanism | E effect | kink-count effect | truth effect | verdict |
|---|---|---|---|---|
| **kink-driven flips** (DDT family, new 2D-turn cost, convexity + Rippa-92 sliver guard) | −4..−9% naive E where it can fire; **blocked 100% on P4** (124/124 gain-positive flips sliver-guarded) | none measured | **P1 +5.3% (veto FAIL), P5 +1.0%** without allowance; with allowance: P1/P4 0 flips, P3 +0.35%, P2 HOLD bit-identical, P2 ISO L=10 meanTurn **21.18→17.57° (−17%)** | keep lab-only |
| **tension-driven insertion + z-descent** (Hormann C1 prior in honest ladder brackets, mu keep-rule) | −2..−3% | none (ISO bit-identical) | P1 grid **−0.3%** (safe), P3 +0.1% | **z-descent is INERT on top of the prior** (moved=0 everywhere — the prior already sits at the kink-energy optimum); keep lab-only |
| **directed hinge insertion** (worst unjustified crossed kink, closed-form gradient-alignment z, keep iff dE > mu **OR u-count drops**) | +0.8..+4.8% (the count rule spends energy) | P1 u45 1→**0** (55.3→37.1°); P3 u45m 65→**54 (−17%)** | P3 bit-identical to 7 digits; P1 +0.8% | the only mechanism that moves the actual objective; lab-only |
| **xy integer-grid moves** | 0 (moved=0 with 16 free vertices present) | — | — | **deleted** (inert) |
| **phi_allow** (source-turning density, R = 2×median link, 1 param A) | stratifies E: curvy −100%, P3 −55%, P4 −0.1%, P5 −1.3% | — | makes flips truth-safe (veto passes everywhere) | **the night's key instrument; shipped in kink_audit** |
| **full `--strip` baseline** (production ears-only path) | E **worse on every patch it inserts into** (P2 0.507→1.221, P5 0.345→0.585) | — | mixed (P3 soundg −1.8%, P2 HOLD +20%) | confirms DECISIONS 2026-12-02: naive default stands |

## The Goodhart traps, and what defeated each

1. **Plateau escape** (flat faces cost nothing): flat_faces standing eye on every ENERGY card
   (e.g. P4 547/931). Guard-off flip probe on P4 released −58% E but raised flat faces 547→619 and
   slivers 386→426 — the trap made visible and documented, not merged.
2. **Sliver laundering** (relieve kinks by creating thin-along-gradient slivers): exact-orient2d
   convexity + min-angle guard (20° with the Rippa-92 not-worse exception). The FLIPDIAG funnel card
   shows the price: P4/P5 lose ~99% of gain-positive flips to it — **the kinks live ON slivers**, so
   flips alone are structurally unable to help there.
3. **Energy-metric cheating** (count-rule insertions that RAISE E): defeated by making the rule
   explicit — keep iff dE > mu OR the unjustified mid-edge kink count drops — and reporting both
   numbers together (P3: +4.8% E for −17% u45m, printed side by side in every card).
4. **mu not transferring** (fixed mu=0.01 exceeds P1's entire energy scale): caught on the first
   insert run (kept=0); mu exposed as a flag and swept, default set to 0 (budget-bounded) in the lab.
5. **Eyes lying**: (a) strict crossing span dropped ALL vertex-on-level edges (every contour vertex
   sits exactly on a rung) — half-open span fix; (b) near-endpoint crossings understate turns —
   u45m (mid-edge only) separated from u45; (c) the INSERT card's running "before" mislabeled the
   start total; (d) an eps² denominator bias gave parallel gradients phantom tension (plane fixture).

## Verbatim text-eye cards (before → after, directed hinge insertion on P1)

```
BEFORE (naive):                                    AFTER (--insert-kink 60 --mu 1e-5):
ENERGY E=0.0314845 edges=30 kinked=27              ENERGY E=0.0301707 edges=33 kinked=30
        mean=0.00116609 max=0.00616953                     mean=0.00100569 max=0.0035785
        flat_faces=3/86 slivers=4                          flat_faces=3/88 slivers=4
KINK L=5 crossed=11 k30=1 k45=1 u45=1              KINK L=5 crossed=12 k30=1 k45=0 u45=0
        max=55.27deg mean=17.43deg                         max=37.14deg mean=15.98deg
TRUTH grid rmse=0.2091 mean=+0.0055                TRUTH grid rmse=0.2107 mean=+0.0044
ISO L=5 maxTurn=15.31deg kink45=0                  ISO L=5 maxTurn=15.31deg kink45=0 (unchanged)
```
(The 55° "kink" was a near-endpoint crossing — the stitched L=5 isobath never turned 55°; cycle 4's
u45m metric exists precisely because of this card comparison.)

Stratification card (the phi_allow result, A=1.0):

```
P1 curvy      E=0.0315 -> E=0.0000   (100% of tension explained by the chart's own turning)
P3 GR4APP12   E=34.37  -> E=15.50    (45% unexplained — the genuinely unjustified population)
P4 NO5D1211   E=244.5  -> E=244.4    (0.1% — wall bending sits between sparse rungs; it IS the terrain)
P5 trench_80  E=0.345  -> E=0.341    (1.3%)
```

## Full-chart validation (winner: allowance + flips; deterministic, invariants hold)

| chart (full) | nodes | naive E | allowed E | +flips E | flips | wall | fidelity |
|---|---:|---:|---:|---:|---:|---:|---|
| trench_80 | 563 | 0.345 | 0.341 | 0.340 | 2 | 0.02 s | grid +1.0% |
| NO5D1211 | 12.9k | 663.95 | 663.95 | 655.66 (−1.2%) | 315 | 17.9 s | ORIG 0.0000 |
| JP44MONC | 17.7k | 59.35 | 41.21 (−30.6%) | **33.24 (−44% vs naive)** | 869 | 82 s | **HOLD 198.28 → 197.76 (−0.26%, better)**, ORIG 0.0000 |

Band-5 cross-band pairs were NOT re-scored: no patch-level signal supports a Band-5 change (truth
never improved beyond noise anywhere), so the corpus run would measure nothing but noise. The
82 s JP44MONC wall is the restart-on-flip scan (O(flips·E)); a queue-based loop would be ~0.5–2 s —
moot under the verdict below, noted for completeness.

## Honest limits

- **Sample:** 5 patches + 3 full charts, one night, one operator (me). The stratification percentages
  (100%/45%/0%) are patch-level, not corpus-level.
- **The "unjustified" classifier is crude:** distance to a ≥45° charted corner misses kinks forced by
  dense rungs (P3's wall population) — the allowance catches those through turning DENSITY, but a
  principled phi_allow tied to rung spacing was not built.
- **Nothing improved truth.** Four independent mechanisms, zero truth wins — consistent with the
  enc_breakthrough information-ceiling finding; smoothness and fidelity decouple exactly as STATUS.md
  warns ("P1 on Delaunay TIN proved a strong baseline").
- **CT lattice marching** shows foldback artifacts of its own (139–180° turns on near-flat lattice
  cells) — the CT smoothness claim rests on mean turn, not max turn.
- Known pre-existing debt untouched: lizard failures in `src/validate/profile_chain.cpp` (filed task
  #144), this box's broken `clang-format` shim.

## Recommendation (judged against DECISIONS 2026-12-02)

**Do not promote anything into `densify`; the naive P1 default stands.** The promotion rule (corpus
Band-5 geomean < 1.0, no cell worse than +2%, gate image) is not met and, given the truth results, is
not plausibly met by any extension of this mechanism family. **The durable outputs are:**

1. `src/validate/kink_audit` — ship as a QC/diagnostic command (a future `leadline kink-audit`):
   "how much bending does this chart's reconstruction carry that its own contours do not explain?"
   with foldback detection. Zero fidelity risk, real QC value (it localized P4's wall population and
   P3's foldbacks in seconds).
2. `tools/patch_lab.cpp` + `suite.sh` — the 5-patch lab (crop, energy, KINK/ISO/TRUTH/ORIG/HOLD
   eyes) is the reusable instrument for any future surface-fairness work.
3. If a consumer for smoother P1 .iso output ever appears, the ONE candidate worth revisiting is
   directed hinge insertion with the count-aware keep rule (P1 u45 1→0, P3 u45m −17%) — but it must
   first earn a stitched-isobath win on a truth-bearing patch, which it did not tonight.

## Verification

- `ctest` (build_rel): 2/2 suites, **408/408 LL_TEST cases, 0 failed** (5 new `kink_audit_*`).
- `scripts/lint.sh` over all changed src/tests files: cppcheck OK, lizard OK; clang-format-18
  `--dry-run --Werror` clean on every touched file (lint.sh's own format step fails on this box via a
  broken python shim — env issue, not code).
- `archcheck --duplication src`: **66 pairs == master baseline** (one introduced clone — a duplicate
  median-link helper — was deduplicated into `strip_common.h` during cycle 8).
- Determinism: suite outputs byte-identical across reruns; kinkAudit determinism unit-tested.
- Invariants: originals-exact (ORIG eyes) 0.0000 on every patch/variant; no `densify` behavior
  changed; nothing pushed anywhere.

## Cycle index (LAB_LOG.md has the full story of each)

| cycle | content |
|---|---|
| 0 | patch_lab + suite; eyes caught crop misalignment, merge conventions, affine order |
| 1 | kink-driven flips; funnel eye caught butterfly-convexity + ordered-pair bugs |
| 2 | insertion + z-descent; prior already optimal (RELAXZ inert) |
| 3 | KINK eye + directed hinge insertion; count-aware keep rule |
| 4 | mid-edge u45m targeting; stitched vs counted populations decouple |
| 5 | CT baseline; 4×5 composition matrix FLAT; phi_allow stratification |
| 6 | xy ablation inert; winner veto table; verdict locked |
| 7 | full-chart scale test (−44% E at −0.26% HOLD on JP44MONC) |
| 8 | src/kink_audit + tests; eps-bias + segfault caught by final gates |
