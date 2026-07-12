# ALGO_WIKI — algorithms we know: applicability verdicts and our adaptations

The project's algorithm knowledge base ("LLM wiki"). One entry per algorithm/method family:
where it comes from, whether it applies to THIS task (TIN-only, sparse-chart input, exact
predicates), and — the part no paper can give us — **how we modified it and which
measurement forced the modification**. Read this before implementing or re-researching
anything: if an entry exists, do not re-derive the verdict.

Maintenance rules:
- An entry changes only when a **check sounding** (tool-printed numbers) changes the verdict —
  cite the task/section holding the numbers.
- Every entry has: source (pointer to `docs/refs/README.md` / digest for full cites), verdict,
  our adaptation + the measurement that drove it, code/task pointers, its check sounding.
- New literature → digest in `docs/refs/` first (page-anchored, REFERENCE ONLY), then an
  entry here with the verdict. Theory details live in `GEOMORPHOLOGY_METHODS.md` (§ refs
  below); rulings in `DECISIONS.md`. This file holds the *judgment layer*, not the theory.

Verdicts: **PRODUCTION** (in the pipeline) · **ADOPTED-ADAPTED** (ours differs from the paper,
reason recorded) · **CONCEPT-SHELF** (transferable idea, not yet used) · **CROSS-CHECK-ONLY** ·
**REJECTED** (measured reason) · **PLANNED**.

