# 131 — geo_scoreboard: the per-category fidelity + smoothness scoreboard (BRIEF §7 materialized)

**Status:** completed · **End date:** 2026-07-17 (committed d3abca5) · **Author steer:** 2026-07-17 ("настройка процесса… оптимальных метрик по
гладкости и по идентичности геоморфологическим категориям — канал, склон, тальвег, стена, банка,
яма и т.д."; decided same day: head block = per-category accuracy strata; feature-detector
identity = a LATER separate task) · **Owner:** Opus (spec by Fable; design verified against
sources by a max-effort Plan pass 2026-07-17)

> **Done — what this produced, for the next session:**
> - `geo_scoreboard [v1|v2] [stride] [--methods ...] [--k] [--no-smooth]` +
>   `src/validate/scoreboard.{h,cpp}` + 8 invariant tests. Deterministic; partition exact.
> - **The authoritative first run is §8** (v2 stride 1): naive is the floor almost everywhere;
>   ct wins ONLY curvature-anchored categories (thalweg −10%, bank −4%) and LOSES where curvature
>   must be invented (pit, escarp); mls dominated + thousands of bracket violations; hss/case1 win
>   only nearshore. Every claim names its category row (population rule).
> - **Ceiling analysis (§8): a PERFECT category-gated ct moves the whole field only −1.25%** —
>   estimator-level headroom is nearly exhausted on this fixture.
> - **Author decision (2026-07-17): dig at the flat+channel error (14.7% of field error on 4.7%
>   of nodes, channel entrance ~(605,70)) — bridge triangles, a TRIANGULATION lever → #139.**
> - Follow-ups spun off: #132 (sweep, Sonnet), #128 (curvy fixture → re-baseline §8 after),
>   per-category level *set* for smoothness (deferred, §8 Build state), real-chart categorizer
>   on the NodeCategorizer seam (deferred, §9).

## 1. Context and goal

