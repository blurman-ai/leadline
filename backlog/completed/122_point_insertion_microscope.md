# 122 — Point-insertion microscope: insert ONE point, look with eyes, judge against truth

- Stage: 4 (geomorph / surface quality instrumentation)
- Module: VALIDATE (library) + tools (CLI + plot)
- Complexity: medium — but STRICTLY sequenced; 12 small commits, each with its own named промер
- Status: completed (instrument delivered and validated; backlog hygiene close 2026-12-09)
- Progress: commits 0–4 DONE 2026-07-11 (5ebf6b4 task, 53cd092 strictlyInsideFace, lab_scene,
  iso_eye pt.1, bb971dc iso_eye pt.2 — every extraction промер byte-identical, full ctest green).
  Commits 5–9 implemented 2026-07-11 (not yet committed to git — awaiting explicit commit command
  per AGENTS.md): `src/validate/point_probe.{h,cpp}` (ZRule/zByRule/insertProbe/pickAtWorld/
  pickNextProduction/probeContext/scoreWindow/midChartLevel) + `tests/point_probe_test.cpp` (7
  tests, all 5 §5-invariant tests plus 2 pick-determinism tests, all green) + `tools/point_lab.cpp`
  skeleton (`--pick next` only, `--z p1|geo|hss|<value>`, `--window`, `--k`; `--at`/`--spot`/
  `--group` deferred to commit 10). Full ctest green throughout (347 tests). First L1-control
  measurement run and logged in §9. The executor continues at commit 10 (`--at`/`--group N`/
  `--spot` + stdout plot data, §7).
- Relates: #117 (Steiner wrinkle gate — the measured facts this task builds on), #115 (vertex
  provenance — deliberately DEFERRED, see §8), #090 (placement-argmax — future rung L4 of the
  ladder, NOT this task), #100/#103 (agent-eyes token canon), #063 (the previous rollback spike)
- Executor note: this task is written to be executable WITHOUT prior repo context. Every term is
  defined in §2. If you meet a term or fact not covered here, READ the referenced file before
  acting — do not guess.

## 1. Context and goal (read first, do not skip)

The author saw the geomorph surface's mid-isobaths as jagged "confetti" in the isobath-eye gate
(`gates/isobath_eye_v1.png`, `tools/isobath_gate.cpp`) and demanded a return to the principle
"one point at a time": a mechanism where an AI agent inserts ONE point (or one small group) into a
ready surface — with all auxiliary decision-time data (gradients, classifier flags, hLocal, HSS
prior) — and LOOKS, via a small image plus a few numbers, whether that single insertion brought the
surface closer to the synthetic truth grid. If it did not, the agent analyzes why, records the
cause, and changes the algorithm or stops. Maximum visual information per step, minimum tokens per
step.

**Critical framing — do not "fix" the wrong thing.** The confetti is a READ-PATH artifact:
`geomorphDepthAt` (src/stage4.cpp) switches branches per face (flat-face silence vs slope
corrections vs wall reads), and `sampledSubTin` in tools/isobath_gate.cpp samples each face on an
independent lattice, so the branch steps surface as broken isobaths. The INSERTION path
(`src/interpolate/refine.cpp`: centroid of worst face, z = plain P1) is measured-good — task #117
found P1 densification improves global closure (−8.64% → +2.78%) and halves the free-edge dihedral
(9.82° → 4.01°). This task builds the measuring instrument; it does NOT fix the confetti, does NOT
change the estimator, does NOT change any production behavior. The instrument's purpose is to turn
the author's open question "roll the geomorph field back a third time, or fix it?" into a ladder of
per-point falsifiable measurements (§6).

## 2. Glossary for the executor (one line each; read the file if unsure)

- **Truth grid / TruthField** — dense synthetic seabed used ONLY as held-out validation, never as
  pipeline input (`src/truth_field.h`). The pipeline sees only the sparse chart built from it.
- **Scene v1** — the "headline" analytic seabed + its sparse chart; **scene v2** — the verification
  seabed (Dean nearshore + horizontal dredged channel; `src/seabed_verif.{h,cpp}`). Both are built
  in `buildScene()` inside `tools/isobath_gate.cpp` (to be extracted, §4 commit 2).
- **Промер** (check sounding) — a deterministic numeric measurement printed by a tool, judged
  before/after. A task step without a named промер is under-specified — that rule is binding.
