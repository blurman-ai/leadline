# 142 — Channel recognizer from cross-profiles: rim-pair predicate, chart-only chaining, face-set промер

- Complexity: medium — one new lab CLI over existing sampling primitives (`buildLabScene`,
  `sampleDepth`, `floodFlatClass`, the #140 face-set sampler) plus one sanctioned code MOVE (no
  production behaviour change). The recognizer itself is three small mechanisms (profile predicate,
  seeding, greedy chaining), each fenced by its own промер and kill criterion.

**Status:** completed 2026-07-18 (DoD 1-6 met; DoD-4 target A==B not reached — recorded per its own
completion clause as a measured near-identity: 22/22 axis faces covered, 0 off-axis, 2-face
endpoint overshoot past yEnd → #139 lane; Fable verdict §6a) · **Start Date:** 2026-07-18 ·
**Author design:** 2026-07-18, verbatim intent: «находить точки русла по
нескольким профилям — где слева и справа от заглубления дно поднимается на примерно одинаковую
высоту, скорее всего до изобаты, но не обязательно; такой профиль даёт позицию и примерную
ориентацию направления канала; ориентацию можно уточнить по среднему направлению ограничивающих
рёбер изобат; после этого связать эти части канала в линию и пометить треугольники как канал —
жадным алгоритмом от доказанной области внутри данных изобат искать следующий характерный участок с
доказанным профилем» · **Owner:** Sonnet (mechanic; spec + acceptance Fable per
docs/RESEARCH_LOOP.md — Sonnet fills the tables, does NOT write verdicts) · **Blocked by:** nothing
(deliberately does NOT depend on #141) · **Blocks:** #139 resumption; #140's unanswered A==B промер.

## 1. Why (context in two paragraphs, no reading required)

#140 measured the recognition failure precisely: the per-face corridor operator labels 38/63 true
dredged-cut faces Channel when asked directly, but production `classifyAll` runs TWO independent
authorities for the same label — the #108 persistence network and the per-face operator — and its
demotion branch (`src/geomorph/feature_support.cpp:189-191`) silently discards every operator
Channel/Ridge the network did not confirm. On v2 the network does not fire through the cut, and its
own 13 false positives on a bank 58-375 m away become the census. The author's verdict: two
authorities contradicting each other is an ARCHITECTURE error — the fix is ONE recognizer whose
evidence is legible, not an arbitration layer.

This task builds that recognizer the author designed: detect channel CROSS-PROFILES (a deepening
whose two banks rise to roughly equal height), each giving a position and orientation; chain them
greedily inside the bounding isobaths into a centerline. Its acceptance промер is the SAME face-set
identity #140 was built for — and this path never calls `thalwegFromChart`, so #141 (parked CDT
bug) is not a dependency. Production wiring (replacing the classifyAll arbitration) is L2 and
starts only after Fable/author accept the lab numbers.

## 2. Glossary (self-contained; links are for code, not prerequisites)

- **v2 scene / product TIN / analytic centerline / face set of a polyline / промер** — identical
  to #140 §2 ([backlog/completed/140_channel_axis_face_set_gate.md](../completed/140_channel_axis_face_set_gate.md)); reread that section first.
- **transect** — a straight segment in world meters: center (wx, wy), unit direction (nx, ny),
  half-length H; sampled every 1 m by `sampleDepth(tin, dcel, quant.toGrid(...))`
  ([src/interpolate/sample.h](../../src/interpolate/sample.h)); nullopt (outside hull) prints as nan.
  Depth is positive DOWN: "bank rises" = depth decreases.
- **shoulder** — per transect arm (left/right of the deepest sample): the MINIMUM depth reached on
  that arm (the shallowest point the bank rises to). **spill depth** = max(shoulderL, shoulderR)
  (the deeper of the two rims — the level where the section "overflows" its lower bank).
- **profile predicate** — the author's criterion, computed two ways side by side (numbers only,
  Fable picks): (i) DIRECT: rimDelta = |shoulderL − shoulderR|, cutDepth = deepestDepth − spill
  depth, width = distance between the two crossings of the spill level around the deepest sample;
  (ii) HYDXS (cited: Garber et al. 2024 WRR, DOI:10.1029/2023WR035269 — see
  docs/refs/CHANNEL_CROSS_PROFILE_DIGEST.md): sweep trial level z from deepest up in 0.05 m steps,
  A(z) = Σ(z − depth_i)⁺·step over the contiguous wet span containing the deepest sample, W(z) =
  that span's width, D(z) = A/W; print argmax_z D and D at argmax. A transect COUNTS as a channel
  profile under thresholds (rimTol, minCut): both shoulders strictly inside the transect (not
  clipped by its ends or the hull), rimDelta ≤ rimTol, cutDepth ≥ minCut.