BRIEF §7 promises fidelity "overall and per region (channel / bank / slope / flat)" and the
headline "Stage-4 over Stage-3 delta per region" — but no single instrument prints that table.
The metrics are smeared over ~10 eyes, and three same-week investigations (#123 field mean /
profile eye / #125 worst-per-cell) produced population-scoped verdicts that read as
contradictions. This task builds THE scoreboard: one deterministic CLI that, for every
geomorphological category, prints every estimator's per-node accuracy AND the surface/isobath
smoothness — so algorithm candidates and parameter sets are compared on one uniform surface
(docs/RESEARCH_LOOP.md rung 3c, and the instrument rung 4's sweeps re-run per parameter set).

The tool prints NUMBERS ONLY — no "better/worse", no verdicts (canon #100). The agent reads the
table, forms err = value − truth per cell, and writes the verdict row into §8 here.

## 2. Glossary (executor assumes no repo jargon)

- **truth** — held-out dense ground truth, `LabScene.truth` (`TruthField`, 401×401 @2.5 m on v2);
  never a pipeline input. `buildLabScene("v1"|"v2")` in [src/validate/lab_scene.h](../../src/validate/lab_scene.h).
- **naive / P1** — `baryDepth(tin, face, q)`: linear interpolation of the containing face's 3
  corner depths ([src/interpolate/sample.h](../../src/interpolate/sample.h)). The baseline.
- **geo methods** — `geomorphDepthAt(mesh, wf, face, q)` with `mesh.af.params.method` toggled in
  `{MlsC0, TangentBlend, CloughTocher}` ([src/interpolate/aniso_estimator.h](../../src/interpolate/aniso_estimator.h):16);
  toggle-and-restore pattern = `geoWith` in [tools/case1_profile.cpp](../../tools/case1_profile.cpp):62.
- **hss / case1** — `zByRule(env, ZRule::Hss|Case1, face, q)`
  ([src/validate/point_probe.h](../../src/validate/point_probe.h):60), env = `ProbeEnv{mesh,wf,ll,truth}`.
- **bracket** — chart-interval bracket: an estimate must stay inside the source-chart depth
  interval of its face; predicate exists file-local in point_probe.cpp:32 (`inBracketPredicate`),
  exported by this task as `zInChartBracket` (commit 4).
- **IsoStats** — `{components, tiny(<20m), lengthM, meanTurnDeg}` of an isobath family,
  [src/validate/iso_eye.h](../../src/validate/iso_eye.h):34; sub-TIN sampler `sampledSubTin` (face-subset arg).
- **dihedral** — free-edge fold angle between adjacent faces of a surface family;
  `edgeDihedral`/`surfaceDiagnostics` in [src/validate/surface_diag.h](../../src/validate/surface_diag.h)
  (returns geo AND naive pairs per edge; `nullopt` on slivers — count as `abstained`, never silently drop, #117 lesson).
- **VerifSeabedParams** — the analytic v2 scene ([src/seabed_verif.h](../../src/seabed_verif.h):25):
  coastY=70, Dean deanA=0.15, escarpment tanh(y≈850, W=55, drop 40), channel axis
  `verifChannelAxisX` (X0=520, amp=120, wave=0.0055, bedHalfWidth=40, sideSlope=1/3,
  projectDepth=12), bank Gaussian(250,700,H4,σ70), pit Gaussian(780,400,d5,σ40). Analytic depth
  `verifSeabedDepth`. The scene the categorizer must mirror EXACTLY.

## 3. Architecture (verified against sources 2026-07-17)

New module `src/validate/scoreboard.{h,cpp}` + thin CLI `tools/geo_scoreboard.cpp` + tests
`tests/scoreboard_test.cpp`. NOT into point_probe.cpp (669 lines, different responsibility);
the shared truth-node walk is EXTRACTED from it, not copied a third time (#110 dedup):

```cpp
// point_probe.h (commit 4): extraction of the fieldAudit walk (point_probe.cpp:509-529)
void forEachInHullTruthNode(const Stage4Mesh &mesh, const TruthField &truth, int stride,
                            const std::function<void(int face, Point q, int i, int j)> &fn);
[[nodiscard]] bool zInChartBracket(const ProbeEnv &env, int face, double z); // export of :32
```

```cpp
// scoreboard.h — categories (10 = the printed row order)
enum class GeoCat : std::uint8_t
{ Channel, Slope, ThalwegAxis, Wall, Bank, Pit, Escarpment, Flat, Nearshore, Land };
constexpr int kGeoCatCount = 10;
[[nodiscard]] GeoCat categorizeV2Node(const VerifSeabedParams &p, double x, double y);
[[nodiscard]] GeoCat categorizeV1Node(const SeabedParams &p, double x, double y);
[[nodiscard]] const char *geoCatName(GeoCat c);

using NodeCategorizer = std::function<GeoCat(double wx, double wy)>;
// ^ THE pluggable category-source seam: v2/v1 analytic closures now; real charts LATER via a
//   factory over classifyAll (feature_support.h) + Case1Route — zero changes to walk/printers.

struct ScoreCtx { LabScene &sc; const WallField &wf; const LevelLines &ll; }; // sc non-const: method toggle
enum class EstCol : std::uint8_t { Naive, Mls, Tangent, Ct, Hss, Case1 };
constexpr int kEstColCount = 6;
[[nodiscard]] double estimatorValue(const ScoreCtx &ctx, EstCol est, int face, Point q);

struct CatEstStat            // one (category × estimator) cell: VALUES only
{
  int n = 0;
  double sumAbs = 0.0;       // printer emits mean = sumAbs/n
  double worstAbs = 0.0;
  double worstX = 0.0, worstY = 0.0;
  double worstTruth = 0.0, worstEst = 0.0;  // agent forms the signed err
  int bracketViol = 0;       // !zInChartBracket(env, face, est)
};
struct ScoreboardSpec { int stride = 2; std::array<bool, kEstColCount> methods{}; NodeCategorizer categorize; };
using ScoreboardGrid = std::array<std::array<CatEstStat, kEstColCount>, kGeoCatCount>;
[[nodiscard]] ScoreboardGrid scoreboardAudit(const ScoreCtx &ctx, const ScoreboardSpec &spec);

// smoothness block
enum class SurfFamily : std::uint8_t { Naive, GeoMls, GeoTangent, GeoCt, Hss };
struct FamilySpec { SurfFamily family = SurfFamily::Naive; int k = 4; };
[[nodiscard]] TinField familySurface(const ScoreCtx &ctx, const FamilySpec &spec); // built ONCE per family
[[nodiscard]] IsoStats isoStatsInCategory(const std::vector<Segment> &segs, double scale,
                                          GeoCat cat, const NodeCategorizer &categorize); // segment-midpoint label
[[nodiscard]] std::vector<GeoCat> faceCategories(const Stage4Mesh &mesh, const NodeCategorizer &categorize);
struct CatDihedral { double geoMeanDeg=0, geoWorstDeg=0, naiveMeanDeg=0, naiveWorstDeg=0; int edges=0; int abstained=0; };
[[nodiscard]] CatDihedral categoryDihedral(const ScoreCtx &ctx, const std::vector<GeoCat> &faceCat, GeoCat cat);
```

**categorizeV2Node — priority chain (if/else order), each band justified:**
1. **Land**: `y < coastY` (mirrors verifSeabedDepth's own early return — no water feature on land,
   including the channel).
2. **Channel family — EXACT predicate, no tuned width**: extract the cut formula from
   `verifSeabedDepth` (seabed_verif.cpp:48-50) as exported `verifChannelCutDepth`, have
   `verifSeabedDepth` call it (commit 1, bit-identical arithmetic); then *node is channel* ⇔
   `verifSeabedDepth(...) <= verifChannelCutDepth(...)` (the cut branch won the `max`; ties →
   Channel). The predicate self-terminates where the cut daylights into deeper water. Sub-split by
   `off = |x − verifChannelAxisX(p,y)|`: **ThalwegAxis** `off <= 20.0` (= bedHalfWidth/2, inside
   the flat bed, covers the jittered fairway soundings); **Flat** `off <= bedHalfWidth` (the
   horizontal DRGARE bed, case-2 regime); **Channel** else (1V:3H side slopes — the
   strip-escape/bridge regime where #123/#125 saw the worst tails).
3. **Bank**: `dist to (250,700) <= 2.5·σ70`. 4. **Pit**: same with σ40. Rationale for 2.5σ:
   residual amplitude ≈ e^{−3.125} ≈ 4.4% → 0.18–0.22 m ≈ the repo's own visible-difference
   margin `kFieldWorseMarginM = 0.25` (point_probe.cpp:466); flanks INCLUDED (the #125 pit-flank
   finding lives on the flank; the fixture's 1.6σ constant exists only to keep fishnet soundings
   off the feature — different purpose, do not reuse).
5. **Escarpment**: `|y − escarpY| <= 2·escarpW` (tanh(2)=96.4% of the drop). Priority BELOW
   Bank/Pit: the most local feature wins (bank's 2.5σ ring reaches y=875 where its 2.4 m
   dominates the 0.7 m escarpment onset).
6. **Nearshore**: `y >= coastY && deanA·(y−coastY)^{2/3} < nearshoreNoSoundingDepth` — the
   fixture's own no-sounding rule verbatim (strip ends y≈262).
7. **Slope**: everything else (the HSS home regime).

`categorizeV1Node`: Wall (`|x−wallX|<=25 && wallY0−25<=y<=wallY1+25`) → ThalwegAxis
(`off<=0.5·channelSigma`) → Channel (`<=2.5σ`) → Bank (2.5σ) → Slope; other rows n=0.
Every row is emitted even when n=0 (grid completeness, the #125 rule). Note each category maps to
a distinct estimator regime (flat=case-2, flanks=strip-escape, nearshore=pure-HSS,
bank=shoal-anchor, pit=bridged) — rows read against case1_field's route buckets.

## 4. CLI and output (numbers only)

`geo_scoreboard [v1|v2] [stride=2] [--methods naive,mls,tangent,ct,hss,case1] [--k 4] [--no-smooth]`
(arg/printer/CMake pattern mirrors [tools/worst_cell.cpp](../../tools/worst_cell.cpp)). Per-category
iso level = `midChartLevel(chartLevelsUnique(chart), meanTruthOfCategory)` (point_lab precedent).

```
=== geo_scoreboard: scene=v2 stride=2 k=4 methods=... ===
=== errors: category n | per estimator: mean|err|  worst(signed)@(x,y)  bv=bracketViol ===
channel    n= 2210 | naive 0.612 -7.28@(605,70) bv0 | mls 0.501 -6.04@(605,70) bv1 | ...
...
TOTAL      n=40401
=== smoothness: S category @level family comp/tiny/turnDeg/lenM [dih geoMean/geoWorst naiveMean E A] ===
S slope   @7.5 truth  2/0/ 8.1/1520.4
S slope   @7.5 mls    5/2/31.2/1502.7  dih 9.8/41.3 6.2 E140 A12
```

## 5. Промер (invariant tests, `tests/scoreboard_test.cpp`, LL_TEST)

1. `scoreboard_v2_category_spot_checks` — pure categorizer: (250,700)→Bank, (780,400)→Pit,
   (axis(300),300)→ThalwegAxis, axis+30→Flat, axis+50→Channel, (520,40)→Land (even on the axis),
   (100,150)→Nearshore, (100,500)→Slope, (100,900)→Escarpment.
2. `scoreboard_partition_counts_sum` — flat fixture + two-region lambda categorizer: Σ n over
   rows == walked in-hull count; every node in exactly one row.
3. `scoreboard_deterministic` — two runs field-equal.
4. `scoreboard_naive_bracket_zero` — Naive column bracketViol==0 on every row (BRIEF §7 bracket
   invariant for the baseline).
5. `scoreboard_v1_plane_sanity` — v1 Slope row: naive mean|err| below a measured-then-pinned
   bound (start 0.3 m; record the measured value HERE when pinning).
6. `scoreboard_v2_params_in_sync` — `sc.truth.at(i,j) == verifSeabedDepth(VerifSeabedParams{},x,y)`
   at 2–3 nodes: guards silent scene↔categorizer desync.
7. `scoreboard_iso_identity_filter` — constant-category lambda ⇒ isoStatsInCategory == isoStats.
8. `scoreboard_dihedral_flat_zero` — flat fixture: geo/naive dihedral means == 0, abstained
   reported; deterministic.

## 6. Commit sequence (≤50 non-test lines, ≤2 source files, ≤1 substantive class each; промер named)

| # | commit | files | промер |
|---|---|---|---|
| 0 | this task file | docs | — |
| 1 | `verifChannelCutDepth` extracted+exported; `verifSeabedDepth` calls it | seabed_verif.{h,cpp} | full ctest green; `case1_field v2 3` stdout byte-identical pre/post |
| 2 | `GeoCat` + `categorizeV2Node` (+CMake core reg) | scoreboard.{h,cpp} new | tests 1+6 |
| 3 | `categorizeV1Node` + shared band constants | scoreboard.{h,cpp} | v1 spot checks |
| 4 | `forEachInHullTruthNode` extracted (fieldAudit rewired) + `zInChartBracket` export | point_probe.{h,cpp} | ctest green; `case1_field v2 3` AND `worst_cell v2 5 5` stdout byte-identical pre/post |
| 5 | `ScoreCtx`+`EstCol`+`estimatorValue` (restores entry method) | scoreboard.{h,cpp} | unit: Naive==baryDepth, Mls==geomorphDepthAt@default; flat fixture: all six == kFlatZ0 |
| 6 | `CatEstStat`+`ScoreboardSpec`+`scoreboardAudit` | scoreboard.{h,cpp} | tests 2,3,4,5; parity: v2 channel-row worst == `worst_cell v2 5 5` worst cell values |
| 7 | `SurfFamily`+`familySurface`+`isoStatsInCategory` | scoreboard.{h,cpp} | test 7; determinism |
| 8 | `faceCategories`+`CatDihedral`+`categoryDihedral` | scoreboard.{h,cpp} | test 8; v1 Slope naive dihedral measured-then-pinned |
| 9 | CLI errors block + CMake | tools/geo_scoreboard.cpp | run twice → diff empty; TOTAL n == `case1_field v2 2` n |
| 10 | CLI smoothness block + `--k/--no-smooth/--methods` | tools/geo_scoreboard.cpp | v1+v2 run; Flat(bed) naive dih ≈0; Wall row n=0 on v2 |
| 11 | session verdict rows §8 (agent-written); task → completed | docs | — |

Commits 9 (~85 lines) and 10 exceed the 50-line letter the way `case1_field` (85) and
`worst_cell` (112) did — flagged here, not silently. If micro-commits 5–8 read as noise, merging
5+6 and 7+8 is pre-approved (the #125 precedent `f2803b1` landed 138 cpp lines at once).

## 7. DoD (quantifiers intact) and kill criteria

- DoD: `geo_scoreboard v2` prints **all 10 category rows** (n=0 rows included) × **all 6
  estimator columns** with n/mean/worst@(x,y)/bracketViol, plus the smoothness block for
  ≥ {truth, naive, mls, ct, hss} families; **all 8 tests** green; **both** byte-identity промеры
  (commits 1 and 4) held; determinism verified by double-run diff. The §8 table below has ≥1
  verdict row written by the agent.
- Kill / stop-and-escalate: (a) extraction commit CANNOT keep case1_field/worst_cell output
  byte-identical → stop, the walk has hidden coupling — report, don't force; (b) categorizer
  spot-checks conflict with the analytic scene (test 6 fails) → the fixture changed under us —
  re-sync with #128 owner before proceeding; (c) smoothness block slower than ~60 s on v2
  default → do NOT optimize silently; `--no-smooth` exists, report the cost (slow-means-dont-do-it).

## 8. Session table (agent fills; the tool never writes a verdict)

| # | scene | methods | worst category (naive) | which method wins it | any method worse than naive anywhere? | note |
|---|---|---|---|---|---|---|
| 1 | v2 stride 1 (160801 nodes) | all 6 | flat 1.313 @(605,70); channel 0.982; thalweg 0.928; pit 0.664 | thalweg→ct 0.831; bank→ct 0.427; nearshore→hss 0.127/case1 0.130; flat/channel→NONE | yes — mls loses every category (bv 1000s); ct loses pit 0.782>0.664 & escarp 0.642>0.513 | partition exact (Σn=160801); parity: Flat worst 7.28@(605,70) == worst_cell cell(3,0) |

### First-run verdict (2026-07-17, Opus; full-resolution stride 1 — the authoritative run)

Population = each category's in-hull truth nodes at full resolution. Per-category mean|err| (m):

| cat | n | naive | mls | tangent | ct | hss | case1 | winner |
|---|---|---|---|---|---|---|---|---|
| channel | 3287 | 0.982 | 1.191 | 0.982 | 1.077 | 1.102 | 1.031 | naive≈tangent |
| slope | 60730 | **0.269** | 0.306 | 0.375 | 0.304 | 0.720 | 0.466 | naive |
| thalweg | 4289 | 0.928 | 1.229 | 0.930 | **0.831** | 1.341 | 1.296 | **ct −10%** |
| bank | 15045 | 0.444 | 0.555 | 0.500 | **0.427** | 0.608 | 0.475 | **ct −4%** |
| pit | 5025 | **0.664** | 0.671 | 0.669 | 0.782 | 1.115 | 0.699 | naive (ct WORST) |
| escarp | 30150 | **0.513** | 0.546 | 0.710 | 0.642 | 1.428 | 0.992 | naive (ct worse) |
| flat | 4302 | 1.313 | 1.657 | 1.313 | **1.293** | 1.548 | 1.544 | ct (marginal) |
| nearshore | 26745 | 0.150 | 0.486 | 0.238 | 0.251 | **0.127** | 0.130 | **hss/case1** |
| land | 11228 | **0.155** | 0.720 | 0.320 | 0.507 | 0.174 | 0.155 | naive≈case1 |

**Findings (each population named):**
1. **naive is the floor to beat almost everywhere** — wins slope/pit/escarp/land outright, ties channel (tangent reproduces the plane exactly → tangent==naive by construction).
2. **ct is the ONLY geo method that beats naive on any category, and only on curved-but-anchored features** (thalweg −10%, bank −4%, flat marginal). Reproduces "only ct worth keeping" — now per-category.
3. **ct LOSES exactly where curvature must be INVENTED**: pit (0.782 vs 0.664, bottom below the deepest rung) and escarp (0.642 vs 0.513, the #123 knee overshoot). ct helps where anchored, hurts in information gaps — the sharpest statement of the ct mechanism yet.
4. **hss/case1 win ONLY nearshore** (the Dean sounding-free strip, HSS's designed home); worst or near-worst elsewhere. Confirms HSS = between-contour prior only, where soundings are absent.
5. **mls is dominated in every category** AND has massive bracket violations (slope bv4744, nearshore bv2259, escarp bv1226, bank bv1033) — it escapes the chart bracket constantly. Quantified death of raw MLS as a corrector. bracketViol is a NEW discriminating axis the mean alone hides (naive bv≈0, ct bv small, mls bv thousands).
6. **The biggest naive headroom (flat 1.313, channel 0.982) is a TRIANGULATION problem, not an estimator one** — the channel-entrance bed (605,70), where coarse-TIN bridge triangles span the dredged cut (#123 faceEscapesStrip); NO estimator helps there (all ≥ naive). Points at the TIN topology / #130 coastline-stencil, not the depth rule.

**Next candidate (what the scoreboard chooses):** the estimator-level win available is ct on thalweg/bank (modest, and it must be gated OFF on pit/escarp — a curvature-confidence gate, the idea #127 superseded but which the per-category split now re-motivates precisely). The LARGER headroom (flat/channel) is triangulation, a separate lever from the depth estimator. Production untouched.

### Ceiling analysis + author decision (2026-07-17, closes the task)

Weighted from the §8 table (population = the same stride-1 grid): even a PERFECT category gate —
ct exactly on its winning categories (thalweg/bank/flat), naive elsewhere, chosen by TRUTH —
moves the whole-field mean|err| only 0.3758 → 0.3711 = **−1.25%**. Meanwhile flat+channel hold
**14.7% of total field error on 4.7% of nodes** and NO estimator moves them (finding 6): the
error lives in the TIN topology (bridge triangles spanning the dredged cut at the channel
entrance), not in any depth rule. **Author (2026-07-17): "беру bridge-треугольники (данные
указывают туда)"** → spun off as **#139** (channel-entrance densification); the ct
curvature-confidence gate is a parallel estimator lane (measured ceiling −1.25% field-level,
but it removes ct's pit/escarp regressions — see `tools/curvature_gate.cpp` session).

### Build state (2026-07-17, uncommitted — 11 planned commits' worth of code)

Commits 1–8 (library) + 9–10 (CLI) implemented; commit 11 = this verdict. All 8 invariant tests green (367 total). Byte-identity промеры held: `case1_field v2 3` and `worst_cell v2 5 5` unchanged after the seabed_verif extraction (commit 1) and the point_probe walk extraction (commit 4). Determinism verified (errors + full smoothness runs byte-identical twice). **Known limitation (honest):** the smoothness block picks one iso level per category from the category's MEAN truth; for wide-depth-range categories (slope/thalweg spanning shelf→terrace) that level lands between rungs with few in-category crossings (0 components) — the smoothness signal is only meaningful where isobaths exist (channel/bank/pit/nearshore/escarp). A per-category level *set* (not a single mean) is the fix, deferred. Lint pass NOT yet run (uncommitted; per lint-only-before-commit).

## 9. Guardrails

- The tool prints VALUES; "better/worse" is the agent's sentence in §8 (canon #100).
- **Population rule** (RESEARCH_LOOP): any claim quoted from this table names its category row.
- Do not "fix" estimators or the fixture inside this task — measurement instrument only.
- Case1 has NO marchable surface (SubTinSpec samples geo/HSS only) — its smoothness rows are
  absent by design; extending SubTinSpec is a separate task, do not bolt it on here.
- Category borders fragment isobaths at the boundary — comparable WITHIN a row across families,
  absolute components/tiny are border-sensitive; document in the header, don't "fix" by widening.
- Real-chart categorization (classifyAll + Case1Route factory) is a follow-up task on the
  NodeCategorizer seam — out of scope here.

## 10. Relations

- RESEARCH_LOOP.md rung 3c (this instrument) and rung 4 (its sweeps — #132).
- #125 worst_cell = spatial argmax complement (cell grid, not categories) — both stay.
- #128 (fixture bumps) will change the numbers: re-baseline the §8 table after it lands.
- Feature-recognizability block (detectors on reconstruction vs truth) = LATER task, after this
  scoreboard has settled (author decision 2026-07-17).