- **Gate** — a PNG image a human eyeballs; lives in `gates/` (gitignored, described in
  `gates/*_GALLERY.md`).
- **Naive / P1** — barycentric interpolation on the TIN face (`baryDepth`, `src/tin_field.h`).
- **Geomorph field / GEO** — `geomorphDepthAt(mesh, wf, face, q)` (`src/stage4.cpp`): wall-aware
  read, else `anisoEstimateAt` (MLS corrections; `src/interpolate/aniso_estimator.cpp`).
- **HSS prior** — contour-profile interpolation `hormannAtDepth(ll, p, zRef)`
  (`src/interpolate/hormann_profile.h`); refuses (`ok=false`) outside the contour ladder.
- **Closure** — how much of the naive→truth gap an estimate closes at a point:
  `(est − naive)/(truth − naive)`, in %. Defined/used in `tools/upscale_lab.cpp`.
- **Bracket** — an inserted z must lie within its containing face's corner-depth span
  (`inBracket` in `src/interpolate/refine.cpp`).
- **Wrinkle gauge** — truth-free surface-quality eye: bad C0 folds on free edges + mean/worst
  free-edge dihedral (`src/validate/surface_diag.{h,cpp}`).
- **MeshDiff / snapshot** — before/after mesh comparison: `movedSourceVertices` (must stay empty —
  originals are immutable), `createdVertices`, `maxZDelta`, locality box
  (`src/validate/geometry_snapshot.{h,cpp}`).
- **anisoEstimateTrace** — single-point estimator microscope: per-corner MLS trace (coherence,
  ring range, raw fit, clamped fit, contribution) (`src/interpolate/aniso_estimator.h`).
- **hLocal / correspondence** — per-vertex distance to the corresponding neighbor contour
  (`src/geomorph/contour_correspondence.h`).
- **AnisoField `af`, WallField `wf`** — precomputed per-face gradients / wall z-doubling; both are
  members or companions of `Stage4Mesh` (`src/stage4.h`).

## 3. Deliverable — three pieces

1. **Library** `src/validate/point_probe.{h,cpp}` — testable core: pick a point, insert it with a
   chosen z-rule, score a local window against truth, report context. (Commits 5–8.)
2. **CLI** `tools/point_lab.cpp` + **plot** `tools/plot_point_lab.py` — the agent-facing tool: one
   run = one insertion = ≤25 stderr lines + one small (~400 px) PNG on demand. (Commits 9–11.)
3. **Agent protocol + session log** — §6 of this file; verdict rows are appended HERE.

## 4. Architecture (fixed by the approved plan — do not redesign)

### 4.1 Extractions first (dedup rule: these become 2nd/3rd consumers)

- `strictlyInside` (file-local in `src/interpolate/refine.cpp`) → export from
  `src/interpolate/refine.h` as `strictlyInsideFace(const TinField&, int face, const Point&)`.
  Then DELETE the duplicate in `tools/upscale_lab.cpp` (~line 193 — it carries a comment
  "candidate for exporting from refine.h"; that graduation happens now).
- `buildScene("v1"|"v2")` (file-local in `tools/isobath_gate.cpp`) → new
  `src/validate/lab_scene.{h,cpp}`:
  `struct LabScene { Stage4Mesh mesh; TruthField truth; };`
  `LabScene buildLabScene(const std::string &name);` — verbatim move, including the v2
  `buildVerifChart` options. Also home for the future typed spot list `labSpots(name)` (commit 10).
- `sampledSubTin` / `faceLattice` / `toSegments` + the isobath statistics (components / tiny
  islands <20 m / length / mean turning angle, currently computed inside `printStats`) →
  new `src/validate/iso_eye.{h,cpp}`:
  `struct IsoStats { int components; int tiny; double lengthM; double meanTurnDeg; };`
  `IsoStats isoStats(const std::vector<Segment>&, double scale);`
  `sampledSubTin` gains an OPTIONAL face-subset parameter (default = all faces).
  **Промер of the extraction commits: `isobath_gate v1`/`v2` stdout+stderr stay byte-identical.**

### 4.2 New library `src/validate/point_probe.{h,cpp}`