| Algorithm | Source (short) | Verdict | Key modification |
|---|---|---|---|
| Contour medial-axis skeleton + MAT depth | Thibault-Gold 2000 | ADOPTED-ADAPTED | depth deferred to a later pass |
| ANUDEM drainage enforcement | Hutchinson 1989 | ADOPTED-ADAPTED | carve-only, fill forbidden; bracket clamp |
| Morse-Smale separatrices + persistence | Bremer 2004 et al. | ADOPTED-ADAPTED | merge-tree main-stem per branch |
| Per-face plan-curvature Channel/Ridge | Wood 1996 | REJECTED (as definition) | demoted to areal background |
| Slope-area channel initiation | Montgomery-Dietrich 1992 | CROSS-CHECK-ONLY | no-discharge reinterpretation |
| Anisotropic MLS C0 estimator | steered MLS (see §7) | PRODUCTION (case-1) | hScale; clamp; provenance rules |
| D8-LTD transverse-deviation tracing | Orlandini 2003/2009 | CONCEPT-SHELF (#118) | — |
| Global geodesic channel (GeoNet) | Passalacqua 2010 | CONCEPT-SHELF (#118) | — |
| LANDMARK topological assembly | Moretti-Orlandini 2023 | CONCEPT-SHELF (#118) | — |
| Convergence-threshold thalwegs | Thommeret 2010 | CONCEPT-SHELF (#118) | — |
| Perona-Malik pre-smoothing | via GeoNet | REJECTED (pipeline op) | — |
| HSS-2003 shortest-distance profile | Hormann-Spinello-Schröder 2003 | ADOPT-AS-PRIOR (between contours); REJECTED as sounding-blind composite | soundings stay first-class anchors |
| Contour correspondence + slope-line profiles | Hormann 2003 + | PLANNED (092/091) | — |

## Contour medial-axis skeleton + MAT constant-slope depth
Source: Thibault-Gold 2000, Dakowicz-Gold 2002, Aumann-Ebner-Tang 1991 (GEOMORPHOLOGY_METHODS §6;
DECISIONS 2026-06-23). Verdict: **ADOPTED-ADAPTED** — the case-2 line-laying primary.
- Paper: thalweg prior = Voronoi medial axis of contours; depth at a skeleton point =
  level ± r·s (empty-circle radius × slope, Blum MAT).
- Our adaptations: (1) TIN-native — skeleton read off our own Delaunay, no raster
  (`src/geomorph/skeleton.cpp`, commit a3e4333, 5 tests, `z_thalweg` /view layer);
  (2) **depth deferred** (author steer 2026-07-06, #118): the MAT formula becomes the PRIOR of
  a later depth pass over the finished line, never computed at trace time — matches all five
  digested papers, which keep z untouched along traced lines; (3) deep-bias sounding anchor
  overrides both position and depth (may exit bracket — measured data, DECISIONS).
- **Parallel-boundary corollary (author, 2026-07-06):** in a corridor between near-parallel
  same-level boundaries, r is ~constant along the axis, so the MAT prior yields a **leveled
  bed automatically** — the dredged-channel look is a consequence of the cited prior, not an
  extra assumption. (Forcing MORE flatness than the prior + soundings give = still a STOP.)
- Check sounding: skeleton layer in /view; #118 per-point table once insertion lands.

## ANUDEM drainage enforcement (descending chains)
Source: Hutchinson 1989 / Hutchinson-Xu-Stein 2011 + ESRI public description (029;
GEOMORPHOLOGY_METHODS §6.4). Verdict: **ADOPTED-ADAPTED** (`src/geomorph/carve.{h,cpp}`).
- Paper: remove spurious pits by enforcing monotone descent along stream lines; his stream
  lines carry NO elevations of their own — the published precedent for geometry-first/depth-later.
- Our adaptations, all bathymetry-driven: (1) **fill forbidden** — filling raises the bed
  (shallows), anti-conservative for a nautical surface (sign flip vs land hydrology);
  (2) carved depth clamped to the chart DEPARE bracket; (3) originals zero-tolerance — only
  inserted Steiner vertices are lowered; (4) exact-predicate insertion, no constructed
  intersections. Practice: commits b8e22ba+f9d47d4 — 2 Steiner vertices bypass a false
  barrier, monotonicity violations 1→0 on analytic.
- Check sounding: carve tests (monotonicity, bracket, originals-exact, determinism) + carve gate profile.

## Morse-Smale separatrices + persistence cancellation
Source: Maxwell 1870; Edelsbrunner-Harer-Zomorodian 2003; Bremer et al. 2004 (#108).
Verdict: **ADOPTED-ADAPTED** (`persistentNetwork` in `src/geomorph/thalweg.{h,cpp}`, uncommitted).
- Paper: thalwegs = descending separatrices saddle→pit; simplify by persistence pairs.
- Measured modification (#108 commit 1): per-arc filters (terminal persistence, arc span) do
  NOT collapse counts — many cols pour into one deep basin (565 arcs @7m). The working
  primitive: **one main-stem arc (deepest col→pit) per significant merge-tree branch** —
  US3AK1DM raw 1756 → 29 arcs; analytic ridges restored (2 vs 0 under drainage-area pruning).
- Known limitation (measured): main stems are SHORT on rough seabed (median 4 vertices) —
  steepest descent hits the nearest local pit; longer thalwegs need carve breaching → #118.
- Check sounding: thalweg_render DIAG line + classifier census in emitClassifierScene; /view gate.

## Per-face plan-curvature Channel/Ridge (corridor classifier)
Source: Wood 1996 (#108 "Literature verdict"). Verdict: **REJECTED as channel definition** —
kept only as areal background (Slope/Flat) weight.
- Measured: US3AK1DM census 4541 Channel faces (6.9%), 75% of components ≤3 faces — scatter,
  not channels. Literature concurs verbatim (Wood's own "interlaced channels and ridges";
  Passalacqua on noisy 2nd differences; Tarboton on no-physical-basis local operators).
- Lesson recorded: local curvature answers "does this section look concave", never "is a
  connected valley here". The #103 coherence filter was a symptom patch — being removed with
  the network wiring (#108 commit 3).

## Slope-area channel initiation
Source: Montgomery-Dietrich 1992 (027, `channel_init`). Verdict: **CROSS-CHECK-ONLY**.
- Underwater there is no precipitation: accumulation ≠ discharge; slope-area thresholds lose
  their physical meaning and the method degrades on sparse-contour input (JOURNEY §54).
  Census 310 faces (0.5%) — used as an independent connectivity check against Morse/skeleton,
  never as the channel definition.

## Anisotropic MLS C0 estimator (case-1 slopes)
Source: steered quadratic MLS over k-ring stencils (GEOMORPHOLOGY_METHODS §7/§9; DECISIONS
030 stop-flag). Verdict: **PRODUCTION — case-1 only** (`src/interpolate/aniso_estimator.cpp`).
- #117 measured its true mechanics (full tables in `backlog/wip/117_*.md`; consolidated in
  `docs/HANDOFF_GEOMORPH.md`): k-ring clamp starvation; bandwidth ≈ feature width → window
  smearing (hScale 0.35 → 49.5% flank closure, plateau ~50% = model ceiling); Steiner-z
  stencil poisoning (→ #115 provenance); case-1/case-2 contract — NO insertion on flats.
- **#123 per-point battery (v2 verified scene, 22 stratified points, 2026-07-11) sharpened the
  loss mechanism:** the field LOSES to naive on the sounding-free Dean strip (mean|err| 0.23 vs
  0.10 — deepens a near-exact naive) and on the bank flank (0.34 vs 0.22, 7/8 points) — the
  window fit follows whatever dominates its h (now printed per corner: 47–245 m vs feature
  70–140 m): large-scale trend or the contour-chain level; a lone crest sounding is outvoted
  ~200:1. **Coherence gates by gradient-DIRECTION consistency and is 1.00 exactly where the fit
  is wrong** — the built-in confidence cannot catch model inadequacy. Cell-declustered weights
  (Journel 1983; `AnisoParams::declusterStencil`, default OFF) tested as the fix: MIXED —
  mean-level wins on two strata, but worst case flips to a crest-dive (−0.75 vs naive +0.39)
  — on single-sided strips both weightings fail in opposite directions; wrong MODEL, not wrong
  weights. **FIX FOUND (`ZRule::Case1`, MEASURED WIN 2026-07-12):** the composite that beats naive on
  every stratum is the wiki's own prescribed shape — HSS between-contour prior EXCEPT where a
  cartographic sounding in q's k-ring pokes shallower than the prior (a shoal the two bounding
  contours cannot express → naive, which carries the sounding node). Round-3 battery mean|err|:
  case1 0.320 vs naive 0.498 (−36%), every stratum ≤ naive, worst-case non-wall −74%. **Full-field
  eye (`tools/case1_field`, 2026-07-12) then caught what the 22-point sample hid:** a +2.27 m
  (12 m absolute) tail on the dredged-channel wall, where a coarse-TIN triangle bridges shore→channel
  and HSS undershoots the incision. Fixed by `faceEscapesStrip` (HSS's between-[l1,l2] premise voids
  where the face has a corner outside its strip → naive): channel worstRegr +2.27→+0.85, whole-field
  case1 0.307 vs naive 0.361 (−15%), battery win intact. Residual 277 nodes worst +0.85 = HSS
  undershooting Dean convexity (known, mild). Caveat (next gate): measured on the v2 recoverable
  fixture only; real-chart dense soundings may collapse case1→naive (conservative, never worse).
  Numbers: `backlog/wip/123_*.md`; gates `gates/123_point_lab_GALLERY.md`.
- Replacement path for slopes: 092 correspondence + 091 profiles; bandwidth v2 = hLocal from
  correspondence spacing (plumbed, empty).
- Check sounding: `upscale_lab --spots / --tune / --real` (baselines 49.5/22.0/27.3 @ k2 h0.35);
  per-point: the #123 battery (`point_lab v2 --at … --z geo [--decluster]`).

## Face-switched MLS field as a RAW READ surface (marched/displayed)
Source: our own read path — `geomorphDepthAt` (src/stage4.cpp) switches branches per face
(flat-silence / slope corrections / wall reads); `sampledSubTin` marches it on per-face lattices.
Verdict: **REJECTED as the raw marched/displayed surface** (isobath eye, 2026-07-11): mid-level
isobaths shatter into 235–327 components vs truth's 2–5, noise islands 210–276, mean turn 15–20°
vs ~1°, length inflated ~2× — branch C0 steps surface as cartographic confetti a cartographer
rejects on sight. Aggregate RMSE hid this for weeks. The FIELD itself as a per-point corrector is
NOT rejected — it is under per-point adjudication (#122 microscope ladder L1–L4); the insertion
path (P1 centroids) is measured-good (#117: closure −8.64%→+2.78%, dihedral 9.82°→4.01°).
Do not retry the raw read as a product surface unless: (a) field continuity is enforced
independently of face classification, AND (b) the isobath component/turn gate (isoStats,
`src/validate/iso_eye.h`) is part of the промер. Check sounding: `isobath_gate v1|v2` G-family
rows; numbers recorded in `gates/isobath_eye_GALLERY.md`.

## Bed-line trace rules — concept shelf for #118
Source digests (page-anchored): `docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md`. All four are
RASTER implementations; the transferable concepts are recorded there in one line each:
- **D8-LTD** (Orlandini 2003/2009): pick each step minimizing |signed accumulated transverse
  deviation| from the ideal ray; junction rule = area-weighted average of upstream deviations.
- **Global geodesic** (GeoNet): line = global min of integral cost between fixed endpoints —
  global optimization is what kills zigzag; eikonal solvers exist for triangulated surfaces.
- **LANDMARK**: forced trees via saddle-splitting; elevation-ordered FIFO processing (their
  determinism = our determinism canon); ARL rejunction test for saddles.
- **Thommeret**: null-model (mean−2σ on simulated noise) significance threshold; drop
  segments < 2× resolution.
Verdict: **CONCEPT-SHELF** — none used yet; #118 picks ONE anti-jag rule and adapts it
TIN-natively with a per-point check sounding. Common finding across all four + GeoNet:
**no post-hoc polyline smoothing exists in this literature; prevention happens at trace time.**

## Perona-Malik nonlinear diffusion (pre-smoothing)
Source: via GeoNet §2.1. Verdict: **REJECTED as a pipeline operation** — it modifies the
surface (resamples the chart), violating TIN-only/originals-immutable (CLAUDE.md §2). Legal
only inside the synthetic-chart FABRICATION step (DECISIONS 2026-06-27 phase boundary) if
ever needed there. Recorded so nobody re-proposes it as "denoising".

## Contour correspondence + slope-line profiles (case-1 replacement)
Source: Hormann-Spinello-Schröder 2003; Christiansen-Sederberg 1978; Fuchs-Kedem-Uselton
1977; Gale-Shapley 1962; Dakowicz-Gold 2003 (092 file, DECISIONS 2026-06-27). Verdict:
**PLANNED — running** (092 protocol; 091 spike MEASURED 2026-07-11, see next section).
Bandwidth v2 measured and KILLED 2026-07-11 (optima 0.25-1.00 across charts, no universal
fraction — JOURNEY); the correspondence layer itself stands (091 profiles, hLocal plumbing kept).

## HSS-2003 shortest-distance profile (091 spike — the case-1 between-contour BASE)
Source: Hormann-Spinello-Schröder 2003 (full local digest: docs/refs/HORMANN_2003_PROFILE_DIGEST.md,
PDF in data/refs, read 2026-07-11). Verdict: **ADOPT-AS-PRIOR / REJECTED-AS-COMPOSITE** —
adopt eq. 2/4/5 as the BETWEEN-CONTOURS base surface on generalized (chart-realistic) input;
NEVER as a replacement for sounding anchoring.
- Промер FOR (full-field truth walk, lab --density, formula@sub = same-subset fair rows):
  086-thinned 5 m chart — horm-C1 beats the production estimator in EVERY region (channel
  mean|err| 1.138 vs 1.658, bank 1.590 vs 1.792, slope 1.406 vs 1.569); 2.5 m thinned — channel
  0.749 vs 0.864, slope 0.611 vs 0.921 (bank −8% the one loss); ladder 2.5 raw channel 0.407 vs
  0.726. The 091 task's own kill criterion (lower per-region error on 086 mode) PASSED.
- Промер AGAINST (held-out-sounding CV on real ENC): composite "horm where strip bounded, geomorph
  elsewhere" LOSES badly — US5CA13M −37%, US4AK3DA −16%, US5NY1CM −81% (vs geomorph +4.8/+2.0/+4.5).
  Mechanism, not noise: held-out soundings sit at cartographic EXTREMA; a between-contour profile
  is bounded by the strip bracket BY CONSTRUCTION and cannot predict the very excursions soundings
  encode; the HSS model contains no soundings at all (paper assumption).
- WHY/ЗАЧЕМ (production shape that follows): use HSS as the replacement for the P1 sag BETWEEN
  contours where no sounding influence reaches (the v2 fixture's sounding-free Dean strip is its
  exact home — naive bows those isobaths tens of meters, isobath-eye 2026-07-11), keep 042-style
  sounding anchoring on top, and judge with the isobath eye + full-field промеры, not held-out CV
  alone (CV-at-soundings measures anchor prediction, not base-surface quality).
- Kept out (with reasons): Laplace interior-slope solve (fixes C0 cracks at medial axes, not
  accuracy — revisit at productization for the isobath eye's sake); paper's summit/pit s=1
  headroom (unbounded — leadline's chart-bracket semantics own that); raw-5m-scene regression is
  expected and acceptable (that vertex density does not exist on real charts — same lesson as
  hLocal v2).
- Next промер before production: verif_gate nearshore strip with an HSS column (expect the bow
  gone and convexity partially recovered via eq. 5 slopes); wrinkle gauge + isobath-eye confetti
  not worse after integration.
