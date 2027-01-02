# TIMELOG

Append-only log of time and iterations per stage/task — body of the future article (BRIEF §0, §9).
Write honestly: both smooth spots and dead ends. Plain language (what we did, why, what came out).

Format of record:

```
## YYYY-MM-DD — <task/stage>
- Time: ~Nh
- Iterations: N
- What was done: ...
- Where we got stuck / what was unexpected: ...
- Main takeaway in plain words: ...
```

---

## 2026-12-03 — #153 canonical adaptive insertion scheduler (living candidates on the current TIN)
- Time: ~1 working day
- Iterations: design + metric recorded before coding → `LiveCdt` (split + Lawson flips, slot versions)
  probed in scratch against a full rebuild → scheduler + two ported sources → three metric revisions
  forced by real charts → 8 falsification tests → gates on GR4APP12 and the largest chart → docs
- What was done: replaced the batch insertion census with one loop that re-scores candidates on the mesh
  as it is now, invalidates what a flip or split rewrote, and regenerates only there. Recorded the rules
  (lifetime, group, water, journal) and the worked example first, then changed them where measurement
  said so, writing down why each time.
- Where we got stuck / what was unexpected: (1) the first metric (face size against a local target) gave
  zero candidates on `curvy` and buried ears on GR4APP12 — a size ratio cannot see the one defect the
  product shows, so the metric became "isobath-error area removed", with P1 faces at 0 (no height
  evidence); (2) "a P1 insertion changes nothing" turned out false in the corpus bench — the Lawson
  flips of 1024 coarse-only points move 937 of 3862 samples on a JP pair, up to 17.5 m — so the corpus
  carries a coarse-only control; (3) with
  the old 0.25 link factor the scheduler hammered 225 m slivers toward 8 m on a 31.7 m-link chart;
  (4) a DEPARE-coverage water rule turned out to duplicate the land rule exactly; (5) my first random
  test fixture chained constraints along the scalloped hull and the existing `delaunayConstrained`
  looped until the OOM killer stopped it at 23.8 GB, taking the user's other processes with it — every
  run now goes under a memory cap and a timeout, and the hazard is recorded for its own ticket;
  (6) `resolveWallNodeDepth` was quadratic in wall nodes (66 s on the largest chart) and was fixed on
  the way.
- Main takeaway in plain words: the scheduler is a correct, fast, deterministic insertion core, but it
  is only the road — nothing here improves depth by itself, and the default stays naive P1 until a
  height source proves itself on the corpus. Release 413/413, Debug ctest 2/2, lint green.

## 2026-12-03 — #152 greedy edge-split corpus measured negative
- Time: ~2.5h (after the extraction checkpoint)
- Iterations: local topology rewrite + budget ladder + 30 corpus runs (15 naive, 15 greedy)
- What was done: orientation-aware incremental topology updates made the extracted operator
  corpus-viable; all 15 Band 3/4 → Band 5 pairs were measured against fresh naive baselines; a
  budget-4096 probe checked whether the neutral result was just under-densification.
- Where we got stuck / what was unexpected: the mechanism does reduce edge-kink energy sharply, but
  Band-5 SOUNDG RMSE does not improve (geomean 1.0010, worst 1.0096). Budget 4096 leaves the GR4 RMSE
  unchanged, so the issue is the height source, not insertion density.
- Main takeaway in plain words: elastic smoothing is not a depth estimator. Naive P1 remains default;
  future insertion work must choose heights from chart morphology or channel evidence. Because the verdict was negative, the extracted live implementation and lab copy were removed again rather than left as another insertion path; `c562fbb` preserves them in history.

## 2026-12-03 — insertion zoo cleanup

DeepSeek read-only audit mapped the insertion architecture; first cleanup pass removed Powell-Sabin
and the orphaned strip residual-prior path, corrected the strip-default documentation contradiction,
made opt-in `--strip` use the measured-best shallow+DEPARE configuration, archived stale GLM handoff
packages outside the repo, and opened #152 for greedy edge-split productionization + corpus validation.
Verification in progress: clean release build, 405/405 unit tests before the final densify config edit,
real-fixture naive/strip smoke after it.

## 2026-06-19 — Project framework (before code)
- Time: —
- Iterations: —
- What was done: BRIEF.md + CLAUDE.md (style/architecture/process from archcheck), directory
  framework, backlog of 13 tasks (M1 analytics + M2 real data), ROADMAP/STATUS, skills
  (`/backlog-review`, `/status-review`, `/commit`), private repo `blurman-ai/leadline`.
- Where we got stuck: clarified data source — closed `docs/DATA_SOURCES.md` (EMODnet WCS,
  GEBCO, NOAA ENC S-57, AIS; all portals available from build-env) and fixture policy
  (`tests/fixtures/` commit, `data/` no).
- Main takeaway in plain words: no need to download data before the first picture — compute the first
  seabed by formula; plug in real public data right away the next step.

## 2026-06-19 — Stage 0 (foundation) — ready
- Time: <!-- TODO: fill in for author -->
- Iterations: 1 pass (no rollbacks)
- What was done: 001 doc skeletons; 002 CMake+Ninja+custom test harness; 003 integer grid
  (`kGridMax=2^29`) + Quantizer; 004 exact predicates orient2d/inCircle in `__int128` with
  exactness tests; 014 linters/checkers/CI modeled on archcheck.
- Where we got stuck / what was unexpected: toolchain turned out to be Astra g++ 8.3 (only `-std=c++2a`,
  partial C++20) — keep code in that subset. `ctest --test-dir` needs CMake ≥3.20,
  but the box has 3.18 — run from the build directory. Used our own test harness instead of Catch2
  (offline, zero dependency). Lowered grid bound to 2^29 for slack in the incircle determinant.
- Main takeaway in plain words: mathematically exact geometry (no "floating-point" arithmetic)
  is working and proven by tests where regular fractions get the sign wrong — this is the
  technical foundation the whole project stands on.
- Next: M1 — task 005 (analytical seabed) and on to the first picture.

## 2026-06-19 — M1: Stage 1 gate (analytics) — REACHED
- Time: <!-- TODO: fill in for author -->
- Iterations: 1 pass through tasks 005–010 (small fixes for linters: GridSpec instead of 6
  parameters, work around false null-deref cppcheck, extract dispatch helpers to NLOC≤30).
- What was done: analytical seabed (005); marching-squares contours (006); sparse soundings
  (007); DEPARE 10–20 + wall + chart serialization with round-trip (008); render tool and
  `stage1` command (009); gate image + invariants (010). Each task — separate green commit, pushed, CI green.
- Where we got stuck / what was unexpected: lizard thresholds (≤5 parameters, NLOC≤30) and false cppcheck
  positive forced us to clean up the structure — it improved the code instead of hindering it.
- Main takeaway in plain words: in one pass the agent built the full path from seabed formula to
  the first picture — you see channel, bank, slope, and wall under a deliberately sparse chart. This is the
  "before/truth" on which we'll then show morphology recovery.
- Next: M2 — same modules on real public data (EMODnet + NOAA ENC).

## 2026-06-19 — M2: real public data — REACHED
- Time: <!-- TODO: fill in for author -->
- Iterations: tasks 011–013; ingest dependencies installed via pip-wheel (rasterio/pyogrio/
  shapely) — system GDAL not needed. One mishap: selective `git add` (011) forgot test file →
  HEAD didn't compile for two commits, fixed with separate fix commit.
- What was done: real EMODnet tile (Norwegian Trough, 83–305 m) passed through THE SAME pipeline as
  synthetic (011, gate 013); real NOAA ENC S-57 objects (New York Harbor: contours,
  soundings, DEPARE, quays) read and rendered (012). Real data fixtures + C++
  round-trip tests committed.
- Where we got stuck / what was unexpected: S-57 bbox filter doesn't cut MultiPoint soundings →
  had to dig out the fixture by hand; adaptive vert_exag needed to highlight gentle trough relief.
- Main takeaway in plain words: the same code that drew synthetic seabed worked as-is
  on real European marine bathymetry and on the real New York Harbor chart —
  "source-agnostic" turned out to be real, not just words. This closes Stage 1 entirely.
- Next: Stage 2 — build triangulation (CDT) on exact predicates.

## 2026-06-20 — Stage 2: CDT + walls + DCEL — implemented (gate awaits author)
- Time: <!-- TODO: fill in for author -->
- Iterations: tasks 015–019, ~12 green commits. Before code — clean-room entry in DECISIONS
  (Anglada method). Several fixes for lizard (extract helpers: classifyIncident/walkStrip/
  rebuildCavity; ConstraintSegment instead of 6 parameters) and remove extra size_t casts (slop).
- What was done: extended basic Delaunay (Bowyer–Watson) to **constrained Delaunay** (015):
  constraint between existing vertices inserted by traversing a strip of intersected
  triangles + re-triangulating two pseudo-polygons by Delaunay criterion (Anglada, no
  global flip pass). Collinear vertex splits the constraint; intersecting
  constraints are **detected and rejected** (no snapping — no new points, CLAUDE.md §3).
  Chart→CDT-input adapter with vertex dedup and wall flag (016). Own half-edge **DCEL** with
  adjacency break at walls: `neighborFace` across wall = −1 (017). Command `cdt`, `.tin` v2 format
  (depth+constrained-edges), gate render: contours — blue mesh edges, walls — thick
  black break-edges (018). Invariants in CI (019): on real ENC — originals exact +
  constraint-preservation; on chart with wall — geometric "doesn't flow" (0 edges cross
  wall, exact predicates) + DCEL barrier. Plus determinism test.
- Where we got stuck / what was unexpected: fixture geometry is treacherous — square center lies on both
  diagonals (vertex-splitting triggered where unexpected), had to pick points carefully. First DCEL test failed:
  in tiny square the only interior edge IS the wall, no "normal passable" edge; took a square with center (4 spokes).
  Skeptic pass (CLAUDE.md): before calling gate passed, separately counted with exact integer test that
  **all** 1349 (analytics) and 97 (ENC) constrained-edges really exist in mesh and **zero**
  edges cross the wall — render draws real edges, not "on top of".
- Main takeaway in plain words: the map no longer lies "on top of" the mesh — isobaths and quays
  became its edges, and the mesh doesn't stitch across the wall. This is the foundation (TIN with embedded
  map) that Stage 3 will densify isobaths between contours on.
- Next: author reviews gate `gates/stage2_cdt_analytic.png`. Only then — Stage 3.

## 2026-06-20 — Stage 3: naive interpolation + TIN contouring — implemented (gate awaits author)
- Time: <!-- TODO: fill in for author -->
- Iterations: tasks 020–022, ~7 green commits. **Design — via multi-agent workflow**
  (3 independent approaches + judge-synthesis); then skeptic pass on the plan itself.
- What was done: P1-linear depth surface over CDT (`tin_field`), face-marching contouring
  over triangles (`contour_tin`) with tie-rule and determinism, honest wall-node depth
  (`resolveWallNodeDepth` — nearest non-wall neighbor, removes 0-spike), command `densify` +
  `.iso` format, gate triptych (before/after/truth + zoom). Invariants in CI: bracket-consistency
  (0 violations), determinism, originals-exact; "teeth" against spike — in `wall_depth_test`.
- Where we got stuck / what was unexpected: (1) **caught error in my own plan** — "teeth" of bracket test
  wouldn't work through 0-spike: 0-spike gives face (0,18,17), its range contains 12, structural
  bracket NOT violated; 0-spike is fidelity defect, not bracket defect. Moved "teeth" to
  wall_depth_test, marked bracket honestly as construction guarantee; full geographic
  bracket needs polygonization — deferred. (2) **Skeptic caught bug**: `densify` printed
  "wrote …" but file was NOT there — directory didn't exist, `ofstream` silently failed. Added
  stream check (throw + exit 3). (3) On full domain terraces too fine-grained — strengthened gate with second
  row with zoom and overlay naive(red)/truth(gray): angularity became obvious.
- Main takeaway in plain words: dense isobaths now drawn between sparse contours —
  and you see that "head-on" (linearly) they come out jagged, terraced, while truth is smooth.
  This is deliberately weak baseline: Stage 4 will beat it with geomorphology. And honestly: wall with one
  depth value doesn't capture two-sided jump — deferred.
- Next: author reviews gate `gates/stage3_naive_isobaths.png`. Only then — Stage 4.

## 2026-06-20 — Stage 4: geomorphometry built; HEADLINE number — honest negative result
- Time: <!-- TODO -->
- Iterations: design via multi-agent workflow (3 approaches + synthesis); then 6 green commits
  of infrastructure; then — re-evaluation after measurement.
- What was done (correctly, under tests): surface sampler (point-location + barycentric, exact
  predicates, originals-exact); per-face gradient/slope/aspect (Nentchev); structure tensor +
  closed 2×2 eigensolve → direction + coherence; anisotropic estimator (first steered-mean,
  then quadratic MLS); **per-region RMSE validator** (naive P1 vs geomorph vs held-out truth).
- MAIN FINDING (honestly, this IS the result of §7): **geomorph does NOT beat naive**. Neither steered-mean nor
  quadratic MLS; neither isotropic nor anisotropic. On analytics channel −38…−47%, on REAL EMODnet
  trough overall −23…−32% (everywhere WORSE than naive). Reason is fundamental: **P1 interpolation on
  Delaunay TIN is already nearly optimal** — it's interpolating (passes exactly through all nodes), exact on
  linear data, doesn't miss; approximating methods (kernel-mean, MLS) blur it and
  overestimate curvature from sparse data → error grows. This is exactly the "human-years frontier"
  that BRIEF §6/§8 marks.