```cpp
enum class ZRule : std::uint8_t { P1, Geo, Hss, Explicit };
struct PointPick { int face; Point q; };            // WHERE, integer grid coords
struct ProbeContext { AnisoTrace trace; bool flat; bool wallPath;
                      HormannSample hss; /*grad*/ std::array<double,2> grad;
                      double hLocalMean; double zTruth; };
struct LocalScore { double rmseP1; double rmseGeo; int n;
                    double dihedralMeanDeg; double dihedralWorstDeg; int badFolds;
                    IsoStats isoN; IsoStats isoG; };
struct PointProbeReport { ProbeContext ctx; double zInserted; bool inBracket;
                          MeshDiff diff; LocalScore before; LocalScore after; };
```

Functions (each REUSES the named existing code — do not reimplement):
- `pickNextProduction(mesh)` — run `runUpscaleAudit` (`src/validate/upscale_audit.h`) with
  `upscaleRefineParams()` overridden to `maxIterations=1`; the single `SteinerPoint` in the report
  is the production pick. Same code path as production — not a lookalike.
- `pickAtWorld(mesh, wx, wy)` — `mesh.quant.toGrid` → locate containing face (DCEL walk, see
  `locateFace` usage in the repo) → reject unless `strictlyInsideFace` and not duplicating an
  existing node key (mirror `refine.cpp`'s integer-key dedup).
- `zByRule(rule, ...)` — `P1`: `baryDepth`; `Geo`: `geomorphDepthAt`; `Hss`: `hormannAtDepth`
  with z-ref = naive, falling back to P1 when `!ok` (the isobath_gate convention); `Explicit`: value.
- `probeContext(...)` — `anisoEstimateTrace` + `isFlatFace` + wall-path flag (extract the small
  `faceOnWallPath` helper from `tools/upscale_lab.cpp` into the shared surface — ONE copy) +
  `af.grads[face]` + mean corner `hLocalFromCorrespondence` + truth at nearest grid node.
  ALL context reads happen on the BEFORE mesh.
- `insertProbe(mesh, pick, rule)` — `captureSnapshot` → append one node
  (`alignedChartInput(mesh)` + node with the rule's z) → `buildMeshFromCdtInput` →
  `diffSnapshots` with a `LocalityBox` = the scoring window; `inBracket` uses the same predicate
  as `refine.cpp`.
- `scoreWindow(mesh, wf, truth, centerQ, sideGrid, midLevel, k)` — deterministic index-order walk
  over truth nodes inside the window: accumulate squared errors of `baryDepth` (rmseP1) and
  `geomorphDepthAt` (rmseGeo); wrinkle over interior edges with midpoint in window via
  `edgeDihedral`; mid-isobath stats via `contourLevel` (N family) and
  `sampledSubTin(..., facesInWindow)` (G family), segments filtered to the window, `isoStats`.
  `midLevel` = midpoint of the chart-rung pair bracketing `zInserted`
  (reuse the rung-pair search pattern of `chartBracket` in upscale_lab, WITHOUT its clamping).
- The AFTER mesh gets its own `buildWallField` and the AnisoField that `buildMeshFromCdtInput`
  already rebuilds. **The after-GEO read is deliberately the production (possibly
  stencil-polluted) field — its degradation is a measurement, not a confounder** (§8).

### 4.3 CLI `tools/point_lab.cpp` (thin — all logic in point_probe)

```
./build/debug/point_lab <v1|v2> [--pick next | --at WX WY | --spot K | --group N]
                        [--z p1|geo|hss|<value>] [--window M] [--k 4]
```
- stdout = plot data for the window ONLY (cropping is C++'s job, not Python's):
  `GRID nx ny` + rows of `x y diffAfterGeoMinusTruth`, then tagged segments
  `GB x0 y0 x1 y1` (G mid-iso BEFORE), `GA ...` (G mid-iso AFTER), `T ...` (truth mid-iso),
  and one `PT wx wy z` row for the inserted point.
- stderr = the промер, **≤25 lines**, exactly this shape (real numbers will differ):

```
=== step: scene=v2 pick=next rule=p1 point (512.3,487.5) face=1234 window=210m
ctx: flat=no wall=no | naive=7.42 geo=7.51 hss=7.66(ok) TRUTH=7.90 | grad=(0.012,-0.003) hLocal=38m
  corner v=210  w=0.41 coh=0.61 ring=14 range=[ 5.00, 10.00] fit=  8.12          -> wants +0.70, adds +0.176
  corner v=98   w=0.35 coh=0.20 ring=11 range=[ 5.00, 10.00] fit=  7.61 CLAMPED  -> wants +0.19, adds +0.040
  corner v=305  w=0.24 coh=0.55 ring=16 range=[ 5.00, 10.00] fit=  8.90          -> wants +1.48, adds +0.191
insert: z=7.420 rule=p1 bracket[5.00,10.00] OK | created=1 movedSource=0 maxZDelta=0.000 locality OK
point: z_ins=7.420 truth@q=7.900 err=0.480
window n=289 | rmse P1  0.4123 -> 0.3981 (-3.4%) | rmse GEO 0.3762 -> 0.3714 (-1.3%)
wrinkle(win): dihedral mean 6.21->6.02 worst 24.1->24.1 badFolds 3->3
mid-iso L=7.50(win): N comp 4->3 len 388->401m turn 21.3->18.9deg | G comp 9->9 len 402->399m turn 33.0->31.2deg
truth iso: T comp 1 len 420m turn 8.1deg
unverified: <what this window did NOT check — e.g. wall faces skipped, HSS strip unbounded, n<30>
```

The `unverified:` line is MANDATORY (agent-operable canon: a green промер proves only what was
actually measured; the evidence must name its own blind spots). The tool prints DELTAS ONLY and
**never a verdict** — the verdict is the agent's judgment (canon of task #100: numbers are the
primary carrier; a computed boolean would invite blind trust). One exception, and it is not a
verdict: on a HARD invariant breach (`created≠1`, `movedSource≠0`, bracket FAIL) the tool exits
with a NON-ZERO code — escalation rule (b) as executable law, not advice.

### 4.4 Plot `tools/plot_point_lab.py` (~50 lines, plotting ONLY — no math)

Reads the stdin protocol above (same GRID+tags style as `tools/plot_isobaths.py`). One axes,
figsize 4×4 in @ 100 dpi (≈400 px): `imshow` of the diff grid (diverging `RdBu_r` centered at 0),
GB thin gray, GA red, T green dashed, PT as a red `+`. No crop logic in Python.

## 5. Invariant tests — `tests/point_probe_test.cpp` (+1 registration line in CMakeLists.txt)

Follow the small-scene pattern of `tests/upscale_audit_test.cpp` (`makeScene`).
1. `point_probe_locality_bracket` — after `insertProbe`: `diff.createdVertices.size()==1`,
   `movedSourceVertices` empty, `maxZDelta==0.0`, `inBracket==true`, locality box holds.
2. `point_probe_deterministic` — two identical runs → identical `zInserted` and identical
   before/after rmse values (bitwise).
3. `point_probe_zrules_match_fields` — `zByRule(P1)` equals `baryDepth`; `zByRule(Geo)` equals
   `geomorphDepthAt`; `Hss` falls back to P1 when the profile refuses.
4. `point_probe_window_rmse_known_case` — TIN sampled from a plane equal to truth → both rmse
   exactly 0; TIN offset by a constant c → rmse exactly |c|.
5. `iso_eye_stats_known_case` — one straight stitched polyline → `components==1`,
   `meanTurnDeg==0`, exact length.

## 6. Agent protocol (the microscope loop — copy into every session)

Per step (token budget: 1 tool run + ≤25 stderr lines; open the PNG ONLY when the numbers are
ambiguous, e.g. iso components changed but turn did not):

```
./build/debug/point_lab v2 --pick next --z p1 > s01.txt 2> s01.промер
python3 tools/plot_point_lab.py s01.png < s01.txt     # on demand only
```

Append ONE row per step to the session log (§9 below):
`| # | point (wx,wy) | pick | rule | z_ins | ΔrmseP1 | ΔrmseGEO | Δiso (G comp/turn) | verdict | why |`
The `verdict` column is filled by the AGENT after reading the numbers — never by the tool — and
takes one of FIVE states (closure protocol, agent-operable canon): `ACCEPT` (closer to truth, no
invariant harm), `REJECT` (worse, or wins only by gaming the window), `MIXED` (better in one
regime, worse in another — scoping question), `INSUFFICIENT_EVIDENCE` (n too small / unstable /
not reproducible — re-measure, don't guess), `ESCALATE` (needs an author decision). Every verdict
must cite the промер line(s) it rests on — no free-form optimistic summaries.

**Experiment ladder** (this is how the task answers "rollback vs fix" — keep the order):
- **L1 (control):** production rule (`--pick next --z p1`) × N points on scene v2. MUST locally
  reproduce #117's finding (P1 densification does not hurt; window rmse and N-iso improve or hold).
  If L1 fails, STOP — the microscope itself is broken; fix the instrument before judging any rule.
- **L2:** the SAME picks with `--z geo`.
- **L3:** the SAME picks with `--z hss`.
- **L4 (future, separate task):** placement change — argmax-departure per #090. The microscope is
  its промер harness; do NOT implement placement changes inside #122.

**Escalation rules (binding):**
- (a) a rule loses to L1-control on 3 consecutive points → stop that rule, read the corner traces,
  record the cause in the log (clamp / coh≈0 / flat-silence / wall), move to the next rung.
- (b) any invariant breach (`created≠1`, `movedSource≠0`, bracket FAIL) → stop the session, file a
  bug — do not keep measuring on a broken instrument.
- (c) rmseP1 improves while rmseGEO degrades over ≥5 accumulated points → that is the
  stencil-pollution signature (#117 measured it) → promote #115 (vertex provenance) to a
  PREREQUISITE before any multi-point session; record this in #115.
- (d) G-family iso stats stay confetti (components/turn ≫ N and T) while the N family converges to
  truth as points accumulate → the fix is READ-PATH (densify-then-read-P1 or read continuity), not
  placement — stop inserting and write that conclusion here for the author.

## 7. Commit sequence (STRICT; each ≤50 new lines excl. tests, ≤2 new files, ≤1 new class)

| # | Commit | Files | Промер (named, mandatory) |
|---|---|---|---|
| 0 | this task file | backlog/new/122_...md | n/a (docs) |
| 1 | export `strictlyInsideFace`; delete upscale_lab dup | refine.{h,cpp}, upscale_lab.cpp | build+ctest green; `upscale_lab --spots` stderr unchanged (diff) |
| 2 | extract `lab_scene` | +src/validate/lab_scene.{h,cpp}, isobath_gate.cpp | `isobath_gate v1`/`v2` output byte-identical (diff) |
| 3 | extract `iso_eye` pt.1: `toSegments` + `IsoStats`/`isoStats` | +src/validate/iso_eye.{h,cpp}, isobath_gate.cpp | stderr byte-identical |
| 4 | `iso_eye` pt.2: move `sampledSubTin`/`faceLattice` (+face-subset arg) | iso_eye.{h,cpp}, isobath_gate.cpp | stdout byte-identical |
| 5 | `point_probe` core: `ZRule`/`zByRule`/`insertProbe` (explicit pick) | +src/validate/point_probe.{h,cpp} | tests 1–4 partially (locality, zrules) green |
| 6 | `pickNextProduction` + `pickAtWorld` + `probeContext` | point_probe.{h,cpp} | pick-determinism test; manual run numbers in commit msg |
| 7 | `scoreWindow`: rmse + wrinkle | point_probe.{h,cpp} | known-case rmse test green |
| 8 | `scoreWindow`: mid-iso via iso_eye | point_probe.{h,cpp} | straight-line IsoStats test green |
| 9 | `tools/point_lab.cpp` skeleton (`--pick next`, `--z`, промер print) + CMake | +point_lab.cpp, CMakeLists.txt | full ≤25-line промер block pasted into §9 |
| 10 | `--at` / `--group N` / `--spot` (spots in lab_scene) + stdout plot data | point_lab.cpp, lab_scene.{h,cpp} | all 3 modes run; numbers logged in §9 |
| 11 | `tools/plot_point_lab.py` + first gate image | +plot_point_lab.py, gates/122_point_lab_first_insertion.png | eyeballed PNG referenced in commit msg + GALLERY note |

`--group N` = a sequential loop of `insertProbe` on the evolving mesh (greedy re-pick between
insertions, like production); window = padded bbox of all inserted points.

## 8. Decided defaults (author may override; do not re-litigate silently)

- **Window aperture:** 4 × `faceMeanEdge` of the containing face (the insertion's own scale);
  `--window M` (world meters) overrides.
- **After-GEO honesty:** the after-mesh GEO read is the production field on the rebuilt mesh —
  possibly polluted by the inserted node in MLS stencils. That degradation is exactly what
  escalation rule (c) measures. Do NOT special-case it away.
- **#115 provenance: DEFERRED.** All decision-time context is read on the BEFORE mesh (unpolluted
  by construction); pollution affects only after-reads inside the window, where rmseGEO measures
  it. Rule (c) is the promotion trigger — evidence-first beats on-spec.
- **`--z case1`** (the #117-winning chart-bracket + flat-silence variant): add only AFTER the
  L1–L3 table exists (it requires extracting `chartBracket`/`replayWithClamp` from upscale_lab —
  one more small commit, do not fold it into earlier ones).
- **Session log home:** §9 of this file.

## 9. Session log (append verdict rows here; do not rewrite history)

**Commit 9's промер block** (`./build/debug/point_lab v2 --pick next --z p1 --window 150`, world
window 150 m — see calibration note below the table for why the default §8 aperture was overridden
for this first point):

```
=== step: scene=v2 pick=next rule=p1 point (840.8,764.8) face=3175 window=150m
ctx: flat=no wall=no | naive=12.46 geo=11.63 hss=0.00(n/a) TRUTH=12.55 | grad=(0.001,0.011) hLocal=117m
  corner v=72    w=0.33 coh=1.00 ring=67  range=[ 10.00, 15.00] fit=  11.65         -> wants  -0.81, adds -0.270
  corner v=32    w=0.33 coh=1.00 ring=88  range=[ 10.00, 15.00] fit=  11.67         -> wants  -0.79, adds -0.263
  corner v=1824  w=0.33 coh=1.00 ring=50  range=[ 10.00, 15.00] fit=  11.58         -> wants  -0.88, adds -0.295
insert: z=12.461 rule=p1 bracket[10.00,15.00] OK | created=1 movedSource=0 maxZDelta=0.000 locality OK
point: z_ins=12.461 truth@q=12.547 err=-0.086
window n=3600 | rmse P1  0.0823 -> 0.0691 (+16.1%) | rmse GEO 0.8577 -> 0.5221 (+39.1%)
wrinkle(win): dihedral mean 0.00->0.00 worst 0.0->0.0 badFolds 0->0
mid-iso L=12.50(win): N comp 1->1 len 228->16m turn 0.0->0.6deg | G comp 1->0 len 118->0m turn 4.8->0.0deg
truth iso: T comp 1 len 150m turn 0.0deg
unverified: HSS strip unbounded here (not between two ladder rungs) -> falls back to P1
```

| # | point (wx,wy) | pick | rule | z_ins | ΔrmseP1 | ΔrmseGEO | Δiso (G comp/turn) | verdict | why |
|---|---|---|---|---|---|---|---|---|---|
| 1 | (840.8,764.8) | next | p1 | 12.461 | 0.0823→0.0691 (+16.1%) | 0.8577→0.5221 (+39.1%) | comp 1→0, turn 4.8→0.0deg | ACCEPT | L1's pass bar (§6): rmseP1 improved and N-iso held (comp 1→1, `mid-iso` line) — reproduces #117 "P1 densification does not hurt". Invariants clean: `insert:` line shows created=1 movedSource=0 maxZDelta=0.000 bracket OK, locality OK. G-iso vanished from this tiny window (comp 1→0) — one point, not yet the accumulated confetti of rule (d); watch over more points before treating as a read-path finding. HSS n/a here (`unverified:` line, chart ladder tops out at 10 m, naive=12.46 is above it). |
| 2 | (840.8,764.8) | next | geo | 11.633 | 0.0823→0.6888 (−736.7%) | 0.8577→0.6732 (+21.5%) | comp 1→0, turn 4.8→0.0deg | REJECT | Same pick, same 150 m window as row 1 (verifier: Fable, 2026-07-11). Loses to L1-control on every column: `point:` err −0.913 vs −0.086 (10×), P1 surface POISONED 8× (`window` line), GEO gain +21.5% < control's +39.1%, and N-iso turn 0.0→4.9° — a jag injected into a previously straight naive isobath (`mid-iso` line). Cause named by the corner traces: all three fits (11.65/11.67/11.58, coh=1.00) confidently pull ~0.8 m toward the 10 m surroundings — k-ring MLS smears the dredged bed; the clamp cannot cut it (fits inside ring range). This is the confetti mechanism observed at birth, per single point. Escalation (a) counter: geo 1 loss in a row. |

**Instrument-calibration finding (not a rule/estimator finding — record only, do not fix per §10
guardrails):** the FIRST literal `--pick next --z p1` run (no `--window` override) used the §8
default aperture (4×faceMeanEdge of the containing face = 1489 m — this is the very first/largest
candidate face on an otherwise-untouched sparse v2 chart) and covered n=141904 truth nodes, i.e.
nearly the entire ~1000×1000 m scene. At that scale ONE point's local effect is diluted into noise:
`rmse P1  0.6537 -> 0.6558 (-0.3%)` — a 2 mm aggregate move, unusable as a per-point signal. Re-run
with `--window 150` (comparable to this point's own `hLocal=117m`) isolates the local window
(n=3600) and produces the informative numbers logged above. The §8 default formula is not wrong on
average, but on the very first pick of a sparse chart it can degenerate toward whole-domain — worth
the author's attention when tuning §8's defaults later; not changed here.

## 10. Guardrails (anti-softening — binding; see memory of #110/#111)

**Action surface (the "hand" — what this task may touch):**
```
Allowed:
- src/validate/point_probe.{h,cpp}   (new)
- tools/point_lab.cpp                 (new)
- tools/plot_point_lab.py             (new)
- src/validate/lab_scene.{h,cpp}      (spots list only, commit 10)
- tests/point_probe_test.cpp, CMakeLists.txt (registration lines)
- this file (§9 log rows, progress header)

Forbidden (escalate instead of touching):
- src/interpolate/aniso_estimator.*  (the estimator under study — measuring it, not fixing it)
- src/interpolate/refine.*           (production insertion behavior; reading its API is fine)
- src/stage4.*, src/geomorph/**      (read-only dependencies)
- tools/isobath_gate.cpp, tools/verif_gate.cpp, tools/upscale_lab.cpp (existing промеры frozen)
- anything else not listed above
```
A change that "needs" a forbidden file is by definition an ESCALATE, not a workaround.

- The DoD keeps the intent's quantifier: **EVERY commit has its named промер**; the extraction
  commits' промер is **byte-identical** gate output — "roughly the same" is a FAIL.
- Do NOT change existing промеры (upscale_lab tables, isobath_gate stats, verif_gate lines) —
  regression-free is part of the definition of done.
- Do NOT fix the confetti, the estimator, the clamp, or the flat-silence branch "along the way" —
  this task builds the instrument only. Findings go to §9 and to the author.
- Do NOT weaken or reinterpret the escalation rules or the L1-first order.
- The tool NEVER prints a verdict — if you find yourself adding "IMPROVED/WORSE" output, stop.
- Determinism everywhere: no wall clock, no unseeded randomness, no hash-order iteration.
- Originals immutable: `movedSourceVertices` must be empty in every report; a single violation is
  a session-stopping bug.

## 11. Rollback-vs-fix recommendation (context for the executor; the ladder tests it)

Do NOT roll the geomorph field back a third time on sight: (1) the confetti originates in the read
path, while insertion is P1 and measured-good (#117); (2) the field is directionally right on
slopes (~49.5% median closure at tuned bandwidth) — a rollback discards a signal the microscope
can arbitrate per point; (3) the ladder makes the decision falsifiable: geo-z losing everywhere →
rollback becomes an evidenced decision; geo-z winning on slopes while harming flats/walls → the
fix is scoping, not deletion; N-iso converging to truth while G-iso stays confetti → what retires
is the raw field READ (displayed surface becomes the densified TIN), not the machinery.

## 12. Status report (2026-07-12, appended — reconciled against `git log` and `docs/JOURNEY.md`)

**Delivered.** All 11 commits landed (commit 10 partially — see below):

| Commit | SHA | What |
|---|---|---|
| 0 | `5ebf6b4` | task file |
| 1 | `53cd092` | `strictlyInsideFace` exported from `refine.h`; dup deleted from `upscale_lab.cpp` |
| 2 | `b1741cd` | `lab_scene.{h,cpp}` extracted from `isobath_gate.cpp` |
| 3 | `7cb3a45` | `iso_eye` pt.1 — `toSegments`/`IsoStats`/`isoStats` |
| 4 | `bb971dc` | `iso_eye` pt.2 — `sampledSubTin`/`faceLattice` + face-subset arg |
| 5–8 | `4e0cc07` | `point_probe` core (`ZRule`/`zByRule`/`insertProbe`/`pickNextProduction`/`pickAtWorld`/`probeContext`/`scoreWindow`) |
| 9 | `3db65ee` | `tools/point_lab.cpp` CLI skeleton, `--pick next --z p1\|geo\|hss` |
| — | `5270d5f` | L2 verdict row appended to §9 |
| — | `d8a13e9` | 4 defects fixed (see below) |
| 10 (partial) + 11 | `3d4f93d` | window-only stdout plot data + `tools/plot_point_lab.py`; first gate pair. `--spot`/`--group N` still **deferred** — commit 10 is not fully closed. (`--at` was later built under #123 — see correction below.) |
| docs | `61fdd48` | `docs/JOURNEY.md` cell-pilot write-up |

**Byte-identical extraction промеры held throughout** (commits 1–4); 347/347 tests green at every step.

**The cell-pilot finding (the headline result of this task, not just plumbing).** #122 was run as a
role-split pilot: the extraction commits (1–4) by the strong model, the microscope core + CLI
(5–9) by Sonnet from the spec alone, no repo context. It built, all tests green, all промеры
present — "done" by the classic bar. Adversarial acceptance (3 finder agents × Opus, each finding
independently verified) then caught **4 real defects that had passed all 347 tests**, fixed in
`d8a13e9`:
1. `truthAtNearest` dropped the truth-grid origin `x0/y0` in the world→index inverse — masked only
   because the test scene fixes `x0=0`; would corrupt `TRUTH=`/`err=` on any georeferenced crop.
2. `insertProbe` indexed `triangles[(size_t)-1]` on a rejected pick (`face<0`) — UB the deferred
   `--at` CLI path would have hit.
3. `hLocalMean` averaged the 0.0 no-correspondence sentinel (understating up to 3×) and was
   mislabeled as the estimator's bandwidth base, though the default path never uses it
   (`meanIncidentLen` is what's actually used) — now carries an explicit
   `hLocalFromEstimator=false` flag.
4. The window wrinkle score went silently blind on sliver-adjacent free edges — now counts
   `windowFreeEdges`/`measuredEdges` so `unverified:` names the gap.

Lesson recorded in JOURNEY (2026-07-11): green tests proved the tool ran, not that it was honest —
the instrument itself printed a self-misreporting number (finding 3), and it took the
agent-operable acceptance step (numbers + adversarial verify), not diff-reading, to catch it. 4/4
escapes passed the local gate, 0/4 passed acceptance.

**Ladder progress vs the §6 plan.** Only L1 and L2 were run and verdicted inside #122 itself
(§9 rows 1–2, both on point `(840.8,764.8)`, window 150 m):
- **L1 (control, `--z p1`): ACCEPT.** rmseP1 0.082→0.069 (+16%), N-iso held, invariants clean —
  locally reproduces #117 ("P1 densification does not hurt"). Gate: `gates/122_point_lab_p1.png`.
- **L2 (`--z geo`): REJECT.** Same pick — err −0.913 vs L1's −0.086 (10×), rmseP1 poisoned 8×
  (0.082→0.689), a straight naive isobath gains a 4.9° jag. Corner traces name the cause: all
  three MLS fits agree (coh=1.00) and confidently pull ~0.8 m toward the surrounding 10 m ring —
  the confetti mechanism caught at birth, on a single point. Gate: `gates/122_point_lab_geo.png`.
- **L3 (`--z hss`) and L4 (placement)** were **not run under #122.** Per the author's 2026-07-11
  steer "the eye exists so there are no forks" ([[iterate-hypotheses-no-forks]]), the WHY-does-geo-lose
  investigation continued as its own task, **#123**, using this microscope as its iteration
  instrument rather than staying inside #122's ladder rungs. #123's own arc (battery-driven, not
  hand-picked points; decluster MIXED; then a Case1 composite that beat naive on every synthetic
  stratum) is logged there and in `docs/JOURNEY.md` 2026-07-11/12 — **not duplicated here.** Per
  memory ([[case1-estimator-status]]), that synthetic win has since been found NOT to transfer to
  real charts; production is untouched either way.

**What's still open in #122 itself, if anyone picks it back up** (corrected 2026-07-17 — the
original note overstated: `--at WX WY` and `--z case1` WERE subsequently built under #123, see
`tools/point_lab.cpp` usage): commit 10's `--spot`/`--group N` modes (sequential greedy re-pick
over an evolving mesh) were never built.
The task's own two-row ladder (L1/L2) stands as the instrument's validation, not as a completed
rollback-vs-fix verdict — that verdict now lives in #123's later results.

## Backlog hygiene disposition (2026-12-09)

Closed in `completed/` under the agent-applied #168 triage delegated in DECISIONS 2026-12-09. Verdict: the microscope was delivered and validated (L1 accepted, L2 rejected); the never-built convenience flags are residual tooling ideas, not active work.