- **pit pocket** — a connected flat pocket classified channel-bottom by
  `floodFlatClass(tin, dcel)` == 1 ([src/geomorph/skeleton.h](../../src/geomorph/skeleton.h)) on
  the PRODUCT TIN (this is NOT the scaffold path — no `thalwegFromChart`, no #141 exposure).
- **bounding-edge direction at (w, R)** — over all constrained non-wall half-edges with midpoint
  within R meters of w: the length-weighted mean of their directions taken as AXIAL data (angles
  mod π — an isobath edge has no forward/backward; average via the doubled-angle vector
  (cos 2θ, sin 2θ), cited standard directional statistics for axial data — Mardia & Jupp 2000).

## 3. Deliverable

One new tool `tools/channel_profile_lab.cpp` (+ CMakeLists `# --- lab:` entry), NUMBERS ONLY (canon
#100), deterministic (same inputs → byte-identical stdout). Plus ONE sanctioned refactor: move
`faceSetOfWorldSamples` and `samplePolylinesAt1m` out of `tools/dredged_axis_gate.cpp` into a new
shared pair `src/validate/face_set.{h,cpp}` so both tools call one copy (archcheck-dup rule). This
move must not change behaviour: rerun `dredged_axis_gate v2` → stdout byte-identical to before the
move (this is DoD 5's own промер).

### Block P — predicate on oracle stations (is the profile signal even there?)

Stations along the KNOWN axis (oracle legal — this block промерs the predicate, not recognition):
y from 80 to yEnd step 20 m (yEnd = #140's fixture predicate, reuse its `findYEnd` shape), center =
(verifChannelAxisX(p, y), y), direction = axis normal, H = 4 × bedHalfWidth. Per station print:
`P y=<y> shoulderL=<m> shoulderR=<m> rimDelta=<m> cut=<m> width=<m> centerOff=<m> hydxsZ=<m> hydxsD=<m> clipped=<0|1>`
(centerOff = |detected deepening center − station center| along the transect; detected center =
midpoint of the spill-level crossing pair). Then a sweep table: rimTol ∈ {0.2, 0.5, 1.0} × minCut ∈
{0.5, 1.0, 2.0} → `P SWEEP rimTol=<> minCut=<> detected=<n>/<stations>`.

### Block C — chart-only recognition (seeding + greedy chaining). ORACLE FENCE

as in #140: this code path may not call `verifSeabed*`/`verifChannel*`/`categorizeV2Node`; the
fence is acceptance-checked FIRST by reading includes and call sites.

- Seeding: for each pit pocket (≥ 2 faces), seed center = area-weighted centroid of the pocket's
  faces; initial CHAIN direction = bounding-edge direction at (seed, R=50 m); profile direction =
  its normal. Print each seed: pocket id, face count, center, direction angle.
- Chaining: from a seed whose transect passes the predicate, advance stepM along the chain
  direction (both ways from the seed), re-center each step at the detected deepening center,
  re-test; direction update per knob `--orient prev|iso` (prev = keep previous step's direction;
  iso = bounding-edge direction at the new center, R=50 m) — print BOTH candidate angles each step
  regardless of knob. Stop after 2 consecutive predicate failures or a transect fully outside the
  hull. CLI knobs with defaults: `--step 25` (m), `--rimtol 0.5`, `--mincut 1.0`, `--orient prev`.
- Print per chain: `C chain=<i> seedPocket=<id> verts=<n> lenM=<m>`, then every accepted center as
  `C <i> <wx> <wy> <anglePrev> <angleIso>`.

### Block G′ — the face-set промер (the #140 criterion, re-pointed at the chain)

Set A: faces of the analytic centerline (#140's `sampleAnalyticAxis` + shared face-set sampler,
oracle side). Set B: union of face sets of all Block-C chains (same shared sampler — one function,
two callers). Print the same G line + MISS listings + y-histogram as #140 Block G, then the sweep:
rimTol × minCut × step ∈ {15, 25, 50} → one `G SWEEP ...` line each (27 cells).

## 3a. Predicate v2 — Fable redesign (2026-07-18, same session)

The §2/§3 v1 formalization ("shoulder = MINIMUM depth reached on that arm", both shoulders
"strictly inside the transect") was measured UNSATISFIABLE BY CONSTRUCTION on the v2 fixture
(session rows 4-6): a dredged trapezoid cut into a monotone shelf has NO natural levee, so the arm
minimum always lands at/near the transect edge with millimetre prominence → clipped=1 on all 33
stations while the rim-pair signal is plainly present in the same table (rimDelta 0.11-0.56 at
cut 5.8-6.05, y=260-300). The defect is the spec's (Fable-authored §2), not the author's design;
per §5(a) predicate redesign is Fable territory. v2, implemented in the same tool:

- **Rim level = HydXS argmax** (already cited; the sweep's stop = wet span reaching the transect
  end/hull, its argmax IS the spill level). **Per-arm rim = min depth in a BOUNDED 30 m window
  beyond each spill crossing** (`kBankWinM`); clipped = window leaves transect/hull. H = 5 ×
  bedHalfWidth = 200 m (the product TIN smears the crossings to ~145 m; 4× truncated the windows).
- **Orientation from the proven profile itself** (author's design verbatim: «такой профиль даёт
  позицию и примерную ориентацию»; the isobath edges only REFINE): deterministic 12-direction
  axial scan at seeds and (diagnostically) at stations; among passing directions take max cut.
  Iso refinement (`--orient iso` and the printed candidate) filters bounding edges to the
  profile's own rim depth window (spill+0.3, bed−0.3) — v1's unfiltered radius mean was hijacked
  by the coastline at the mouth (row 8: dirDeg=10 across a ~59° channel). The iso candidate is
  sign-aligned to the walk (axial θ vs θ+π).
- **Seeds = ALL pit pockets** (≥1 face; the ≥2 gate left only the mouth pocket and starved the
  recognizer of its mid-channel seed for no measured reason).
- **Sweep extended** with rimTol=2.0 (12 P-cells, 36 G′-cells; the original 9/27 are subsets): the
  fixture's channel crosses the shore-normal Dean gradient obliquely, so its TRUE rims differ by
  up to ~1.3-2 m where the axis is tilted — terrain, not noise.
- **Промер domain (G′)**: Set A is defined on y ∈ [coastY, yEnd] (#140), so the identity is also
  reported with B clipped to that domain (`G CLIP` line + sweep); the raw unclipped G line and the
  full chain printout remain, so the sub-coast faces the chain legitimately follows (the cut notch
  through the land strip, where analytic truth is still 12 m water) stay visible. Each sweep cell
  now also prints its own kill-(c) count (`killA=`) so no cell can win by wandering off-axis.

## 4. DoD (quantifier intact)

1. Tool builds in `build/debug`; two consecutive `channel_profile_lab v2` runs byte-identical.
2. Block P full station table + 9-cell sweep printed.
3. Block C seeds and chains printed with both orientation diagnostics.
4. **Target: some swept cell reaches A == B (|A\B| = |B\A| = 0).** If none does, the task is
   COMPLETE as a measured negative when the sweep + MISS listings + kill-criterion reports are
   delivered (a recorded negative is a step, not an exit); the verdict is Fable's.
5. Only files touched: the new tool, CMake entry, `src/validate/face_set.{h,cpp}`, and the
   mechanical extraction edits in `tools/dredged_axis_gate.cpp` — with the byte-identity rerun
   proving the move changed nothing. `classifyAll`/`feature_support.*`/`skeleton.*` UNTOUCHED
   (production wiring is L2, a separate approval).
6. Session table (§6) filled with invocations + numbers; verdict column left empty.

## 5. Kill criteria — STOP and report (do not hand-tune past these)

- (a) Block P: no sweep cell detects ≥ half the stations → the profile signal itself is in doubt
  on this TIN; report the full table and stop (predicate redesign is Fable/author territory).
- (b) Block C seeding: zero pit pockets, or no seed transect passes the predicate at any swept
  thresholds → report pocket census (`floodFlatClass` counts) and stop.
- (c) Chain geometry (промер side, oracle legal): any accepted center farther than bedHalfWidth
  (40 m) from the analytic centerline within y ∈ [70, yEnd] → report worst offsets and stop
  (#140 KILLA inherited).
- (d) Oracle leak in Block C's path → result invalid regardless of numbers.
- (e) The face-set sampler extraction changes `dredged_axis_gate v2` output by even one byte →
  revert the move, report, stop.

## 6. Session table (Sonnet fills rows; verdicts column stays empty for Fable)

| # | block | invocation | result | verdict (Fable) |
|---|---|---|---|---|
| 1 | build | `cmake --build build/debug` (full project, 55 targets) and `( cd build/debug && ctest --output-on-failure )` | clean build, no warnings from the new files; `leadline_tests` (72.3s) and `gallery_profile_parity` both pass, unaffected | ACCEPT |
| 2 | determinism | `channel_profile_lab v2` run twice, `diff` on stdout | byte-identical (DoD 1) | ACCEPT (re-verified after v2, row 20) |
| 3 | sanctioned move (kill criterion (e)) | extracted `faceSetOfWorldSamples`/`samplePolylinesAt1m` into `src/validate/face_set.{h,cpp}`; rebuilt the ORIGINAL (pre-move) `dredged_axis_gate.cpp` standalone against the same `libleadline_core.a` and diffed its `v2` stdout against the post-move binary's | byte-identical — the move changed nothing (DoD 5's own промер, task §3) | ACCEPT — independently re-diffed by Fable (row 14) |
| 4 | Block P table + 9-cell sweep | `channel_profile_lab v2` — 33 oracle stations y=80..720 step 20, rimTol×minCut ∈ {0.2,0.5,1.0}×{0.5,1.0,2.0} | `clipped=1` on ALL 33 stations; every one of the 9 sweep cells detects 0/33 | ACCEPT as measurement of the v1 predicate |
| 5 | Block-P root-cause probe (why clipped=1 everywhere) | scratchpad probe dumping the raw analytic + product-mesh depth along the y=280 station's transect at 5 m steps (s=-160..160) | analytic profile: 12.0 m flat bed for \|s\|≲35, sloping down through the trapezoid sides, then the "ambient" seaward-of-cut level is 5.28 m at s=-160 rising MONOTONICALLY to 5.35 at s=+160 — no interior local minimum anywhere in the ±160 m window; product-mesh depth mirrors the same shape (with added sparse-chart noise in the far field). The station's own axis-normal direction carries a small y-drift (ny≈0.02, from the channel's sinusoidal wobble), so the "ambient" level is not perfectly flat but creeps monotonically with y — with no genuine bank crest to turn the arm around, the running-minimum walk always reaches the transect's own edge | ACCEPT with one correction: "no interior local minimum" is slightly overstated — the mesh has interior minima of millimetre prominence on some arms (y=280 right arm at s≈144); the load-bearing fact is NO PROMINENT levee, so the whole-arm minimum is meaningless there |
| 6 | Block-P mechanism note | reread task §2 "shoulder" definition against the row-5 evidence | this dredged trapezoid channel has NO natural levee (unlike the fluvial channels HydXS/Garber 2024 was built for): the bank asymptotically approaches the ambient seabed rather than rising to a local crest before descending again, so a strict "shoulder = minimum depth reached on the arm" has no interior critical point to find on this fixture — the predicate is structurally unable to pass regardless of `rimTol`/`minCut`, at ANY station, by the geometry of a sloped-trapezoid-cut-into-a-monotonic-shelf, not from a coding defect (verified against the raw depth samples, row 5) | ACCEPT the mechanism, REJECT the implicit "signal in doubt" reading: rows 12-14 of the SAME station table show rimDelta 0.11-0.56 at cut 5.8-6.05 (y=260-300) and hydxsD>1.6 through y=600 — the author's rim-pair signal is present; what is unsatisfiable is the v1 FORMALIZATION (whole-arm minimum + strictly-inside), a spec defect owned by Fable (§2 was Fable-authored). Redesigned as §3a, same session |
| 7 | kill criterion (a) | `KILLP bestDetected=0/33 half=16.5` | fires — reported per task §5(a), not hand-tuned past | ACCEPT — correct stop; cleared by the v2 predicate (rows 15-17) |
| 8 | Block C census + seeding | `channel_profile_lab v2` — `floodFlatClass` on the PRODUCT v2 mesh, grouped into connected pit pockets | `pitFaces=5 pockets=2 pocketsGE2=1`; the one qualifying pocket seeds at (547.1, 76.3) — 6 m seaward of `coastY=70`, i.e. at the channel MOUTH; its own transect predicate fails (consistent with Block P's y=80 station, which shows `shoulderL=-7.00`, a LAND depth, at the same location) | ACCEPT the census; the seed failure had TWO stacked causes: the v1 predicate (row 6) AND the seed direction — the unfiltered R=50 edge mean returned dirDeg=10 (coastline-dominated) across a ~59° channel, sending the profile obliquely into land. Both fixed in §3a |
| 9 | kill criterion (b) | `KILLC_SEED pitFaces=5 pocketsGE2=1 seedsPassed=0` | fires — the only available seed sits where the coastline itself contaminates one arm of the profile, independently corroborated by Block P row 4/5's finding at the same y | ACCEPT — correct stop; cleared in v2 (row 18: seedsPassed=2/2) |
| 10 | Block G' + kill criterion (target, DoD 4) | `channel_profile_lab v2` full run + 27-cell (rimTol×minCut×step) sweep | `|A|=22 |B|=0` in every one of the 27 cells (no chain ever forms, per row 9) → `KILLG anyExactMatch=0`. Per DoD 4 this is a measured negative, not a failed run — the sweep + MISS/histogram + kill-criterion reports are all delivered | ACCEPT as v1 measurement; superseded by row 19 |
| 11 | kill criterion (c) | `KILLA violations=0` | vacuously 0 — no chain points exist to violate it (row 9) | ACCEPT (vacuous); non-vacuous in v2: killA printed per sweep cell, all 0 (row 19) |
| 12 | oracle fence (kill criterion (d)) | `grep -n "verifSeabed\|verifChannel\|categorizeV2Node" tools/channel_profile_lab.cpp`, checked against each call site's enclosing function | every hit lives in `findYEnd`/`sampleAnalyticAxis`/`runBlockP`/`printKillA` (all промер/oracle-station-side, legal per task §3); `pitPockets`, `pocketCentroid`, `boundingEdgeDirectionRad`, `evalProfile`, `walkChain`, `buildOneChain`, `runBlockC` are clean | ACCEPT — re-checked by Fable after the v2 rewrite: hits only in `findYEnd`/`sampleAnalyticAxis`/`collectStations`/`countKillA` (all промер side); the Block C path (incl. the new `directionScan`/`isoDirAt`, which read only TIN depths = chart data) stays clean |
| 13 | scope check (DoD 5) | `git diff --stat` / `git status --short` | full change = `tools/channel_profile_lab.cpp` (new) + CMakeLists (`src/validate/face_set.cpp` line + `channel_profile_lab` executable block) + `src/validate/face_set.{h,cpp}` (new) + the mechanical extraction in `tools/dredged_axis_gate.cpp`; `classifyAll`/`feature_support.*`/`skeleton.*` untouched | ACCEPT — still true after v2 (tool-file rewrite only) |
| 14 | Fable re-verify (rows 2, 3, 12) | fresh diff of the pre-move gate binary's stdout (scratchpad rebuild) vs current `dredged_axis_gate v2`; fence grep re-read against call sites | byte-identical; fence clean | independent confirmation with the prior artifacts, not a re-run of Sonnet's own diff |
| 15 | v2 predicate, Block P stations | `channel_profile_lab v2` (H=200, §3a) — same 33 stations, axis-normal direction | 26/33 stations now unclipped with real rim numbers (v1: 0/33); zeros remain at y=340/360 (the transect's HydXS argmax is captured by the pit flank — the known #139 under-deepened bridge region) and y≥600 (the axis-normal transect's own y-drift reaches the deeper escarpment side, so the deepest sample lands on the transect edge) | the v1 "clipped everywhere" is GONE with no change to the fixture — confirms row 6's re-attribution |
| 16 | v2 Block P direction scan | same run — 12 axial directions per station, best per station printed (`P SCAN`) | `bestScanDetected=32/33` (only y=700 has no unclipped direction); best axis-normal is 19/33 at rimTol=2.0 | **kill (a) CLEARED: the rim-pair signal exists at essentially every station when direction is taken from the profile.** The axis-normal deficit is terrain, not noise: the channel crosses the shore-normal Dean gradient obliquely, so its TRUE rims differ by ~1.3-2 m where the axis tilts — E-W profiles (dirDeg=0) dominate the scan winners exactly as Dean geometry predicts |
| 17 | v2 Block P sweep (12 cells) | same run | axis-normal detected: 1→19/33 growing with rimTol; scanDetected 22-32/33 in every cell with rimTol≥0.5 | consistent across cells, no anomalies |
| 18 | v2 Block C | same run (default knobs) and `--rimtol 2.0 --mincut 1.0 --step 50` | census unchanged (pitFaces=5, pockets=2); mouth seed scanPass=1 (profDir=0°, cut=9.93, rim=0.06 → chainDir=90°), pocket-1 seed scanPass=1 → `seedsPassed=2`, kill (b) cleared; at the win knobs: chain 0 = 14 verts / 790 m (y 76→776), chain 1 = 8 verts / 512 m | the mouth seed passes via the direction SCAN finding the E-W profile — the row-8 coastline-hijack failure mode is bypassed by design, not re-thresholded |
| 19 | v2 Block G' + 36-cell sweep (domain-clipped, per-cell killA) | same runs | default knobs: `G CLIP |A|=22 |B'|=4 |A\B'|=18 |B'\A|=0`; best cells `rimTol=2.0 step=50` (minCut 0.5/1.0): **|A\B'|=0, |B'\A|=2, killA=0** — full 22/22 axis coverage, zero off-axis centers; the 2 extra faces are 51 (451.1, 748.5) and 328 (498.7, 773.6), both BEYOND yEnd=738.6: the chain overshoots the analytic channel end by 1-2 steps because the sparse-contour TIN still interpolates a rim-pair deepening there (accepted cuts 1.9-2.5 on its own faces). `KILLG anyExactMatch=0` — the formal A==B target is NOT reached in any cell | near-identity, measured and attributed: the one remaining defect class is ENDPOINT precision at the channel's offshore fade, where #140 §5(c) already ruled that rim evidence ends and fairway-sounding chaining is #139-lane design. No quantifier weakening: DoD 4 recorded as target-not-reached |
| 20 | v2 determinism + build | two consecutive default runs diffed; `cmake --build build/debug` (full) | byte-identical; full build clean | ACCEPT |
| 21 | second-session independent re-verification (Fable, spec author) | after the commit, in the ORIGINAL #140 session: `dredged_axis_gate v2` diffed against that session's own PRE-MOVE stdout artifact (an artifact this task's session never had); fence re-grep with call-site read; `channel_profile_lab v2` rerun x2 + at the win knobs; ctest | gate stdout byte-identical to the pre-move artifact; fence hits confined to `findYEnd`/`sampleAnalyticAxis`/`collectStations`/`countKillA`; determinism holds; win-knob numbers reproduce exactly (`G CLIP 22/22, B'\A={51,328} both beyond yEnd=738.6` — both are #140-known ESCARPMENT faces, confirming the endpoint-overshoot attribution); 2/2 ctest | CONFIRMED — §6a stands; the v1 rim formalization defect is owned by the spec author (this reviewer) |

## 6a. Fable acceptance verdict (2026-07-18)

**Status: the author's cross-profile design is CONFIRMED WORKING on v2. The v1 negative is
re-attributed from «сигнала нет» to a Fable spec defect (unsatisfiable rim formalization + a
hijackable seed direction), both fixed in §3a the same session. A==B misses by exactly the
2-face endpoint overshoot past yEnd — #139-lane territory.**

1. Sonnet's mechanic work (rows 1-13) is sound and honest: correct stops at kill (a)/(b), no
   hand-tuning past them, fence and scope intact; the row-5 depth dump is exactly the промер that
   made the v1 defect attributable. One reading corrected (row 6): the negative indicted the v1
   FORMALIZATION, not the signal — the same table carried the disproof (rimDelta 0.11-0.56 at
   cut 5.8-6.05, y=260-300).
2. v2 (§3a) replaces the unsatisfiable rim definition with the already-cited HydXS argmax +
   bounded 30 m bank windows, and takes orientation from the proven profile (the author's own
   design, with the isobath edges demoted to their intended refinement role). Result: kill (a)
   cleared at 32/33 stations, kill (b) cleared 2/2 seeds, the chain covers all 22 axis faces with
   0 off-axis accepted centers and killA=0 in every one of the 36 sweep cells.
3. Remaining gap to the DoD-4 identity: 2 faces past the analytic channel end (y>738.6) where the
   product TIN itself still draws a deepening. Any chart-only endpoint rule inside this tool is a
   threshold game; the principled endpoint (maintained-depth evidence from fairway soundings) is
   the #139 depth-rule lane per #140 §2a/§5(c). Recommendation: resume #139 on this recognizer's
   axis; L2 (replacing the classifyAll arbitration in production) awaits the author's go per §1.
4. Property to carry to real charts (recorded in ALGO_WIKI): rim equality is slope-relative — an
   oblique channel's true rims legitimately differ across the ambient depth gradient (here up to
   ~2 m), so a fixed rimTol conflates terrain anisotropy with genuine asymmetry; a v3 predicate
   should compare rims against the local ambient trend, not each other raw.

## 7. Relations

- **#140** (wip) — supplies the промер machinery (face-set identity, MISS/histogram formats, the
  fence discipline) and the measured defect; its §6a row 11 is this task's WHY.
- **#139** (wip, paused) — resumes on a recognized axis (depth rules are its territory, not here).
- **#141** (new, parked) — NOT a dependency; nothing here touches scaffold CDT.
- **#108** — its network keeps Ridge/drainage roles; the Channel-authority question is L2, after
  this task's numbers.
- Literature: docs/refs/CHANNEL_CROSS_PROFILE_DIGEST.md; ALGO_WIKI "Cross-profile channel
  recognizer" (ADOPT verdict + adaptation notes).