- Where we got stuck / what was unexpected: first operator (steered-mean) gave −142% —
  skeptic measurement (validator) showed it right away; switch to quadratic MLS improved to −38%, but still worse.
  Checked on real EMODnet — also worse. Result is robust.
- What I did NOT do (on principle): didn't tune parameters for false win (stop flag 030),
  didn't ship gate "geomorph beats naive". Better honest negative result than beautiful lie.
- What this means for the product: thesis §0.5 ("chart-preserving continuous surface removes
  opaque DEPARE band") is alive — naive P1 already gives such a surface. Academic §7 ("geomorph
  performs on RMSE") with these operators on these fixtures is NOT confirmed — and this is honest result.
- Main takeaway in plain words: "improving" good linear interpolation between SPARSE, but
  carefully placed nodes — is genuinely hard; naive baseline turned out to be strong
  rival. Value of the geomorphology layer — in DESCRIBING morphology (slope/aspect/structure) and in
  UNCERTAINTY FIELD (confidence), not in accuracy improvement on this smooth data.
- Next (plan): don't ship false headline. Complete confidence field (§0.5 requires — show
  uncertainty) + honest gate: geomorphometry (channel/bank/slope by structure) + confidence +
  HONEST RMSE table (naive — strong baseline). Best interpolant (Clough-Tocher / natural-neighbor /
  regularized) — separate attempt to beat P1, deferred as true frontier.

---

## 2026-06-21 — Surface continuity: foundation, C0-fix and C1 review (055/057)

**Why.** Viewer showed, and self-test (057, commit b66a5e7) measured with numbers: geomorph surface
ruptures at original free edges — addend computed PER-FACE (k-ring seeded with three face corners;
neighbor's third corner different → different cloud → different fit → height step). Baseline: **929 "wrinkles"
on free edges, worst 2.93 m**; naive P1 — 0 (control). This is not cosmetic: upscaling, isobaths and
validation sit on top of discontinuous base function. Fundamental foundation defect.

**What I tried and with what number (honestly, for the article):**
- *Hypothesis A — continuous per-vertex STEER (direction/coherence only, neighbor set left
  per-face):* 929 → **882** (−5%). Almost zero. Conclusion: wrinkles grow NOT from direction, but from per-face
  neighbor set. **Rejected.**
- *Hypothesis B — per-vertex MLS correction, blended barycentrally* (own cloud from ONE vertex,
  own steer from `af.dirs[v]`, blend by barycentric q): 929 → **8**, worst 2.93 → **1.90 m**;
  "legitimate" discontinuities 520 → 53 ≈ walls only (contour edges now traced smoothly — correct:
  contour is not breakline). **Gave C0.** BUT this is C0, not C1 — slope on edge still jumps,
  free edges VISIBLE with faceted creases. Closed the hole, faceting remains.

**Finding about the test itself.** `surface_diag` measures only C0 (height JUMP at edge midpoint), not C1
(slope JUMP). So "8" ≠ "edges invisible". Need C1/dihedral metric — next step.

**C1-methods review (clean-room, sources verified — §9.8 dossier).** Normal-based tessellation naturally wanted
(Coons/normals): **PN triangles** (Vlachos 2001) and **Phong tessellation**
(Boubekeur & Alexa 2008) — both turned out to be **C0 only across edges** (per citations in papers themselves) and moreover
**move xy** (3D patches for silhouettes), against our heightfield with fixed grid and
inviolate constrained-edges. True C1 over z=f(x,y) given by **Clough-Tocher (reduced HCT)** —
chosen as C1 candidate; preserving wall/brink = don't stitch slopes across crease-edges; overshoot risk
treated with bracket-clamp + counter (PN paper itself honestly warns that C1 interpolants
"often generate extraneous creases"). Details and DOI — DECISIONS 2026-06-21, §9.8.

**Next (plan, agreed with author):** (0) complete C1/dihedral metric in self-test — smoothness ruler;
(1) implement Clough-Tocher as C1 candidate, run through metric, compare with C0-MLS and
P1; seek smoothest (no RMSE guard — geomorphology not yet complete). Commits per step.

## 2026-06-21 (evening) — Search for smoothest upscale: naive P1 not beaten (055/057/058)

Author's task: calmly retry upscaling methods preserving smoothness, find smoothest;
metric — self-test 057. First completed **C1 ruler**: dihedral angle between surfaces of two
faces at free edge (C0 metric measured only height step, not slope crease — and
"edges visible" is exactly slope crease).

Retried (free edges, mean dihedral angle, smaller=smoother):

| method | mean | worst | note |
|---|---|---|---|
| **naive P1** | **0.68°** | — | baseline, smoothest |
| MlsC0 (per-vertex MLS correction) | 2.71° | 23.5° | C0 |
| TangentBlend (Σλ(z+g·Δ)) | 5.24° | 40.5° | C0, gradient-consistent |
| Clough-Tocher (reduced HCT) | 3.42° | 23.5° | true C1 |

**Main conclusion (honestly):** no upscaling method makes the surface smoother than naive P1. Even
**true C1** (Clough-Tocher, implemented per Kosinka/Speleers/Farin, gates passed: linear
accuracy 1e-11, vertex interpolation exact) doesn't win — its advantage (zero slope crease
AT edge) is higher-order effect drowned in actual seabed curvature that finite-difference
metric catches equally for all; besides crude per-vertex gradients give CT slight overshoot
("extraneous creases" — PN paper Vlachos 2001 itself honestly warns of this).

This is third independent signal that **P1 on Delaunay TIN is nearly optimal** on this smooth,
carefully placed data: loses on RMSE (§7), doesn't win on smoothness (here).
Value of the layer — in DESCRIBING morphology and in honest confidence, not in "improving" P1. Metric and
methods (MlsC0/TangentBlend/CloughTocher) left switchable — metric ready if data
changes to sparse/noisy, where approximating C1 might start winning.

**Skeptic notes (what is NOT proven):** CT's true C1 — by construction (formulas), not shown numerically with finite step
(curvature dominates); better gradients (least-squares instead of area average) could remove CT overshoot —
not tried. Both — in log 055 as open.

## 2026-06-21 (late) — CORRECTION: upscale DOES smooth after all (author caught it)

Conclusion above ("no upscale smoother than naive P1") turned out to be **FALSE** — and it's an instructive story
about metrics, important for the article. Author reasonably objected: bare TIN is large facets with sharp
creases at edges, and upscaling (C1) smooths them exactly; "don't make it up."

He's right. Bug was in C1 ruler: it measured slope **by finite difference 25% into face**. For
flat naive gradient constant in face → probe clean, catches true facet crease. For
**curved** CT same probe catches also curvature (that's the smoothing) and writes it to "crease"
→ I **penalized CT exactly for benefit**. Comparison unfair.

Fixed two ways: (1) implemented **analytical gradient** of CT (`cloughTocherGradAt` — true
cubic gradient, no finite difference) and re-measured true crease at edge; (2) minimal demo —
10 m square, diagonal A-C=5 m, B-D=7 m, vertical normals (`tools/ct_square_demo`).

| crease at free edge | naive (facets) | Clough-Tocher |
|---|---|---|
| finite difference 25% in (curved) | 0.68° | 3.42° ← artifact |
| **analytical gradient (honest)** | **0.615°** | **0.246°** ← 2.5× smoother |

Demo picture leaves no doubt: original P1 — sharp V-crease along diagonal; Clough-Tocher —
smooth surface, crease removed. **Upscale smooths.**

What this changes in the big picture: on SMOOTHNESS (remove visible edges) C1-upscale wins over naive —
this IS the goal of §0.5/Stage-4 "continuous chart-preserving surface". On ACCURACY (RMSE vs truth)
question is separate and stays as was (§7: approximating operators didn't beat naive; CT not measured on RMSE,
guard dropped per author's request). Lesson for the article: **smoothness metric by finite difference biased toward
flat P1 — measure true crease by analytical gradient.**

## #106 Gallery viewer + cross-section by two clicks (2026-06-26)
Reconnaissance (probe path vs old ViewerData plan; classifyAll/featureSupported in tools) -> 3 questions for author ->
autonomous build. Extracted classifier to `src/geomorph/feature_support` (parity with old on zero faces),
`gallery-export` CLI (probe scene + supported/uncertain classifier + manifest + golden profile,
byte-by-byte determinism), `gallery.{html,js}` (picker + cross-section by 2 clicks, reuse probe renderer, viewer.js
untouched), `scripts/gallery.sh`. Tests: C++ export invariants + node parity JS↔C++ (both in ctest, green;
100% probes, maxErr ≤3.4 cm on 4 real maps). Visual gate — author's. 0 commits so far (awaiting command).
**Update (2026-06-27):** landed in commit f6310bc (bundled with #107). Gate stays the interactive gallery viewer.

## #103 Working without isobaths: from depth-areas, sounding-only support, cross-sections (2026-06-26/27)
<!-- TODO: time + iterations -->
Autonomous-night block (steering: "work on your own"). What shipped, by sub-part:
reconstruct isobaths from DEPARE depth-area ranges when DEPCNT is absent (#3); converter makes DEPCNT
optional; `depare_contours` gate tool fills CONTOUR blocks from DEPARE; sounding-only feature support by
sample density (Tobler/S-44) when there are no contours (#1); census reports an honest feature-support
breakdown — uncertain as a fraction of ALL faces, slivers in a separate bucket (#5b), fixing the
misleading "100% uncertain" on charts with few features; support predicate moved to `levels < 2` (one
level can't bracket); seabed cross-section tool along analysis transects (#6). Methods recorded in
DECISIONS (2026-06-26 entries) and JOURNEY ("autonomous night: 6 tasks"). Gates: `103_depare_*`,
`103_section_*`, `103_sndonly_support.png`.
**Correction (2026-06-27, fix dd41b3b):** channels now come from coherent connected components (PCA
elongation), not scattered per-face curvature — see DECISIONS 2026-06-27.

## #107 Coastline / quay wall to zero datum (2026-06-27)
<!-- TODO: time + iterations -->
Coastline/quay constrained edge now breaks the water surface to the zero datum (land at 0, quay height),
landed in commit f6310bc. Narrative in JOURNEY ("#107 Coastline/quay wall to zero datum"). Still wip —
visual gate (author's eyes on the viewer) pending.

## #110 Dedup — archcheck 19→0, closed (2026-06-27)
<!-- TODO: time + iterations; session log, hours not recorded -->
Continuation of #110 (A–D landed earlier the same day). Author nudge ("eliminate all of this") led to
re-attempting the 7 pairs first declared "intentional" (angle/dist helpers, `makeDirs`, CT/PS
micro-corner, sliver `len2`/`containingFace`, `hasBoundaryEdge`/`hasWallEdge`, `emitScalars`/`emitArray`)
— every one came out clean on attempt, build+ctest green, behavior identical (f6cd6e1). archcheck
`--duplication src`: **19 → 0** pairs. CI now runs archcheck `--diff` on push (9516c14) so new copy-paste
is caught without a manual re-run. Task moved to `backlog/completed/` (28b750b). RCA on the soft-spec
dynamic: JOURNEY ("#110 Dedup — agent under-delivered behind its own soft spec"), memory
`preserve-intent-when-authoring-tasks`.

## Clean-room: 7 stop-point citations approved (2026-06-27)
<!-- TODO: time + iterations; session log, hours not recorded -->
Found and adversarially verified public-source citations for the 7 outstanding `needs-citation`
stop-points (032/034/035/036/054/055/092) — PIANC Report n°121 (UKC margin), He et al. 2024 +
Mannarini et al. 2016 VISIR-I (depth-as-cost routing), Hugentobler 2004 + Petrie & Kennie 1987
(breaklines), among others. Author approved via chat (dad618f). 5 stop-flags lift; 032 and 036 stay
documented frontier heuristics (honestly not method-citable). Decision sheet:
`backlog/citation_decisions.md`.

## #086 Corner-smooth the synthetic test chart (2026-06-27)
<!-- TODO: time + iterations; session log, hours not recorded -->
Author flagged an acute angle on a synthetic isobath. Root cause: a marching-squares spike in the raw
contour (not DP, not stitching, zero degree>2 junctions). Fix landed as pointwise Chaikin
corner-smoothing baked into the synthetic chart synthesis (constructed points, snapped to grid,
predicates exact; bracket verified ≤18 mm off isobath) — d27f457 (feature) + ad8e709 (test, the
`smoothCorners=true` path). The spec had a real gap (no doc named the synthesis-vs-pipeline boundary);
fixed by stating it across CLAUDE.md/BRIEF.md/#086 (40ccdfc). Full RCA (an ambiguous author correction
flipped the agent to the wrong reading before a third nudge corrected it): JOURNEY ("#086 Sharp angles —
contradictory spec flipped the agent").

## Viewer raw-isobath layer + contour angle/level diagnostics (2026-06-27)
<!-- TODO: time + iterations; session log, hours not recorded -->
Added `map/contours-raw` viewer layer (un-generalized contours, shown under the thinned/corner-smoothed
ones) and `contour_density` diagnostics — `reportAngles`, `reportJunctions`, `reportLevelFit` — the
instrumentation that located the #086 acute-angle root cause and proved bracket safety numerically.
Tuned viewer-export generalization denom 6250→3125. Documented viewer launch/export/layers in
`docs/VIEWER.md` (fe0960b).

## Classifier noise: measured, gate surface fixed, flooding plan authored (2026-07-02)
<!-- TODO: time + iterations; session log, hours not recorded -->
Author complaints: 1–2-face "channels", adjacent "banks" that are one ridge, garbage faces between bank
and channel. Extended `label_components_dump` with `--chart` + raw-vs-coherent / sandwich / demotion
counters (kept diagnostics, not scratch) and measured 4 inputs (synthetic, fixture, US5NY1CM, US4AK3DA):
raw-vs-coherent mismatch 8.2–10.0% everywhere; coherence demotes 87–92% of raw Channel/Ridge; Bank
singletons 53–55%, Pit singletons 85% (NY1CM); sandwich Bank←Slope 447 / Channel←Slope 150 (NY1CM);
determinism byte-identical (n=2, md5). Key find: `/view` emitted a RAW per-face `classifyFace` path
(Bank+Channel only, no coherence/support) while the gallery used production `classifyAll` — the visual
gate was showing a retired classifier. Fixed: single shared `src/export/classifier_scene.{h,cpp}` emit
for viewer+gallery, exact parity verified (Channel 72, Bank 39 = `classifyAll` counts), 299 tests green,
archcheck 0. `contour_density` chart mode now runs angle/junction reports (were never invoked there);
levelfit prints an explicit synthetic-only skip. Literature survey (verified citations): flooding ≡ merge
tree of sublevel sets + persistence (Carr–Snoeyink–Axen 2003; Edelsbrunner–Letscher–Zomorodian 2002),
TIN-native, integer-exact sweep; Morse–Smale (#108) is the superset target. Authored plan #113
(flooding/persistence classifier, machine-anchored DoD) + diagnostics tasks #114 (why-overlay, unify the
two elongation formulas), #115 (vertex provenance before insertion — extrema-soundings would fabricate
pits/banks on Steiner points), #116 (surface contour diagnostics; retire dead `writeViewerJs` path),
#112 (test scratch hygiene). STATUS/ROADMAP/JOURNEY/backlog synced (094 closed, 110/051 → completed).

## #123 Geo-vs-P1 on verified slopes: battery, mechanism, decluster attempt (2026-07-11)

One evening session, ~2.5 h wall. Iterations: 1 battery design (22 stratified points, analytic
verifier — after 3 hand-placement blunders earlier the same day), 2 junior-cell battery rounds
(22 + 44 runs, self-checked; ~97k Sonnet tokens), 1 estimator knob (declusterStencil + h= trace
column, ~45 lines, default OFF, tests green), 1 gate pair. Outcome: mechanism named in numbers
(window follows dominant trend; coherence gate blind by construction — 1.00 where fit is worst);
fix attempt verdict MIXED by worst-case rule (C8 crest-dive −0.75), NOT adopted; routing
conclusion recorded in ALGO_WIKI. Fable tokens spent mostly on reading traces + writing verdicts;
all mechanical running delegated.

## #123 continued — Case1 composite WIN (HSS + shoal-anchor), 2026-07-12

Author steer mid-task: the eye exists so I iterate to a WIN myself, never hand back a fork; negative
fixation is not an outcome. Did so. ~2 h: read round-2 traces for the WHY, two wrong gate
hypotheses killed fast by the LL_CASE1_DBG probe (open-peninsula/grid-degenerate orient2d; no deep
moat), then the shoal-anchor gate (cartographic sounding in k-ring shallower than the HSS prior ->
naive). Round-3 battery run by me directly (22×3 = 66 runs, ~1 s each): case1 mean|err| 0.320 vs
naive 0.498, every stratum <= naive, worst-case non-wall -74%. +1 invariant test (regime routing),
348/348 green. Deltas: ~90 lines in point_probe.{h,cpp} (case1Route, shoalAnchorProbe,
chartIntervalBracket), ZRule::Case1 + --z case1 + h= column in the CLI. Production untouched
(stage4 out of scope); real-chart CV is the next gate.

## #123 continued — full-field eye, channel tail found & fixed (2026-07-12)

Author: augment the eyes if you doubt the result. Did. ~1.5 h: built case1_field + fieldAudit
(full-field per-bucket audit with worst-regression + worst-node coords), which exposed a +2.27 m
(12 m absolute) channel tail the 22-point battery hid. Two fix hypotheses killed fast by the eye;
faceSpan gave the discriminator; faceEscapesStrip gate fixed it (worstRegr 2.27→0.85, battery win
intact, −15% whole-field). +bridge assertion in the regime test, 348 green, format/lizard clean.
New keepable instrument: `./build/debug/case1_field v2 [stride]`.

## #125/#131 — per-cell worst-vs-naive probe, then a scoreboard (2026-07-13/17)

The whole-field mean said "naive wins"; that was the wrong question. #125 partitioned v2 into cells and
asked, in each, the one thing the mean cannot: at the node where naive is *worst*, does geomorph beat it?
It does — geo(mls) at the per-region worst node wins 23/25. #131 turned that into a standing scoreboard
(`geo_scoreboard`): per-category fidelity + smoothness, ct-gate ceiling measured at −1.25%. Together they
reformulated the headline (BRIEF §7) instead of "fixing" a surface that was never systematically broken —
which retroactively closed the #063 SPIKE. New keepable instruments: `worst_cell`, `geo_scoreboard`.
<!-- TODO: hours (parallel-session work, not fully self-timed) -->

## #129 → #133 — "crossing constraints" were ours; then a one-to-one S-57 ingest (2026-07-17/18)

`case1_cv` died on US409860 with "crossing constraints unsupported (v1)". That message had been read for
months as a limitation. It was a bug report against ourselves: on a published S-57 chart features do not
cross, so any crossing the CDT saw was manufactured between the file and the triangulator. Proven in exact
rational arithmetic against the raw .000 — our `round()` onto a decimetre grid, *coarser than the source's
own quantum*, flipped vertices across features they only touch. #129 moved to a centimetre grid (stopgap,
0/602 crossings) and made the guard *name* what crossed (`crossing_audit`, ingest-only, sweeps the corpus
in 30 s). But cm still merged 31 charted vertices corpus-wide — a simplification of the source the project
forbids. #133 replaced it with what the author asked from the start: carry the S-57's own integer
coordinates (COMF=1e-7°), shift to zero, exact-integer-rescale by rx/ry≈cos(lat0) to near-isotropy. Integer
multiply is injective and order-preserving, so the transfer is one-to-one — **collapsed=0 on all 602
cells**, and the ingest now measures that count itself and refuses to write a chart that violates it. The
chart format grew a second scale (`META scaleX scaleY`), readChart kept backward-compatible. US409860, dead
for months, now builds a 45 205-vertex mesh with origBad=0. A re-baseline of #123/#125/#127 barely moved —
a one-to-one transfer is the same seabed, which is the strongest confirmation the fix preserved it. Bug
worth keeping: my rescale ints were named `a,b`, and the contour loop's `for a,b in zip(...)` rebound them
to point tuples → tuple-repetition of millions, a 60 s hang on a 28 KB cell, caught by the промер, not by
reasoning. ~1 working day (self-timed). Commits 1c85634, 9b548b9, 4a97600.

## #135 — Quantizer per-axis, and a gate that makes an axis bug loud (2026-07-17/18)

A lon/lat grid (coming with #133) is anisotropic, so "grid units per metre" is two numbers, not one. The
danger was not the plumbing but that with a single scale an axis confusion is *untestable* — swapping x for
y changes nothing when scaleX==scaleY. So the deliverable was the gate first: an anisotropic fixture whose
naive dihedral is checked against an independent per-axis reference, and proven to FAIL when the axes are
deliberately swapped — the only thing that can see the bug. Then the 29 metre↔grid sites were converted one
at a time (product gradients per-axis and byte-verified; diagnostics scaleX-with-comment, #137 for the
rigorous version); finally `Quantizer::scale()` was deleted, and the compiler's build failure *was* the
completeness report — it caught four stragglers in tests a grep had missed. Behaviour byte-identical
throughout (synthetic charts are isotropic). ~1 working day (self-timed). Commits 113c11c, 6d568e0.
| 2026-12-03 | #152 greedy extraction checkpoint: production module + tests + crossband variant; full tests green; real smoke correct but full-rebuild bookkeeping not corpus-viable | 1.5h |
| 2026-12-03 | #152 corpus completion: incremental topology validated, 15/15 naive+greedy cells measured; geomean 1.0010, worst 1.0096, invariants clean; measured negative recorded | ~2.5h |
| 2026-12-03 | #153 canonical insertion scheduler: LiveCdt + scheduler + 2 sources, 3 measured metric revisions, 8 falsification tests, GR4APP12/AU439145 gates, resolveWallNodeDepth fix; Release 413/413, Debug 2/2, lint green | ~1 day |
| 2026-12-04 | #153 idle corpus: 15 pairs x 9 variants, scheduler vs naive/strip; geomean sched 0.9945 vs naive, 0.9969 vs coarseonly (flip control 0.9976), strip 1.0038 NOT MET, guardoff/strip 0.9872; nothing promoted | ~0.5h |
| 2026-12-04 | #154 shape-quality promotion gate: hold-out shape axis for every variant (`StripDensify::Scheduler`, `widestHoldoutLevel`), isobath eye + flat census + matched guard strata in `crossband_bench`, `--records` join, corpus 15 pairs x 6 variants (90 cells, 0 failed); sched shape geomean 0.9932 vs flip control 0.9927 (1.0006) — the canonical default does not measurably buy shape; report in `glm/shape_gate/` | ~3h |
| 2026-12-08 | #141 CDT strip-walk divergence: hull-rim super-triangle root cause measured, lazy exact rescue ladder + bounded strip diagnostics + 256-bit incircle fallback, regression fixture, dredged Blocks S/G unblocked, verif/viewer byte-identical | ~3h |
| 2026-12-08 | #141 master tail: merged the #193-era updated DoD, reconstructed the #153 scalloped-hull chain regression, replaced collinear split recursion with a bounded explicit frontier, re-ran byte-identity evidence | ~1h |
| 2026-12-09 | #191 continuation: measured zero-source blind-ring failure, added evidence-driven closed-pocket topology bootstrap, canonical blind gate 36.6%, exact GR3 headline/profile rerun after #193; GR3 broad depression still open | ~3h |
| 2026-12-09 | #191 causal separation: source-visible allocation probe, budget/topology/height controls, Dean strip evidence wired into canonical topology, exact GR3 recovery 1.8%→48.0%; not corpus evidence | ~4h |
| 2026-12-09 | #191 frozen crossband corpus: 17 pairs x 6 variants, 102/102 cells 0 failed; canonical sole MET on holdout file (shape 0.9594, ci upper 0.9927, guard worst 1.0002); causal controls separate resolution/raw-heights/tension-solve/allocation effects; mixed-positive, not promotion | ~3h |
| 2026-12-09 | #191 post-#192 typed-wall validation: typed reconversion of GR3CFQQK/GR5QQK01 (366 COASTLINE 0, zero SLCONS; truth 140 COASTLINE + 5 QUAY 3), exact GR3 controls byte-identical on typed inputs, blind-pit byte-identical, Debug ctest 2/2 | ~1h |
| 2026-12-09 | #134 metric measurement: PROJ/Karney audit tool, contour-bbox recovery bug caught and fixed, 24/24 available real ENC cells measured; current worst 3.688 km, axis derivatives still 3.455 km, local TM mm on small cells but 7.494 m worst; Debug ctest 2/2 | ~3h |
| 2026-12-09 | #194 CATSLC 4 linear-pier filter: shared ingest decision in both S-57 converters, explicit ignored-row/line accounting, ctest unit guard; AU439145 typed conversion keeps 8 non-linear/CATSLC 6 quay walls, crossing_audit 27→0; Debug ctest 3/3, lint green | ~0.5h |
| 2026-12-13 | #195 contour-hinge study (idle run, interrupted; finished in session): P1-kink hinge rule behind a flag with 4 tests, hinge / iso-line / scheduler diagnostics in the bench, 208 capped runs; dense solve unconverged at the 250-iteration cap, "zone B 106 → 66 m" withdrawn; tensionScale 10 worth 1–2 %, dense nodes about 10 % at 2–8× the cost, neither promoted; typed AU439145 chart is stale → #196; Debug ctest 3/3 | 24 h of runs; agent time not self-timed |

| 2026-12-14 | #200 local relaxation in the insertion loop: `LiveCdt` vertex incidence + pinned-write guard, `LocalRelaxer` (metre-based ball, inverse-distance Laplacian sweeps, bracket clamp), scheduler/`buildCanonicalEntry` wiring that skips the global solve, 3 schema flags, 9 tests; JP44MONC 4093–4097 reference sample 1181.26 m in both modes (242/12963 samples move, median 7.4 m), GR4APP12 9.16→8.31 s, AU439145 62.24→49.06 s, invariants 0/0, Debug ctest 3/3 | ~6h |
| 2026-12-14 | #201 inverse reachability on two frozen sites (with answer): wired `#199` `IsoBreakField`/`IsoStrip` into `tools/iso_quality.cpp` plot mode, ran strong-inference sweeps (`LEDGER.md`, 63 runs + 4 1D sections, gallery `gates/201/` + `tools/plot_inverse201_gallery.py`), blind critic pass (`narrowed`, 6 narrowings applied); GR4APP12 100 m REACHED (`t_base` PASS 514 m, `t_hinge_an3` PASS 356 m), JP44MONC 10 m PARTIALLY REACHED (fake islands at `ts>=10`, ~600 m pinned-sounding shelf floor), `#200 local-relax` fails both sites (15–41 m shallow shift); filed `#203`–`#205`; `scripts/check.sh` green | ~1.5h |

## 2026-12-12 session continuation

- #195 implementation probe: added default-off monotone strip-warp machinery and evidence bit; measured GR4/JP44/US3 same-binary controls. Found canonical warm start erases scheduler free-node heights, added diagnostic soft-target hook to test height survival. Result: census improvements but JP44 and GR4 hidden-rung regress; current allocation/integration fails shape gate. Lint clean; Debug ctest 3/3 green.

## 2026-12-16 — #221 synthetic classifier diagnosis

- Time: 152 s for the first DeepSeek test, 79 s for the channel diagnosis and a 98 s cap for follow-up experiments. Build and replay time measured separately.
- Iterations: replayed the centroid artifact, tested P1 point depths, injected the known channel mask as a diagnostic, and replayed five chart-only alternatives.
- Result: fixed the lab exporter and checked the failure at an exact sample. The alternative channel scores traded off the two channel scenes.

- Basin follow-up: 96 s DeepSeek replay, independent stage and iteration checks, eight-scene feature probe, decimated coverage controls and two lab fixes. The feature probe failed negative controls. The unknown-depth regression failed on the old bench and passed on the rebuilt bench.

- Nested-bank follow-up: 85 s DeepSeek probe, closed-ring checks on the full and decimated fixtures, three offset-level charts and two isolated interventions. Found a broad-depth context artefact around pits and a normalization dependency. The open slope control remains unresolved.

## 2026-12-18 — #226 session 1 (multi-role landform classifier)

- Time: ≈1 h 50 min orchestrator wall clock; executor series 3 × swe-2-flash-high (rA 2158 s, rB 1743 s, rC 1204 s; budget 4500 s each), plus a 13 s sandbox smoke run.
- Iterations: battery self-test on truth (2 sigma variants × grid/TIN), one reverted battery variant (in-channel context ring), sandbox leak demonstration and fix, closed fresh-instance generation, 4 harness scorings, 1 blind run on 3 unseen charts.
- Result: battery v1.2 (detrend unit error), closed recall scorer, whitelist sandbox, classifier v11 (rA) adopted under a pre-written rule; open defects in STATUS.md.

## 2026-12-18 — #223 exact-level sounding spikes on JP44

- Time: about 1.5 h including Release/Debug builds and runs.
- Iterations: reproduced the frozen #216 run; a per-component tie rule changed nothing (each component touched deeper water); a per-vertex rule removed the tongues; checked product x-ray on three charts, GR4APP12 hidden 30 m and Debug tests.
- Result: `unexc50` 4 → 1 on JP44 hidden 10 m; #151 0/0 everywhere; the remaining 76.5° corner moved to #228.


## 2026-12-18 — #231 step 1, source isobaths as curves

- Time: about 1 h including the tool and the corpus run (the run itself takes seconds).
- Iterations: a one-window Python probe, then `tools/isobath_curve_probe` over 24 corpus charts; added the location of the worst curve turn after the first run.
- Result: the curve is closer to the dropped vertices on every chart (mean ratio 0.60 at k = 2), vertex corners above 50 deg fall 6444 -> 61, 37 of about 660 000 spans need a straight fallback.

## 2026-12-18 — #231 visual review branch and the experimental flag

- Time: about 2.5 h including review renders, the flag, tests and five product runs.
- Iterations: renders on `exp/231-curved-isobaths`; flag first with one point per 10 degrees of turn, then the author's density guard, then adaptive flattening to a chordal tolerance (author's question about an economical scheme); `chart_reader.h` fan-in reached 51 with the probe tool and was baselined.
- Result: `--curved-source-isobaths` in master, off by default; +1.5 to +26 % vertices on the source isobaths; #151 0/0 on five charts; US3EC08M unexcused breaks up, recorded as open.

## 2026-12-18 — #231 US3EC08M break rise traced

- Time: about 1 h.
- Iterations: excuse-loss guess (wrong: field comes from the original chart); site renders; new-CDT-edge test (8 % vs 9 %, no); chord control on four charts (yes: vertex count, not curve shape).
- Result: DECISIONS #231 entry corrected; #228 gets the noise floor of collinear constraint vertices.


## 2026-12-19 — #231 measurement instruments

- Time: about 5 h, batteries included.
- Iterations:
  - smoothness lab and paired-cell statistics;
  - chord control;
  - bench ignored the flag (fixed);
  - saturated budget;
  - the scheduler scale followed the curved links, against the author's instruction from the flag's introduction (fixed: frozen source spacing);
  - author: one median per chart is wrong, so a local source-TIN spacing was added (`--sched-local-scale`, opt-in).
- Mistake recorded: "curve ≈ off" was first read as a verdict on the idea.
- Result: no verdict until #228 and the relaxer are right.

## 2026-12-19 — #228 placement laws Experiment 1

- Time: about 3 h including opt-in laws 1–5, temporary angle census, and equal-budget runs on GR4APP12 x-ray,
  GR4APP12 hidden 100 m and JP44 hidden 10 m.
- Iterations: pure shape laws (isotropic, anisotropic, cavity overlap) lost hidden-isobath sites; diagnosed the
  broken stage as replaced height ranking; added diagnostic hybrids keeping #161/#204 ranking (law 5 recovers
  GR4 hidden `unexc50=2`, x-ray unchanged); JP44 plateau corners remain and go to #232.
- Result: opt-in `--sched-placement-law` modes 1–5 in worktree/master candidate, default frozen, full tables in
  `backlog/glm/228/LEDGER.md`; no promotion.

## 2026-12-19 — #228 order-QP controls and post-loop height stabilization

- Time: about 2.5 h including order controls, global QP implementation, tests and full re-measurement.
- Iterations: final-mesh rebuild with forward/reverse/repeated local QP sweeps and global tension controls;
  global tension QP arm; exposed free-depth sign dependence through `edgeBlendsThrough` and replaced it
  with base-TIN P1 barrier signs; verified zero initial-state dependence; ran hidden and x-ray arms.
- Result: opt-in `--sched-post-loop-height` in worktree, default off, modes 0–9 unchanged; placement law 9
  remains mixed after height history is removed (GR4 h100 loss intrinsic, JP44/GR4 h30 parity), full tables
  in `backlog/glm/228/ORDER_QP.md`; no promotion.

## 2026-12-19 — #228 strip-interior subset diagnosis and near-source placement (mode 11)

- Time: about 3 h including final-vertex subset lab on three hidden sites, mode-11 implementation and tests,
  probe/raw-iso comparisons, and full hidden/x-ray re-measurement.
- Iterations: chart-derived moved-point scan; 12 centroid-restoration subsets of the mode-9 final vertex set on
  GR4 h100 and compact subsets on GR4 h30/JP44 h10 with geometry-only and post-loop QP controls; tested link/sounding
  and quarter-strip near-source rules; kept link+sounding mode 11; added synthetic near/mid-strip test, determinism/
  bracket/#151 loop coverage and x-ray/hidden probes.
- Result: opt-in `--sched-placement-law 11` in worktree, default mode 0 and post-loop flag unchanged; removes most
  of the intrinsic GR4 h100 mode-9 loss (BR 95.311→93.538 vs 93.368) with parity/slight plus on GR4 h30/JP44 and
  x-ray deltas inside the #231 floor; no promotion. Details in `backlog/glm/228/STRIP_PLACEMENT.md`.

## 2026-12-19 — #232 forced insertion iteration at exact-level plateau corners (mode 12)

- Time: about 3 h including geometry diagnosis, position sweeps, scheduler poll arm, tests and re-measurement.
- Iterations: exact mode-10 corner geometry at check/W9 and the residual 47.95 crop crossing; fixed-fraction
  trigger replaced by live local exact-level turn >50° with chart-TIN neighbour guard; placement changed to
  chart-scale `h_base` on the above-side plateau-face angle bisector through a mesh-global poll source;
  positive/negative tests, GR4 hidden/x-ray and JP44 hidden re-measurements; merged as mode 12 next to the
  existing mode-11 near-source placement arm.
- Result: opt-in `--sched-placement-law 12` in worktree, modes 0–11 byte-identical, JP44 hidden check true
  turn 47.73°, W9 39.78°, crop maxTurn10 42.05°, unexc50 0, loops 0, `recon_br` 144.221/519.584; full report
  in `backlog/glm/228/FORCED_232_ITER.md`; no default promotion.

## 2026-12-19 — #228/#232 research consolidation, blind hold-out and #232 separating tests

- Time: consolidation of the #228 placement-law/forced-plateau experiments and #232 separating tests.
- Iterations: mode 11 near-source, mode 12 forced plateau, mode 13 combined, order-independent post-loop QP,
  blind #167 hold-out gate, wrinkle lab separating tests (DDT flips/ODT/forced/slope/order/stress), docs/status
  consolidation. No product default or registered surface changed.
- Result: mode 12 narrow opt-in plateau fix (JP44 true check corner 74.68°→47.73°, CLI PASS) with no holdout
  aggregate win over mode 0; #232 separating verdict B primary (DDT flips reduce x-ray wrinkles at equal
  vertex count), A localized forced vertex, C/D not causal; next DDT-first + localized forced correction loop.

## 2026-12-19 — #229 base C1 Clough–Tocher crop/full/x-ray quality diagnosis and opt-in fixes

- Time: ~4 h including real-site probes, variant measurements, tests and documentation.
- Iterations: exact-level opposite-edge root diagnosis on JP44 face 33256; micro-patch crossing pairing and
  transverse-root sorting on GR3/GR4 product x-rays; constrained unequal-depth sector bridging; exact
  edge-bound projection plus targeted per-corner range contraction (mode 1); controlled split/subdivision
  probes; Release/Debug tests and lint.
- Result: opt-in `--c1-exact-opposite-cubic --c1-micro-pair-fix --c1-bridge-constrained` and
  `--c1-variant 1`; defaults/P1/C1 mode 0 unchanged. fix0 raises product x-ray unexcused vs P1 on JP44
  (1477→1216) and GR3 (10817→9829), brings GR4 to 9513 (+15 vs P1, inside #231 floor), removes GR3 x-ray
  `dangling_interior_ends=14` to 0/0, improves JP44 hidden crop mean/max and recon_br; GR4 h30 crop max and
  recon_br residual traced to forced zero gradients at bent exact source-contour vertices. Report:
  `backlog/glm/228/C1_BASE_QUALITY.md`.

## 2026-12-19 — #226 session 2: channel classifier v12 (rA14), fairway/DRGARE study and research-loop update

- Time: ~7 h orchestrator + child roles (bb child threads).
- Iterations: F17 channel series rA5–rA14 (rA7 first rule pass rejected by critic; rA8–rA13 repairs and rejections;
  rA14 adopted after rule PASS + manual inspection + adjudicated critic + reserve); 5 critic reports (rA7b, rA8,
  rA9, rB6, rA14); separate fairway/DRGARE chart study; one final blind reserve run.
- What was done: section repair + continuity + terrain-profile witness on channel; closed rule v1.2.1 with
  channel reserve/negative controls; rA14 adds weak-section corroboration gate (`diam >= 2*s_snd`, aspect,
  corridor form) and `ich_pit` closure parity with a shape-aware axis-end probe; v12 adopted as research
  prototype with v11 rollback; final reserve AU5HIN01/JP34NC8G/NO5D1311 identical to v11 (no new FAIL; channels
  EMPTY). Separately: FAIRWY/DRGARE real-chart study (21 allowed charts; DRGARE DRVAL1 vs flank soundings
  +1.32..+2.25 m median, 46-50/58 positive; no RU/St Petersburg cell), tickets #233/#234 filed; methodology
  updated (critic before next executor, open-control diagnosis, one evolving executor, external deadlines, bb
  child runbook); Related practice section added to ALGO_WIKI.
- Where we got stuck / what was unexpected: provider quota/account errors and prompt-vs-process budgets (rA10
  ran 102 min without external stop); each closed check fixed one class while creating another (rA9 negative/pit,
  rA12 fresh recall/bank FP, rA14 finally fixed by shape-aware end probe); critic rA14 found real limits — profile
  witness dead at dx 30–40 for narrow/low-relief channels, context/closure entanglement, pit edge cases and
  circular score_real tests; reserve proves no regression, not channel recall because reserve channels are EMPTY.
- Main takeaway in plain words: channels improved strongly on closed synthetic transfer (train bay/twin IoU
  0.56/0.60 -> 0.83/0.74; fresh_bay 0.55/0.50 -> 0.83/0.75; reserve 0.57/0.48 -> 0.74/0.59; negatives 1677 ->
  0 cells) and rA14 passes the written rule, but transfer is bounded by coarse-grid/low-relief limits and real
  charts still lack channel truth. The research loop itself worked when critics and closed failures were turned
  into controls; parallel/stale role work and unbounded child budgets cost avoidable iterations.

## 2026-12-18/19 — #227 normals against overshoot (GLM; two idle sessions and a wrap-up)

- Time: session 1 2026-12-18 15:51–18:50 MSK; session 2 (restart) 2026-12-18 evening, no output; wrap-up
  2026-12-19 from 13:44 MSK; review 2026-12-20.
- Iterations: 1–5 and half of 6 in session 1 (5 commits); iteration 6 verified and fixed and iteration 7
  (smoke run of the merged tree) in the wrap-up.
- What was done: cross-strip Hermite meter and rule census; opt-in `--tension-corridor-cap`,
  `--sched-slope-corridor-cap`, `--tension-empty-pocket-flat` with unit fixtures; product bench and x-ray on
  two sites; lint gate, one critic pass on the documents; squash to `master` (`36d1583`) without run binaries;
  continuation filed as #235.
- Where we got stuck / what was unexpected: session 1 was cut by the plan's off-peak time limit and
  committed ~350 MB of `.iso` outputs with `git add -A` (branch deleted); session 2 started in the wrong
  project (`ers`) and answered with empty text; a hold-out-corpus pair was spent as a frozen site; the
  wrap-up filed its ticket as #233, a number already taken that afternoon (renumbered to #235 on review).
- Main takeaway in plain words: the strip a normal feeds bounds it (3× its secant), and an empty closed
  ring is a plateau; both hold in the lab, but on the product's tension path the clamp already keeps the
  strip, so the effect is under 2 % and nothing changes the default.

## 2026-12-20 — #235 item 1: QP corridor cap on the frozen #216 sites (GLM idle run)

- Time: one short GLM session (the 20 runs took about 5 min of compute); review and integration ~0.5 h.
- Iterations: 1 (a fixed matrix: 2 sites × 4 variants + 4 x-ray runs, no code changes).
- What was done: `--sched-slope-corridor-cap` × `--sched-slope-target-mode 1` on GR4APP12 hidden 100 m and
  JP44MONC hidden 10 m, plus the product x-ray on GR4APP12 and AU439145; verdicts by a rule fixed in the prompt.
- Where we got stuck / what was unexpected: JP44MONC `def` no longer reproduces the #216 row; the user tmpfs
  quota ran out mid-run (another session) and the agent cleared its own caches in `/tmp`.
- Main takeaway in plain words: after the #227 run ate its budget, a closed task with a fixed run list, logs to
  files and a stop condition finished in one pass. The answer is negative: the cap does not improve QP shape.

## 2026-12-20 — #226 session 3 / #233: fairway/DRGARE tune split and rA2 partial channel candidate

- Time: 2026-12-20 02:15–04:20 MSK (orchestrator); executor rA 31m56s (rA1) + 14m (rA2); critics rA1 ~17m, rA2 ~12m.
- Iterations: 1 written split/re-measure over 24 allowed cells (90 features, 39 tune / 51 no-label); 2 executor
  candidates (rA1 rejected, rA2 partial) and 2 independent critic reports (REJECT / ACCEPT_PARTIAL).
- What was done: `S226/session3/` instruments (recheck, split, overlap scorer, stage diagnosis, tune manifest);
  F18/rA executor scratch with open tune charts/TSVs/masks; rA2 exact-DEPARE flank-correlated gate + local
  sparse-chart corridor; closed rule `S233_rA2` PASS and mutation set 11/11; docs updated (`STATUS.md`,
  `DECISIONS.md`, #233).
- Where we got stuck / unexpected: rA1's tune recall 1.00 was polygon copying (truth = chart DEPARE rasters)
  plus a dense-sounding envelope that flooded open jp54/gr5 and failed closed real floors; two huge sheets
  (AU439145, NO3B1208) could not be exported (`regions_bench` >21 min); the honest rA2 gate family tops out
  at pooled recall 0.40 because the two missed weak DRGARE sit inside the no-label reject zone.
- Main takeaway in plain words: maintained-depth DRGARE areas can be accepted only as flank-corroborated
  chart records, not as discovered corridors; the one genuine terrain discovery is the bare St Petersburg
  fairway (recall 0.56, precision 0.23) via local corridor extraction. rA2 is not promoted; v12 stays.

## 2026-12-20 (later) — #233 follow-up: split correction, sounding-station rA3/rA4, NO3B1208

- Time: 2026-12-20 ~11:00–11:50 MSK; executor rA3 20m, rA4 10m; critic rA3 ~12m; exports NO3B1208 18m, AU439145 >40m (unfinished).
- Iterations: 2 (rA3 sounding-station both-flank route; rA4 NaN hardening/docstring/sensitivity).
- What was done: corrected split for wide basin AU5CPT01 139 (corridor_ok False -> do-not-label); added
  `_sounding_flank_route` recovering JP54MONC 220 with all no-label DRGARE rejected; NaN filter + fake
  controls; offset/R/dx sensitivity; exported NO3B1208 (rA4 recall 0.033, same as v12); orchestrator
  reran tune_eval, closed F17 rule `S233_rA4` PASS and mutation 11/11.
- Where stuck / unexpected: corrected PASS is 9-chart manifest-scoped — NO3B1208 lowers pooled corrected
  recall to ~0.43; sounding route has one positive with offset window calibrated on it and rejects at
  dx=60; exact-DEPARE acceptance remains record adoption (no interior anomaly check); AU439145 export
  still did not finish.
- Main takeaway: rA4 is a clean non-promoted partial candidate (corrected split 0.97 recall, open and
  closed bars pass); v12 remains research prototype; next needs interior/depth-attribute validation or
  polygon-derived half-width at dx=60 and a second positive sparse chart.

## 2026-12-20 (rA5) — #233 NO3B1208 transfer and grid-invariant sounding scale; v13 promoted

- Time: executor rA5 ~21 min (11:50-12:11), critic rA5 ~12 min, orchestrator verification ~12:11-12:20.
- Iterations: 1 candidate rA5 + critic ACCEPT_PARTIAL + orchestrator closed/tune verification and precondition fixes.
- Done: generic local-corridor route on coarse sparse charts recovers NO3B1208 FAIRWY 345
  (10,699/11,443 recall .935, precision .37) with zero new open non-tune cells; vector DEPARE
  polygon half-width replaces raster scale in sounding route (JP54MONC 220 dx20/40/60 pass,
  no-label rejects, fake controls pass); 10-chart corrected recall .95/precision .43/IoU .42;
  open synth/controls/score_real exact; mutation 11/11; closed F17 S233_rA5 PASS; critic issues
  fixed/recorded (coupling counterfactual, margin/envelope/scale limits, census, packaging,
  artifacts); rA5 promoted research prototype v13, v12 rollback, product default unchanged.
- Main takeaway: the loop closed one more round with a second terrain-evidenced sparse-chart
  corridor and grid-invariant sounding scale; remaining limits are explicit and filed in #233/#234.

## 2026-12-20 (rA6) — #233 fast exact wall path, decoupled local corridors, 11-chart tune; v14 promoted

- Time: executor rA6 17m before host-daemon restart + resumed continuation ~17m; critic rA6 ~12m; orchestrator verification ~13:40-13:52.
- Iterations: rA6 fast exact wall path (raw TSV d_wall audit found mismatch; clipped exact R=6h + cropped EDT; AU439145 17s), decoupled local routes with regime/size/flank guards, AU439145 2281 recovered (vector aspect >=15 + dropped gap/spread clause), 11-chart tune 0.97 recall / 0.50 precision / 0.49 IoU; critic ACCEPT_PARTIAL; orchestrator closed F17 PASS rows equal, mutation 11/11, open diffs exact.
- Where stuck/unexpected: host daemon restart interrupted rA6 mid-audit (reviewed partial state, resumed, no repeat); raw TSV d_wall is wrong vs chart segment distance on all 16 charts; critic measured 0.30*ncell size cap window-bound (+6% us5balae flood/-13% no3b loss) and aspect>=15 not a wide-shape guard; gap clause removal admits synthetic zigzag.
- Main takeaway: working research prototype v14 promoted (v13/v12 rollback); fast exact wall path cuts AU439145 640s -> 17s and opens full 11-chart tuning; remaining limits documented in #233/#234.


## 2026-12-20 (correction) — #233 v14 retracted; DRGARE/FAIRWY control only

- Author correction: DRGARE/FAIRWY may only control/evaluate the detector; channel detection must use depths and isobaths only.
- Removed `exact_depare_channel` DRGARE-polygon candidate/acceptance route from `F18/rA/prototype.py`; restored `tools/run_battery.py` default to v12 (`F17/rA14/prototype.py`); v13/v14 promotion withdrawn.
- Terrain-only rerun: 11-chart CORRECTED precision 0.32, recall 0.46, IoU 0.23; 8/11 charts zero/near-zero; only US5BALAD, NO3B1208, RU5NTL01 carry recall. Old base detector also produces unsupported blobs outside targets (9,281 cells on AU439145).
- Next: rebuild channel detector strictly from depths and isobaths; product default `tension` and `src/` unchanged.

## 2026-12-20 — #236 axis-first channel detection from depths and isobaths only

- Time: orchestrator planning/instruments/verification ~15:25–16:55 MSK (~1.5 h incl. data/control generation); executor rA 32 min first run + 11 min hardening; critic ~8 min.
- Iterations: 1 written rule + open/closed synthetic axis controls + scorer mutation set; executor v0->v7 (Hessian ridge, graph-diameter paths, crossing width/recentre, depth-range gate, hump gate, boundary clip); critic ACCEPT_PARTIAL; orchestrator independent rerun of AU/11 tune/open+closed controls and source/input audit.
- Done: `tmp/landform-experiment/F20/axis_prototype.py` sha `a44dbe90...` emits ordered axes/width/raw-depth evidence/statuses/cells around supported runs; AU439145 P 0.29/R 0.33/IoU 0.18 (target 0.35/0.35/0.20 missed), 83.2% inside-control axis support at emitted width, 0 errors/stray/axisless; pooled 11 tune P 0.24/R 0.32/IoU 0.16, corrected R 0.42, no-label 2,005 (target <=827 missed); open+closed synthetic channel/bend/branch/rotation/dx controls pass, basin/flat 0/0 after closed basin false-axis failure was reproduced on constructed open controls and fixed by hump gate; v12/tools/src unchanged, not promoted.
- Where stuck/unexpected: first closed synthetic basin emitted a supported false axis (fixed by longitudinal hump gate); critic found flat-bottom pits/pit chains still produce false axes, a NaN strip is crossed silently, width-relative support is scorer-consistent not independent channel proof (fixed-flank support 0.07 at saturated 556.6 m width), axis offset 125 m; raw DRGARE 2281 centreline profile support is only 0.40 (0.13 middle), so depth-only axes cannot separate maintained channels from natural channels.
- Main takeaway: axis-first terrain-only detection works on synthetic depth channels and on a minority of AU439145, but at this scale raw depths do not support a stable full channel axis or maintained-vs-natural distinction; v12 stays research prototype and the candidate's limits travel with it.

## 2026-12-21 — #237 source depth/isobath evidence instead of `DEEP_FRAC`

- Time: ~2.5 h, one agent (single-model investigation, self-review; no critic context).
- Iterations: deep0 per-axis source diagnostic → rule R1 (source constraint + CATZOC A2/B bar) and
  ablation R1-nosig → limit controls through the chart pipeline (flat pit, pit chain, NaN strip,
  shallow real channel, two wall-gap analogues) → defect: TIN margin underestimates narrow-channel
  relief, A2/B bar kills a real 1.6 m channel → rule R2 (CATZOC A1 bar) → tune/open/closed/limit
  reruns, per-case tables, plots.
- Done: R2 keeps FAIRWY 1698 (0.90), RU5NTL01 axis 9 and shallow observed neighbours, rejects
  RU5NTL01 axis 1, `basin_dx10` and the pit chain; controls pass; no-label DRGARE 1,681; pooled
  P 0.15 / R 0.28 (final 0.24 / 0.32). Not promoted.
- Where stuck/unexpected: the written prediction "precision between deep0 and final" failed; the
  global gate had mostly removed observed natural channels, not artifacts. The wall-gap analogues
  of RU5NTL01 axis 1 did not reproduce a TIN trough (contour/quay construction), so the real case
  stays the only artifact control. The flat-bottom pit false axis remains.
- Main takeaway: replace the global depth quantile with per-section observation evidence and a
  survey-accuracy relief bar, then judge it on observed-vs-interpolated, not on DRGARE precision.

## 2026-12-21 — #237 session 2 (multi-role research)

- Time: ~2.3 h wall-clock (02:20–04:40 +08). Orchestrator preparation took ~20 min, executor rB 55
  min, verification and open repro 20 min, executor rC 33 min, closed3 10 min, critic ~40 min.
- Iterations:
  - closed battery `closed2` built and calibrated on #236 final and R2;
  - rB: closed channel FAIL caused by its sounding-chain gate, ablated and reproduced on open
    `limit_controls2`;
  - rC: all closed classes PASS;
  - fresh `closed3`: 4/5 PASS, elongated flat pit FAIL; one battery construction error (NaN band
    along the channel) found and fixed;
  - critic: ACCEPT_PARTIAL, which confirms the elongated-pit gap.
- Done: rC is the #237 research candidate; tune numbers and case decisions equal R2; pit
  chain, flat pit, contour-only channel and data gap fixed on unseen variants; not promoted.
- Where stuck/unexpected: the executor's first fix for flat pits worked only by coincidence (no
  sounding inside the pit) and deleted isobath-only channels; only the closed battery exposed it.
- Main takeaway: per-class closed verdicts plus open reproduction of each failure drove a real
  semantic fix within two executor iterations. The remaining gap needs a topological closedness
  test.

## 2026-12-21 — #237 session 3 (multi-role research, rounds rD–rJ)
- Time: ~12 h wall clock overnight (orchestrator plus 3 executors per round)
- Iterations:
  - 7 executor rounds (rD–rJ), about 20 executor runs;
  - 2 critics;
  - 3 generator batteries (v2, v3, v4), 3 blind sets (2 spent);
  - 10 open control sets.
- What was done:
  - wrote the class spec and rebuilt every synthetic set to match it;
  - ran closed-set-gated rounds;
  - froze rI3 and ran final_blind4 once: 0 false channels on 12 no-channel scenes (rC 5), and
    lost channels are a subset of rC's.
- Where we got stuck / what was unexpected:
  - several of my own control sets contradicted the definition: channels closed at both ends, a
    "pit" leaving the grid, curved channels with only 2–4 bed soundings. Executors and the
    critic found some of these;
  - the OpenCode Go limit hit at 05:25, and the monthly OpenCode budget was gone by morning. The
    author stopped paid runs.
- Main takeaway in plain words:
  - write the class definitions first and check every test scene against them; a wrong label
    costs more rounds than a wrong gate;
  - set a spend ceiling before launching paid executors;
  - all the gains are on synthetic scenes; on real charts the numbers did not move.

## 2026-12-21 — #250 green `scripts/check.sh` on master (archcheck fan-in, lint gate, lizard)
- Time: ~1 agent-day
- Iterations: 4 batches of splits; `ctest` after each batch; two real-chart goldens compared at the end.
- What was done: forward-declared `Quantizer`/`CdtInput` in four headers so both GodHeader fan-ins
  fall to ≤ 50; made `scripts/lint.sh` fail when `clang-format`, `cppcheck` or `lizard` is missing;
  installed lizard and split every function it flagged (`channel_axes.cpp`, `channel_axes_chart.cpp`,
  `tension_surface.cpp`, `cli/route.cpp`) into helpers under the project limits.
- Where we got stuck / what was unexpected: moving an include from a header to its `.cpp` does not
  lower archcheck fan-in (it counts files, not edges), so the first pass changed nothing; the drop
  came only from headers whose `.cpp` users already included the type. Even at nloc 100 lizard
  still flags the same detector core by CCN and parameter count, so raising the line limit would
  not have avoided the refactor.
- Main takeaway in plain words: the lizard warnings were a real signal about the ported detector,
  not a threshold artifact; with the 11-chart parity uncommitted, byte-identical `.iso.channels`
  on two real charts was the check that made the split safe.

## 2026-12-23 — expected-thalweg literature synthesis and ticket preparation

- Time: ~1 h in this continuation (building on the prior literature-acquisition thread), one agent.
- Iterations: finished BPSplit/Wu reading → one final unsuccessful Thibault/Citeseer attempt → added
  Swirad/Rees embayment supplementary code and ICEDAP after the bay-endpoint gap became explicit →
  reorganized local PDFs by licence/storage policy → wrote `THALWEG_CHANNEL_ALGO_DIGEST.md` → rewrote
  #118/#119 and drafted #251–#253 → synchronized QUEUE/STATUS/ROADMAP/GLOSSARY/DECISIONS.
- What was done: separated observed/source-supported axes, geometry-expected thalwegs and dense-DEM
  thalweg extraction; recorded verified versus abstract-only sources; defined the ticket dependency chain
  (#119/#251 startable, #118 blocked by #119, #252/#253 blocked by #118/#251).
- Where stuck/unexpected: Thibault & Gold 2000, Zhang 2022 and Wang 2026 full texts were not legally
  obtainable from this environment; the 2023 LANDMARK publisher PDF contradicts the older note and is
  explicitly CC-BY. The missing `THALWEG_CHANNEL_ALGO_DIGEST.md` had been referenced but never existed
  in git history, so it was reconstructed rather than recovered.
- Main takeaway: the literature supports skeleton/centreline geometry without depths, but only as a
  provenance-bearing shape hypothesis. Bay/compartment detection and endpoint semantics are prerequisites;
  depth use must remain a separately measured insertion-relaxation question.

## 2026-12-23 — #251 bank/pit/deep object records consolidated

- Time: ~3 h in one continuation, one agent.
- Iterations: audited the four detection paths → first object model → fixture failures exposed two
  defects (nest walk used the parent's relation instead of the leaf's; flat-pocket fixture had no
  constrained rim) → merge-tree standalone branches produced ring-bracket artifacts, fixed by rejecting
  boundary-touching cores → moved ring scenes into shared chart fixtures → split functions over the
  project limits → gate render.
- What was done: added `src/geomorph/landform_objects.{h,cpp}` consolidating flat-pocket verdicts,
  closed-ring containment/nesting, visible shoal-bias extremum soundings and merge-tree persistence into
  one provenance-bearing record with explicit evidence/state and bounded amplitude. Added the
  region-level `visibleExtremumSoundings` in `bank_pit.*` without changing the existing lift path.
  Added `tools/landform_object_probe.cpp`, `tools/plot_landform_objects.py`, a `251` target in
  `scripts/regen_gates.sh`, `tests/landform_objects_test.cpp` and shared ring fixtures.
- Where stuck/unexpected: `detectFlatFeatures` and `floodFlatClass` disagree on a flat triangle whose
  rim is not constrained; the pocket path is the one with object semantics, so the fixture now encodes a
  constrained rim. Merge-tree branches on coarse ring brackets looked like real extrema until the
  boundary-touch test removed them (nested rings went from 3 objects to 1). The real-chart fixture has
  91 flat faces but only 3 pockets, and none of its 7 objects comes from `detectBankLifts` — the old lift
  path sees none of them, which is the consolidation's reason to exist.
- Main takeaway: bank/pit detection was never one detector but four partial views with different sign
  rules. Keeping the evidence class and provenance in one record is what stops a flat pocket or a merge
  branch from masquerading as a measured extremum; the measured anchor remains only the visible
  shoal-bias sounding.

## 2026-12-23 — #251 adversarial review fixes (worktree thr_ame5vn6hth-1)
- Time: ~2h
- Iterations: 9 review scenes reproduced → 5 rounds of code change + rebuild/test → fixture set for the
  missing ticket scenes → lint/limits split → docs
- What was done: reworked the ring side of the object model. A ring object now takes the soundings
  `assignLoopSoundings` already assigns to it instead of a seed-visibility query; every ring that owns
  soundings becomes an object, not only leaves; sounding-vs-ring and ring-vs-enclosing-ring
  disagreements become explicit `Ambiguous` records with no claimed extremum. `ampMax` now means the
  nearest charted level on the extremum side (NaN when none), and merge persistence was removed from
  it. Ring-less anchors must lie in the object's faces and a sounding anchors at most one object.
  Zero-level rings are classified from LAND/coastline as `Island` or `DryingShoal` instead of bank.
- Where stuck/unexpected: the probe binary in `build/debug` was stale because the build directory had
  been reconfigured with `LEADLINE_BUILD_LABS=OFF`; a "fix" looked ineffective until the binary was
  rebuilt with labs on. Attaching merge branches to the new parent-ring objects first reintroduced
  ring-bracket artifacts (a ring became ambiguous from a deep and a shallow branch): the hull/wall
  boundary test had been applied only to standalone branches. Real-chart anchors dropped from 9 to 3
  once support containment was enforced; the dropped ones were far outside their 1-3 face objects.
- Main takeaway: containment, not visibility, is what makes a ring sounding evidence, and the only
  honest amplitude bound comes from the next contour in the direction the extremum can go. An
  enclosing contour bounds nothing.

## 2026-12-23 — #251 second review round (worktree thr_ame5vn6hth-1)
- Time: ~1h
- Iterations: 2 reproduced scenes + mirrored controls → failing tests → 2 cause fixes → shard run
  (672 tests, 0 failed) → real-chart remeasure
- What was done: `visibleExtremumSoundings` was split into an ordered admissible list
  (`visibleSoundingsByExtremeness`); object detection now filters that list by the object's own
  support before taking the anchor, so a nearby but unsupported sounding can no longer hide the
  peak inside the support, and the post-hoc `keepSupportedClaims` rejection is gone. A ring at the
  drying line is now classified from its sign evidence first (`classifyDryingLine`): deep evidence
  keeps it a pool (pit, anchored), shallow evidence keeps island/drying shoal, contradiction is
  `Ambiguous`, and a bare ring stays `Unknown`. Review scenes copied as `two_peaks_near`,
  `two_peaks_far`, `two_pits_near`, `pool_in_drying_flat`.
- Where stuck/unexpected: the first attempt put the support filter after the extremum choice (the
  existing design) and was exactly the bug; ordering the candidates was the whole fix. Real-chart
  anchors rose from 1 to 3 (`sub`) and from 2 to 5 (`wall_sub`), all inside their supports and with
  consistent signs; the earlier drop to 3 was a symptom of rejecting the winner instead of
  selecting the best supported one.
- Main takeaway: a post-hoc validity check on a chosen extremum silently discards valid evidence;
  the restriction has to be part of the selection. "Level <= 0" is a shape fact, not a sign.

## 2026-12-23 — #119 water-compartment detector, first increment

- Time: about 40 min wall time for the second worker (Claude Opus 5.6, 15:09-15:50 MSK); the first worker
  (Devin SWE-2.1 Max) left about 1500 uncommitted lines and no time record.
- Iterations: inherited code built and committed → exact ring topology and rework → headland placement corrected after
  the basic bay disappeared → contact and ring queries indexed after US3EC08M did not finish in 55 s → tests rewritten.
- What was done: bays on open and island coasts, isobath corridors with a depth-side check, exact nesting and holes,
  tests that compare against known geometry, a separate export checker, renders of three real charts.
- Where stuck / unexpected: the inherited positive corridor fixture described a ridge, and three of five reported
  GR4APP12 corridors were banks. The plot script stopped at the first DEPARE record, so earlier real-chart renders had
  no coastline and hid this.
- Main takeaway in plain words: finding places that look like bays is easy; the hard part is what to leave out, and the
  river between two separate coasts is still missing.

## 2026-12-23 — #119 reaches between two coasts, weak bays, review fixes

- Time: about 1 h 10 min wall time (Claude Opus 5.6, 16:35-17:45 MSK), including the fixes for Savant's review of 90747b8.
- Iterations: red tests from constructed scenes → reaches on a shore-only triangulation → false reach in a notch of the
  chart limits on NO3B1208 → a fix that lost real rivers on two charts → a second rule for charted coast → weak class for
  bays → review: median link replaced by the chart extent, piers and attached land reported instead of dropping the bay.
- What was done: the two gaps named by the author, seven review findings, sensitivity runs on 27 charts, an independent
  check of the exports, a test with every link of 15 charts split into three.
- Where stuck / unexpected: the earlier detector found 2.6 times as many bays when the same charts were digitized three
  times as densely. Its own tests could not show this, because all scenes had links of similar length. The first pier fix
  worked only when the coast was listed before the pier.
- Main takeaway in plain words: test the same shape drawn in several ways; a threshold tied to the drawing and not to the
  shape looks fine on every single chart.

## 2026-12-23 — #119 second cross-review: junctions, river mouths, false bays

- Time: about 3 h 45 min from the first file to the last commit (Claude Opus 5.6, 18:17-22:00 MSK), idle time included.
- Iterations: junctions exported → a fork stem taken from a scale without the wedge → new choice between scales → ends moved back
  to the mouth, which first cut junctions loose → shore turn over a window → a notch still marked the bend around it, so
  narrow coves are closed first → fork cells, crossing shores, threads.
- What was done: the nine findings of Savant's review of 8006d13, each with a failing test first; exact junction checks on
  28 charts; new sensitivity table.
- Where stuck / unexpected: the unequal island passages came from four points on one circle and not from the code the review
  pointed at. A test of my own expected the wrong angle, because the window was longer than the slope it measured.
- Main takeaway in plain words: when two mirror images give different answers, look for a tie first.

## 2026-12-23 — #251 third round: whole-chart runs (worktree thr_bz3gnh5egq-1)

- Time: ~3 h, one agent.
- Iterations: reproduced the three named charts → a diagnostic branch dump in the probe (saddle rim
  faces, birth/death) → drying and loop logs → four hand-built scenes → two rule revisions (flat rim
  was too broad - it rejected a bank on a uniform flat floor; rim vertex vs extremum was too strong -
  it rejected neighbouring peaks) → the contour-chord rule → full crossband sweep before/after.
- What was done: a flat pocket alone no longer creates an object (counted as `weakPockets`); a merge
  branch needs a measured saddle - at least one rim face and no contour-chord rim face - unless it is
  born in drying ground (counted as `weakBranches`); the drying-line rule now covers ring-less
  objects, with pits checked by the same rule; the probe gate emits soundings and the plot draws them
  on real charts; `scripts/regen_gates.sh 251` has a whole-chart target.
- Where stuck / unexpected: the first hand-built channel scene silently fell apart into two merge
  components because I had mixed triangle orientations and the DCEL could not pair the shared edges;
  the merge tree gave two roots and no branch ever died at the chord. The bend artefacts were closed
  by flat 0 m triangles spanning a 3 m creek: the saddle was a chord of the bank contour, exactly the
  same disease as the bend pocket, one level up.
- Main takeaway in plain words: a flat triangle between two arms of one isobath says nothing about the
  bed. It is not a bank or a pit, and it is not a sill either - closure must come from a ring or from a
  face with a real depth difference.

## 2026-12-23 — #251 fourth round: measured banks kept (worktree thr_bz3gnh5egq-1)

- Time: ~2 h, one agent.
- Iterations: listed the 32 anchored banks lost between 8fbcc12 and fb421de → star test on every
  persistent merge branch of all 28 charts → rule v1 (reject chord saddles) → rule v2 (rescue a bank
  whose crest is surrounded by deeper water) → three rule bugs found by the new scenes (weak records
  for pits, pits passing the bank rescue, pit soundings never reaching the weak list) → final sweep.
- What was done: a chord-rejected branch is kept for the anchor search; a bank whose crest is a TIN
  star maximum is kept, a bank that only stands out among soundings becomes a weak record with its
  sounding, and rejected soundings go to `weakSoundings` for #118/#252. Pits are not rescued (the
  river showed why) but their soundings are listed. Four new constructed scenes: open tongue bank,
  open-to-one-side shoal, chord-closed pool (mirror), plus the existing true-hole pit.
- Where stuck / unexpected: every AU5HIN01 river pool is a star maximum, so the "surrounded by
  soundings" test that saves banks would bring the pit string back; the asymmetry is in the data,
  not in the code. A hand-built mesh with mixed triangle orientation silently split into two merge
  components, which looked like a merge-tree bug.
- Main takeaway in plain words: a bank is kept on the soundings around it because losing a shoal is
  dangerous; a pit is not, because every link of a channel chain looks like a local maximum.

## 2026-12-24 — #255: channels drawn by two parallel isobaths (detection)
- Time: one session
- Iterations: 4 (isobaths of one level; walls of any kind; loose ends; parts joined over side pools)
- What was done: counted the gap, read the literature, wrote the detector and 20 scenes, looked at pictures of open and control charts.
- Main takeaway in plain words: the river was missed because each tool looked at half of it. One saw only coasts, the other only a trough in a triangulated surface. The
  lines on the chart already draw the channel; the soundings only have to say which side is deep.

## 2026-12-25 — #258: a bed along every channel
- Time: two sessions
- Iterations: 8 runs of the hold-out gate, 2 reviews by another model
- What was done: a line along the middle of each channel with an estimated soft depth, laid only where a triangle edge would join the two walls; on by default.
- Where we got stuck / what was unexpected: the error table was green while the maps were wrong. Drawing the places with the largest change showed eight faults: water on a fort, 8 m beside a
  sounding of 0.2 m, a dam at a fork. The hold-out gate found one more, a bed that made deep water shallower.
- Main takeaway in plain words: look at the map where the change is largest, not only at the mean error.

## 2026-12-25 — #118: thalweg lines of bays and side valleys
- Time: two sessions
- Iterations: 21 versions of the lines, each looked at on the maps
- What was done: lines from the heads of bays to deep water and one line per channel, in a file beside the isobaths, on by default.
- Where we got stuck / what was unexpected: joining the lines was harder than finding them. Rules that closed one gap opened another or drew a jump of 8 km across a basin.
- Main takeaway in plain words: where a chart is silent the triangles are flat, and the middle of the flat part is the missing line.

## 2026-12-25 — #261, #266: isobaths up to the shore and below the last contour
- Time: one session
- Iterations: 4 forms of the land mask, 3 of the rule for hollows
- What was done: narrow creeks have isobaths, and isobaths go on below the deepest charted contour where a sounding supports them. No depth changed.
- Where we got stuck / what was unexpected: the old mask was closed for a reason nobody had written at the code; and the new deep isobaths showed a dive of the surface that no table had shown.
- Main takeaway in plain words: draw what the surface holds. What is not drawn is not checked.

## 2026-12-25 — #262: the bed is held by soundings, not by the depth area
- Time: one session
- Iterations: 2 forms of the broken bound, 3 of the first depth beside a bed
- What was done: a depth area no longer cuts the bed where its own soundings are deeper; teeth and sills beside the bed are gone; the bed is never deeper than the soundings near it.
- Where we got stuck / what was unexpected: each repair freed the spline to make a new fault, an overshoot of 1.4 m and a ridge of 56 m. The table of errors was green both times.
- Main takeaway in plain words: when a wrong bound goes, ask what else it was holding. List every place that got deeper and what on the chart supports it.

## 2026-12-25 — #267: no hollow and no hump without a charted depth
- Time: one session
- Iterations: 2 forms of the limiter, 1 repair of ties at one level
- What was done: open water no longer dives below, or rises above, everything charted around it; real pits, beds and closed isobaths stay.
- Where we got stuck / what was unexpected: the zigzag bundle of isobaths across the channel of JP34NC8G was the wall of such a dive, not a fault of the lines.
- After the reviews of #267: an open isobath does not shut a channel, a gap in the drawing does not open it; the limiter keeps to the bounds that were there before it. Each of the two repairs first brought a new fault, found on the whole set of charts and not by a test.
- After the review of #262: a bed out of a pool stays above the isobath it came out of; the first form of that rule failed because lines are broken at steep walls.
- Main takeaway in plain words: a smooth surface may invent a pit. Ask of every pit which charted depth lies in it.

## 2026-12-25 — #268: the browser starts with the product surface
- Time: one session
- Iterations: one, and one after review
- What was done: the web client and the gateway compute `tension` when nobody chooses a method; tests compare the service with `leadline densify`.
- Where we got stuck / what was unexpected: the service agreed with the product at once; the old viewer did not, it drew isobaths with a step of its own. The first test counted segments only and missed that their ends were cut to whole units.
- Main takeaway in plain words: on by default has to hold for every door into the program, not only the command line.

## 2026-12-25 — #257: confidence layer, green to red
- Time: two sessions
- Iterations: one blind run on unseen charts, one repeat after a fix found on the maps
- What was done: each place gets a class (measured, bounded, assumed, land) and a number for how far the depth can be off; in all exports and as a map in the web client.
- Where we got stuck / what was unexpected: the web client showed nothing at first, because the service never sent confidence; only a real browser showed it. The table was good while one
  map had a green field of 15 ha without a sounding.
- Main takeaway in plain words: a shore proves the shore, not the depth beside it.

## 2026-12-26 — #280: no pits under the soundings of a deep floor
- Time: one session
- Iterations: a cut, a smooth solve outside the product, 4 forms of the solve in the product
- What was done: an invented hollow is cut at its rim and the spline is solved again under that rim, so the floor stays smooth; the bounds of levels and closed isobaths go into the same solve.
- Where we got stuck / what was unexpected: our own repair of #267 made the pits. The first form in the product raised a hump of 69 m in a fjord basin, and the second went round in circles for ever, both on one chart of 35.
- Main takeaway in plain words: a rule can be right about where a fault is and wrong about what to put there. Look at the picture after every repair, not only at the count of faults.

## 2026-12-27 — #298 the slope springs beside the isobaths
- Time: not measured
- Iterations: 9 forms of the spring in a scratch copy, 1 in the product
- What was done: four suspects settled with a number each; the spring now aims at a curve that meets the chart where the strip ends.
- Where we got stuck / what was unexpected: the first test scene passed with the fault in place, because springs from the other side held against it. A shore has no springs, so only a strip at the shore shows it.
- Main takeaway in plain words: a slope measured at a line is true at the line. Do not carry it to the other side.

## 2026-12-27 — #238: channel fragments across uncharted interpolation dams
- Time: one session
- Iterations: 3 forms of end anchoring and tangents, 3 synthetic gap-barrier scenes, whole-chart runs on US5AK2HT, US5AK1NB and US5VA1KT
- What was done: joined aligned source-supported axis fragments over finite uncharted gaps, but not through a charted shallow sounding or isobath.
- Where we got stuck / what was unexpected: the old bridge looked only for missing depth, while both dams were finite plateaus of the interpolated surface. The visible eastward bend was not evidence either: it lay in the unsupported open-end fringe and corrupted the end tangent.
- Main takeaway in plain words: when joining evidence, measure from evidence. A finite interpolated depth is not chart evidence, but a charted shallow depth across the gap is a barrier.

## 2026-12-28 — #259: paused film handoff archived
- Time: not measured.
- Iterations: archived existing v3/v4 and planning material; no new renders or engine runs.
- What was done: saved a checked 142-file archive, readable status and resume instructions in gates/259_film_handoff.
- Finding: the limited scan did not establish channel-bed ridge removal; source conflicts and weak support remain documented.
- Next step: production is paused; redesign static compositions when the author resumes.

## 2026-12-28 — #303: remaining channel-surface defects queued
- Time: not measured.
- Iterations: one ticket and evidence preservation pass; no new surface runs or renders.
- What was done: recorded the remaining-defect investigation, acceptance checks and stronger-model assignment constraint.
- Evidence: archived 17 files including matched GLBs, images, diagnostics and the current unmerged candidate patch; ZIP integrity checked.
- Next step: assign the investigation; the local correction is not a global surface-quality verdict.

## 2026-12-28 — #259: free-node sliver beside an inserted channel bed
- Time: one session
- Iterations: one local ODT repair, one chart replay, one matched render
- What was done: after bed insertion, computed non-bed neighbours in the bed-node star receive one constrained ODT relocation; a regression records the measured 0.595 m sliver and checks that the local altitude grows by more than 10×.
- Where we got stuck / what was unexpected: one visible crease was real mesh geometry, but removing it did not remove the other facets in the channel.
- Main takeaway in plain words: after adding a constrained line, recheck the free vertices beside it before solving depths; leave the bed and chart nodes where they are.

## 2026-12-28 — #259/#303: author-requested integration
- Time: not measured; one integration pass.
- What was done: merged the four signed local-repair commits, preserving both concurrent journal entries.
- Materials: archived and byte-checked 216 later review files, including the scenario, camera scripts and diagnostic replay.
- Limit: the measured sliver repair is integrated; remaining surface defects stay open in #303.
- Hold-out: no new frozen corpus result is available; the limitation in DECISIONS remains in force.

## 2026-12-28 — #303: remaining folds of the channel surface
- Time: one session.
- Iterations: three causes found one behind the other; two repairs tried and dropped.
- What was done: a dredged floor no longer passes the charted lines; the bed reads the next pair of its channel and crosses the wedge between them; no crease on the bed.
- Where we got stuck / what was unexpected: the ridge came from a commit of the day before, and that commit had covered a false shelf of 1.8 km. A synthetic scene did not show the ridge; only a crop of the real chart did.
- Main takeaway in plain words: a constraint on single vertices narrower than the mesh makes teeth. When a repair uncovers a new flaw, look for what the old one was hiding.

## 2026-12-29 — #305: push gate under a minute
- Time: one session.
- Iterations: a merged (unity) build was tried and dropped, test files reuse helper names; a precompiled header was kept as an option.
- What was done: `-O1` gate, parallel cases, optional precompiled header.
- Where we got stuck / what was unexpected: two test files shared one scratch directory, and one relied on another case creating it.
- Main takeaway in plain words: the tests were slow because they ran unoptimized in one thread, not because there were too many.

## 2026-12-29 — #306: lab-only code out of the product library
- Time: one session.
- Iterations: one; the first list of unused files was wrong about `tension_recompute`.
- What was done: seven modules moved to `leadline_lab`, three shared functions split out, a g++ 13 build error fixed.
- Where we got stuck / what was unexpected: the compute service was missing from the first measurement.
- Main takeaway in plain words: before calling code unused, check it against every program we ship.

## 2026-12-29 — #307: no g++ warnings
- Time: under an hour.
- What was done: 19 warnings fixed in the code, none switched off; results do not change.
- Main takeaway in plain words: the `-Werror` lane had been failing unseen, because CI runs only by hand.

## 2026-12-29 — #308: the CI lanes that failed
- Time: under an hour of work, plus the CI run.
- What was done: five loops that copied a pair, one false overflow alarm of g++ 13 and two cppcheck style notes.
- Where we got stuck / what was unexpected: g++ 15 and cppcheck 2.19 on the box see none of these; the CI versions do.
- Main takeaway in plain words: check with the versions CI uses, not with the newest ones.

## 2026-12-29 — #259: restore the full film scope
- Time: not measured; one documentation pass, no renders.
- Recorded the author's scope correction: the film covers the whole project; the channel is one example.
- Replaced the obsolete channel-first draft with coverage, visual-storytelling options and delivery checks.
- Preserved cartographic research and sources; remaining task is a film-wide script/methods review.

## 2026-12-29 — #309: water level and tidal windows in the route appraisal
- Time: one session.
- Iterations: one for the code; three places tried before one held.
- What was done: water level in all three modes, windows from a NOAA tide curve, a place on a real chart and its image.
- Where we got stuck / what was unexpected: at Tongass Narrows the chart lets a ship round the other side of the island,
  so the blocked band meant nothing. A new group in `params --json` would have broken the web client.
- Main takeaway in plain words: the surface finds the window, but its confidence there is low, and the output says so.

## 2026-12-29 — #259: isolated film stills for visual review
- Time: one short session; iterations: CLI replay, contour-distance control, fixed-crop review.
- The legacy density flag had no effect. The mesh still uses two values of the spacing control in the library.
- The quay section reproduced the unresolved ramp in #264. #231 is a display experiment using the curve library.
- Real-chart contour comparisons, crop coordinates and limits are in [the gallery](https://github.com/blurman-ai/leadline/blob/13589d2a/gates/259_navigation_cut/GALLERY.md).

## 2026-12-29 — #259: shared elastic-surface shot
- Time: not measured; several visual iterations over one session.
- Side-by-side shoal views showed too little change. The twin-sounding example needed an explanation of the starting mesh.
- The author accepted the five-second synthetic surface with four fixed points for both cuts.

## 2026-12-30 — #259: film rules, premise and screenplays
- Time: not measured; one session.
- The cut of 2026-12-29 used five places and several palettes; the narration could not join it. Rules of order, story
  and picture are now in [docs/FILM.md](https://github.com/blurman-ai/leadline/blob/13589d2a/docs/FILM.md).
- The terminal and tide scenes are the same bend of the Cooper River; the screenplay no longer calls it a nearby reach.
- Gates 0 and 1 wait for the author: [gates/259_film/GATES.md](https://github.com/blurman-ai/leadline/blob/13589d2a/gates/259_film/GATES.md).
## 2026-12-29 — #264 vertical quay walls
- Time: about 50 minutes of implementation and diagnostics, with real-chart and corpus jobs in parallel.
- Iterations: failing berth section → split wet fans → computed feet through relaxation → GLB,
  web and routing → real-chart diagnostics and blind quay hold-out.
- What was done: the synthetic berth now holds 12 m between soundings up to the wall. Built the
  matching export views, tested both sides and unknown depth, and checked the St Petersburg cells.
- Where we got stuck: RU5NTL01 exposed an out-of-grid circumcentre proposal in the old and new
  engines. The input remains exact after refusing the proposal. A different sounding target did
  not remove the remaining sharp contour turns. The full #161 comparison took longer than the
  dedicated wall hold-out.
- Main takeaway: splitting the water and top surfaces removes the measurable berth shoal. Near
  a quay the measured error can improve even while the shape of a remaining contour needs work.

## 2026-12-31 — #259 second storyboard of the navigation film, #314 the pit in the channel
- Time: ~1 day
- Iterations: a wrong first guess at the pit, then the real cause; 9 drafts of frames, two full renders
- What was done: the author refused the first storyboard. The pit was a wall 11 m wide between a charted sounding and an
  isobath, spanned by needle triangles from vertices 72 m away; the mesh now gets finer cells there. The storyboard grew
  from 10 to 20 frames: chart data in gold everywhere, ten shots of seabed rules with their literature, a ship in true
  proportions, confidence without edges.
- Where we got stuck / what was unexpected: rules had dropped out of the script twice during rewrites. One rule, headland and
  bay, moves the depth of Lituya Bay by only 1 to 2 ft, so it is shown as a landform and not as a before/after pair.
- Main takeaway in plain words: a list that a script checks keeps promises better than memory.

## 2026-12-31 — #259 third storyboard, #315 confidence without steps, #316 filed
- Time: ~half a day
- Iterations: one refused message, four causes traced, one trial of a new rule not taken
- What was done: the second storyboard was shown with a list of its weaknesses, and the author would not look at it. Each was traced to its cause: thirds of the
  scale in the confidence number, a section drawn past the soundings, and a question the chart had already answered (headland and shore).
- Where we got stuck / what was unexpected: a wider reading of the headland made the rule 2.5 times stronger and still hardly moved the bed.
- Main takeaway in plain words: do not hand over a known fault with an explanation; find what makes it and remove that.

## 2026-12-31 — #317 the corner at a charted isobath, #259 frame 7
- Time: ~1 hour
- Iterations: four variants of the engine on one section, then the general rule; three sections for the frame
- What was done: the corner in the section of frame 7 stood on a charted isobath that the frame did not mark. The bed had a slope of its own on each
  side of every charted line; now it has one. The frame moved to a line where the trough is a trough, and every charted point it meets is marked.
- Where we got stuck / what was unexpected: the smoothest variant brought the false trough back. An old test had passed by luck at the end of a line.
- Main takeaway in plain words: a mark left out for neatness hid the cause.

## 2026-12-31 — #315 the web client colours without steps
- Time: ~1.5 hours
- Iterations: three versions of the midpoints
- What was done: support in the scene JSON, colour at the pixel in the client, one legend bar, midpoints between far vertices.
- Where we got stuck / what was unexpected: halving the edge that is off never ended on a flat triangle whose longest edge happened to fit; halving the longest edge does end.
- Main takeaway in plain words: values at the vertices are not enough when every vertex is a charted depth. Look at the picture at full size: the last border was in the hatching.
## 2026-12-31 — #259 methods sheet for the fourth storyboard
- Time: ~12 minutes after handoff, plus the branch checks.
- Iterations: three compositions. The last uses exact geometry for the edge flip, predicate, cubic patch, and strike diagrams.
- What was done: checked the twelve displayed methods against the product code and public sources, regenerated the product probes,
  and verified that all twelve cards light in sequence and finish on the published still.

## 2026-12-31 — #259 expanded methods sheet
- Time: ~10 minutes before the branch checks.
- Iterations: compared six P8 crops and replayed the two Lituya sections from their run files.
- What was done: expanded to fifteen cards, separated the contour skeleton from the channel middle,
  and used the measured P1 and P2 comparisons and the matched P8 contour ablation.
## 2026-12-31 — #259 the way out of the port: opening, tide, close
- Time: ~1 hour of one agent
- Iterations: six renders of the plan, two of the section
- What was done: two ENC cells joined, the go area of a real loaded ship measured by the chart and by the rebuilt seabed, four stills made from it.
- Where we got stuck / what was unexpected: the chart shuts the way in two places, not one. At low water the rebuilt bend is shut too; the tide of the
  departure opens it. In dredged areas the rebuilt bed lies above the maintained depth, and the raw mode of `leadline route` refuses some of their faces.
  With the engine of #317 the widest lane fell from 35 to 14 m, but the bed had not moved: the test took empty slits between faces for shoals.
  Without them it is 46 m with both engines. The toothed isobaths at the sea end come from the dredged floor where the ENC has no isobath (#318);
  the frames now end before that reach.
- Main takeaway in plain words: draw the whole area with enough water, not a line, and the answer is seen without words.

## 2026-12-31 — #259: read the shore in one still
- Time: ~45 min including the inherited investigation.
- Iterations: contour overlays, matched rule-on/off surfaces, shared-scale cuts, shoreline and level marks.
- What was done: joined the headland relief and the two profiles. Showed the Lituya depth range along
  and across shore over equal distances. Clipped the lowered water plane to the TIN at 120 ft.
- What was unexpected: on 57 paired NOAA exports, the median cell's 99th-percentile depth change
  was 0.215 m and the largest cell's was 2.794 m. The Lituya pair measured 0.523 m at that percentile.
  These figures use wet vertices matched within 0.05 m in XY. The directional comparison uses the
  resulting surface to explain the geometry. Switching P8 off at the shown transects changes depth by
  at most 0.85 ft on the 161 TIN samples per leg.

- Follow-up on #317: paired seabed rulers replaced the curtains. Both shore transects snap to NOAA
  soundings and follow equal-length polylines. The byte-identical P8-on export confirms that the
  supplied Lituya v317 input matches the scratch build. Disabling P8 in that build restores the
  360 ft loop in the methods-sheet crop at easting 3800 m and northing 5490 m.

- Final P8 frame: the two halves use a locked camera over the same Lituya crop. The 360 ft loop
  encloses no NOAA sounding. The red contour is the exact P8-off cut from the paired export.

## 2026-12-31 — #259: the fourth storyboard of the navigation film, 22 frames
- Time: ~1 day with the child threads.
- Iterations: one per comment of the author; three of them led back to the engine or to the must-have list.
- What was done: one real departure from a berth carries the film; the chart and the rebuilt seabed answer the same ship at the same tide.
- What was unexpected: the port shot had been lost because the list of obligatory shots was made from the methods, not from the author's words.
- Main takeaway in plain words: every wish of the author gets a row in MUST_HAVE.md the day it is said.

## 2026-12-31 — #259: navigation animatic and motion plan
- Time: ~30 min through the gate checks.
- Iterations: voice and timing against the accepted 22 stills, a reordered edit on the author's coherence direction, then sound and transition checks.
- What was done: retitled the storyboard and followed one Cooper River departure through the evidence. Recorded the draft locally, built the 30 fps edit and measured individual GPU stills for the motion plan.
- What was unexpected: the datum water render took 57.88 s under load, against 21.02 s at the 120 ft cut. A locked bridge between those stills gives a readable draft before the intermediate TIN slices are built.
- Main takeaway in plain words: the film can keep one question alive through a change of coast by carrying a chart mark, section line or depth test into the next scene.

## 2026-12-31 — #259: the animatic told as one story
- Time: ~1 h after the first edit.
- Iterations: two texts of the voice.
- What was done: one question about one ship from the first frame to the last; the answer at the bend comes after the methods.
- What was unexpected: a rule on sentence length, meant to help the ear, turned the story into captions.
- Main takeaway in plain words: read the voice alone, without the pictures; if it is not a story there, it is not a story.

## 2026-12-31 — #259: show what Leadline is
- Time: ~15 min through the gate checks.
- Iterations: locked chart and output comparison, four-view summary, local pronunciation and pause checks.
- What was done: introduced Leadline before the Alaska example and closed with its four outputs at the home bend. Preserved the author’s takes outside the seven changed or added scenes.
- What was unexpected: staying on the chart camera let the gold sounding and contour coordinates agree across the product divider.
- Main takeaway in plain words: the departure gives the viewer a reason to care, and the two new cards show what comes in and what they can use.
- Follow-up (~2 min before hooks): rerecorded the Lituya shelf take with “drops” and verified that sentence on the encoded soundtrack with local Whisper. The video stream and shot timings were preserved.

## 2027-01-01 — #259: deliver the moving navigation film
- Time: ~55 min through the render, local readback and review.
- Iterations: locked the product wording, rebuilt the animatic, then reviewed half-size drafts and the full-size film.
- What was done: timed the wipes and AIS emphasis to the narration, solved the sheet states, sliced the existing TIN for each water level and raised the bows with the tide. Reviewed every shot and transition.
- What was unexpected: lettering baked into the maps overlapped during dissolves. Separate chart-mark and title layers kept the numbers legible during the picture changes.
- Main takeaway in plain words: a moving waterline can show the depth of a contour directly, with the same charted marks in view throughout.

## 2027-01-01 — #319: advisory ENC contour export

- Time: about 30 min through the chart readback, plus integration checks.
- Iterations: base-cell records and catalogue bindings, then external readback
  of curve endpoints and validator checks on both NOAA cells.
- The independent readback covered 197,451 noncollapsed edges, with depths
  and WGS84 coordinates equal at the transport precision. The S-158 report
  identified the requirements that apply to a full navigation chart.

## 2027-01-01 — #316 the headland rule reads a shape, hold-out of #314 and #316
- Time: about 5 hours, most of it the hold-out on a busy machine
- Iterations: one reading of the bend, one gate of five variants, one repeat on the newer master
- What was done: the rule now measures the turn of an isobath one strip width along the line. The gate of #161 was run for it and, late, for #314.
- Where we got stuck / what was unexpected: every solve starts eight threads, so eight cells at once stood in each other's way; held to two cores
  each they ran several times faster. #314 is level; the two charts that look worse since #280 were so before it (#321).
- Main takeaway in plain words: the rule helps a little, and it helps more when it looks at the headland and not at a corner.

## 2027-01-01 — #320: native S-57 and two independent chart portrayals

- Time: about 15 minutes through export, viewer trials and readback, plus integration checks.
- Iterations: native chain-node records, independent readback, fixed-camera load/unload, and a filename control.
- Following the rebase onto #316, the S-57 comparison preserved all 197,561 noncollapsed edges on the two NOAA inputs. The refreshed S-101 comparison matched all 138,863 edges on Cooper River. EncDotNet overlays and dashes after the NOAA conversion. OpenCPN's regular quilt selects one chart at the bend, and its special filename overlay path leaves the computed lines solid.

## 2026-12-31 — #322: native OpenCPN overlay

- Time: about 12 minutes through the profile change, two real-cell readbacks
  and the viewer controls, plus integration checks.
- Iterations: confirm Inland A and L in the specifications, inspect stock
  portrayal, change quality only, then remove the source sand-wave area.
- The real exported A cell overlays NOAA. The calculated curves remain solid
  because OpenCPN's line portrayal drops spatial quality.

## 2027-01-01 — #259 gate 6 motion revision
- Time: about 45 minutes
- Iterations: half-size cut, corrections from its strips, final render and readback
- What was done: separated chart data, fills, profiles, tracks and labels. Bound their appearances to the words and kept the accepted cards at the end of each shot.
- Where we got stuck / what was unexpected: some shots had too little time to hold their last picture. Adjusting the silence at the joins kept every spoken sample and brought the longest pause below 1.5 s.
- Main takeaway in plain words: the scene reads with the sound off when the thing being described is built in view.

## 2026-12-31 — #259 gate 6 review cut with OpenCPN

- Time: about 35 minutes through the final edit and checks, plus integration.
- Iterations: half-size revisions, 4 fps strips, native OpenCPN switches, final encode and pixel readback.
- What was done: tied moving marks to their final layers and added a live chart viewer comparison from the 3 ft export.
- Main takeaway in plain words: the same mark is revealed in place and held there through the cut.

## 2026-12-31 — #259 final picture review

- Time: about 17 minutes through render and inspection, plus integration.
- Iterations: half-size comparison, native OpenCPN recapture, full-size checks at the requested times.
- What was done: corrected the shallow-area colour, shared the creek mask, kept chart annotations through the strait cut, and gave the closing comparisons time to read.
- Verification: the architecture gate passed on the entire Git index after excluding the local Blender installation by using its existing staged mode.

## 2027-01-02 — #259 navigation film made again as one connected story

- Time: about an hour and a half, most of it rendering.
- Iterations: scenario agreed first, then one 3D world for all places, twelve scenes, two corrected takes after the full viewing.
- What was done: the flat chart and the relief are one mesh, so the chart tilts into the seabed without a cut; charted numbers are followed through a scene and no longer blink.
- What was unexpected: the camera made a full extra turn because 354 degrees was followed by 2; it was seen only when the whole film was watched. The input folder disappeared with a deleted worktree during the last renders.
- Main takeaway in plain words: watch the whole film before showing it, and keep the inputs next to the frames.

## 2027-01-02 — #259 navigation film around the question "when can I leave?"

- Time: about two hours from the author's review to the film, most of it rendering.
- Iterations: stills first; the under-keel clearance was drawn again after the author's remark; then one render and one full check.
- What was done: added the tide and under-keel clearance scenes, put the ship on the water level, and made the sections stand still while the front part fades.
- What was unexpected: a cut hull seen close up is not read as a ship. The handbooks show the whole ship from ahead.
- Main takeaway in plain words: look at how the trade draws a thing before drawing it.

## 2027-01-02 — #259 the full check, the name of the seabed, the engineering assignment

- What was done: `scripts/check.sh` takes 40 s after a commit instead of 4 min 38 s and still checks every file; the film says "Leadline seabed"; the engineering film has a new screenplay.
- What was unexpected: the commit description was passed to every source file, so each commit rebuilt and rechecked the whole project.
- Main takeaway in plain words: when a small project is slow, look first for work that is repeated without a reason.
