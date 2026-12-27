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
| Strip Hormann densification #146/#147 | Hormann-Spinello-Schröder 2003 + strip relaxation | EXPERIMENTAL OPT-IN ONLY | corpus-worse as default (1.050); best knobs corpus-neutral (1.003) |
| Greedy edge-split + immediate local relaxation | local angular defect / DT edge split | REOPENED 2026-12-14 (insert → local repair → local relax is the fixed surface model, BRIEF §1.1) | old REJECTED rested on Band-5 RMSE only (geomean 1.0010), which is a guard; no shape verdict exists yet |
| Mean-value elastic in the in-loop relaxation (#203) | Floater 2003 (mean value coordinates) | ADOPTED-ADAPTED; inverse distance kept as the barrier fallback | linear precision (`sum w_j (p_j-p_i)=0`) is what a weighted average needs to reproduce a plane; `1/d` only has it on a symmetric ring. GR4APP12 hidden 100 m: `unexc50 17→6`, `maxUnexc10 145.3°→87.7°`, clamps `4.56M→2.60M`, max shift `180.9→63.4 m`. Negative: the opt-in damped biharmonic correction is `O(h^2 k^2)` of the harmonic term and cannot carry a slope |
| Canonical insertion scheduler (#153): living candidates on a live CDT | Lawson 1977; Sloan 1993; Lee–Lin 1986 | ADOPTED-ADAPTED as infrastructure, out of the default | benefit = isobath-error area removed; P1 coarse faces benefit 0; ears first by defect |
| Powell-Sabin C1 quadratic | Powell-Sabin 1977 | REJECTED, implementation deleted | no callers; measured crease 7.4° vs P1 0.6° |
| Contour correspondence + slope-line profiles | Hormann 2003 + | PLANNED (092/091) | — |
| Self-similar between-contour shape transfer | Mandelbrot/Turcotte self-affinity (as premise) | REJECTED on real charts (#127) | the "learnable shape" is a censoring artifact |
| Exemplar/fractal SHAPE or ROUGHNESS transfer | Jacquin 1992, Glasner 2009, Argudo 2018, Marcotte-Allard 2018 | REJECTED for accuracy (#127b, literature) | measured 2-3x worse than bicubic; +roughness = 2σ²_k by theorem |
| Cross scale-band prior transfer (band5→band3) | IHO S-4/S-67 ladder; Skopeliti 2020/2021 | CLOSED for this corpus (#127b, measured) | subset промер: coastal & harbour soundings over DISJOINT water (0-1 of 2804 inside); no adjacent-band cells share water |
| Better vertex normals/derivatives for CT | Renka-Cline 1984 oracle; Stead 1984 | CEILING-BOUNDED by the oracle, but the "already correct" half is **RETRACTED** (#127b, re-measured 2026-07-18) | oracle ceiling was measured where gradients are already reasonable; OUR regime is collapse (ratio 0.01), so it is NOT established here and must not be cited against pursuing better normals ([[cited-is-not-fitting]]). The claim "normals are already median-correct" was measured against a DENSE TIN OF THE SAME CHART, which shares the defect: vs real EMODnet DTMs the normals are drastically too flat — measured on **60 real tiles**: ratio median **0.01** (max 0.12, ZERO tiles reach 0.5), angle median 15.9°, collapse median 33% (max 90%). Seabed slope varies 161× across those tiles while the spline's varies 10.7× (corr +0.31): the gradient is set by contour geometry, not terrain steepness. The gap does NOT close at coarser truth scales (122 m→3.9 km). Mechanism = flat-triangle/terracing on contour-derived TINs (Ware 1998). Промер: `normal_gap <chart> --dtm <grid>` |
| Flat-triangle / terracing gradient collapse on contour TINs | Ware 1998 (TIN_INTERPOLATION_SMOOTHNESS_DIGEST §) | CONFIRMED ON OUR DATA (#127b, 2026-07-18) | a contour vertex whose TIN neighbours all sit on the same isobath has no cross-contour information, so its estimated gradient collapses to ~0; median 33% of sloping-seabed vertices affected across 60 real tiles (max 90%). Explains why ct tracks naive closely (`curvature_gate`): CT with collapsed gradients degenerates toward the linear surface. **This is the live lead the transfer arc left behind.** Where the fix lives is MEASURED (57 tiles): reading HSS's own d1/d2 as a DIRECTION (shallow rung → deep rung) gives 29.0° median to the true seabed gradient on the collapsed population (70 680 vertices, beats random on 56/57 tiles, under 45° on 39), where `vgrad` gives no direction at all. NOT a replacement — `vgrad` wins where it survives (15.4° vs 17.4°, cross ahead on only 14/57). Shape of the fix = **fallback on collapsed vertices**; the deficit is LOCAL, nothing imported. Промер: `normal_gap <chart> --dtm <grid>` |
| Statistic (covariance/anisotropy) transfer | Goff-Jordan 1988; Mardia 1996 | OPEN-WEAK (#127b) | no single seafloor H; params are abyssal-hill not harbour |
| Wider derivative support for the insertion spline (integration scale ρ) | Weickert 1999 struct-tensor; Jones-Durand-Desbrun 2003; Stead 1984 | PLANNED (#138, v2 only) | anisotropic/breakline-guarded widening only; isotropic predicted to smear (#117/#127b) |
| Sum-rule fusion of independent per-face classifiers (soft labels) | Kittler 1998; Fisher-Wood-Cheng 2004; Burrough 2000 | PLANNED (#143) | current classifyAll veto = the product-rule pathology; witnesses emit [0,1] memberships, weighted SUM fuses, winning score = the face's classification weight (feeds BRIEF §0.5 confidence) |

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

## Cross-profile channel recognizer (rim-pair bankfull + point-orientation linking) — #142
Source: HydXS/bankfull family (Garber 2024 WRR; MDPI IJGI 2019), Steger 1998 TPAMI (line points
with orientation + linking), submarine cross-section practice (Geosphere 2018; Marine Geology
2024), V-BET/MRVBF for the corridor-as-area; digest: docs/refs/CHANNEL_CROSS_PROFILE_DIGEST.md.
Verdict: **ADOPT as THE channel recognizer** (author steer 2026-07-18, #140 acceptance).
- Shape: per cross-profile of the TIN (baryDepth transects, no raster), detect a deepening whose
  two banks rise to ~equal height (bankfull rim pair; HydXS argmax hydraulic-depth is the
  published objective) → that profile yields a channel POINT + ORIENTATION (profile normal);
  refine orientation by the bounding isobath edge directions; greedily chain proven profiles
  into a centerline inside the bounding isobaths (Steger's detect-then-link template); mark the
  crossed/contained faces Channel.
- Why now: #140 промер showed the per-face corridor operator DOES fire on the cut (38/63) but
  `classifyAll` and the #108 network CONTRADICT each other and the demotion erases the correct
  answers — an architecture defect (two independent authorities for one label). The recognizer
  replaces that arbitration: one authority, evidence = the profile chain itself.
- Relation to neighbors: does NOT reopen Wood-1996-as-definition (still rejected — this is not a
  per-face curvature test); does NOT depend on the contour medial axis or `thalwegFromChart`
  (#141 CDT bug stays parked); geomorphons lineage notes our corridor probe is already the local
  half — the rim-EQUALITY test and the LINKING stage are what it lacked.
- Adaptations, промер-driven (#142 lab, 2026-07-18; instrument `tools/channel_profile_lab.cpp`):
  - **Rim ≠ arm minimum.** The fluvial "bank crest" does not exist on a dredged trapezoid cut
    into a monotone shelf (no levee): shoulder-as-whole-arm-minimum was measured unsatisfiable by
    construction (0/33 stations, all clipped). Use the HydXS argmax level as the rim and take
    per-arm rim levels from a BOUNDED window (30 m) beyond each spill crossing.
  - **Orientation from the profile, isobaths only refine.** A radius-mean of ALL constrained
    edges is hijacked by the coastline at a harbour mouth (measured: 10° across a ~59° channel).
    Scan axial directions at the seed, keep the passing profile's normal; when refining by
    isobath edges, depth-filter them to the profile's own (spill, bed) window.
  - **Rim equality is slope-relative.** An oblique channel's TRUE rims differ across the ambient
    depth gradient (Dean shelf: up to ~2 m on v2), so fixed rimTol conflates terrain anisotropy
    with asymmetry; v2 passes at rimTol=2.0, a v3 should detrend rims by the local ambient.
  - **Endpoint overshoots on a sparse-contour TIN.** The interpolated mesh keeps drawing a
    rim-pair deepening 1-2 steps past the real channel end (accepted cuts 1.9-2.5 there) — the
    recognizer's stop rule cannot fix this chart-only; the principled endpoint is maintained-depth
    evidence from fairway soundings (#139 lane). Result on v2: 22/22 axis faces covered, 0
    off-axis, A==B blocked only by that 2-face overshoot tail.
- **Framing superseded by #143 (author steer, same day):** not "one authority" — the recognizer
  becomes the STRONGEST WITNESS for Channel inside a sum-rule fusion of independent per-face
  classifiers (see the next entry); no witness vetoes another.

## Per-face soft classification + sum-rule fusion (replaces the classifyAll arbitration) — #143
Source: Kittler-Hatef-Duin-Matas 1998 (TPAMI 20(3), sum vs product rules), Fisher-Wood-Cheng 2004
(multi-scale fuzzy membership — already the `bankMembershipAt` precedent in curvature.cpp),
Burrough-van Gaans-MacMillan 2000, MacMillan 2000 (fuzzy heuristic landform rules); score
normalization: Tulyakov review. Digest: docs/refs/CLASSIFIER_FUSION_SOFT_LABELS_DIGEST.md.
Verdict: **ADOPT — measured working in lab (#143 L0/L1, 2026-07-19); L2 production rewiring is a
separate task.** `tools/fusion_lab.cpp` (chain mechanism shared via `src/validate/profile_chain.{h,cpp}`).
- Measured (v2, 108-cell sweep): best cell (weightNetwork=0.5, weightChain=2.0, theta=1.0) reaches
  falsePosSuppressed=12/13, axisCovered=22/22, newChannelOutsideFamily=4 — vs production
  `classifyAll`'s 0/63 family Channel + 13/13 false positives kept. All four residual faces are
  attributed: one is a DoD self-contradiction (face 105 ∈ setA but centroid-cat bank — the промер's
  two counters quote different populations, `F POPCHECK setAInFamily=21/22`), two are the #142
  endpoint-overshoot faces beyond yEnd (#139-lane), one is the sub-coast cut notch (categorizer
  domain edge). Zero failures attributable to the fusion rule itself.
- Adaptation notes for L2: (1) the network witness's flat-1.0 fallback (no per-path persistence
  exposed) is what pins low-theta cells at 0/13 suppression — expose persistence from
  `persistentNetwork` and grade it; (2) the identity промер must name ONE population
  (line-crossing OR centroid-category), not a conjunction over two.
- The measured defect in fusion terms: `classifyAll`'s network-first veto + demotion IS a
  degenerate PRODUCT rule over hard 0/1 labels — one witness's zero annihilates another's
  confident one, which is precisely the product rule's known pathology (Kittler). The literature
  fix: independent witnesses emit per-face per-label memberships in [0,1]; a weighted SUM fuses
  them; the winning score is the face's classification WEIGHT (the author's «вес классификации»),
  and it feeds the BRIEF §0.5 confidence field — disagreement lowers confidence instead of
  silently erasing a label.
- Witnesses (all existing mechanisms, repackaged; each = one file + one registration line,
  Open/Closed): corridor operator (membership from its own closure stats/kc), #108 persistence
  network (weight = normalized path persistence; no veto), #142 cross-profile chain (membership
  from profile quality: cut, rim agreement), flood-flat pocket class (Flat/Pit context),
  `featureSupported` (a multiplicative confidence DISCOUNT, not a veto — removes the second
  silent veto too).
- Known hard part (Tulyakov): heterogeneous score calibration — memberships must be normalized
  per witness on MEASURED v2 distributions (lab table first), not guessed.
- Промер: v2 confusion — Channel row concentrated on channel-family (the 13 bank/escarpment false
  positives below threshold, the #142 axis faces recovered); v1 + real-chart census regression;
  z-outputs byte-identical (labels are a classification layer, never depth).
Source: Montgomery-Dietrich 1992 (027, `channel_init`). Verdict: **CROSS-CHECK-ONLY**.
- Underwater there is no precipitation: accumulation ≠ discharge; slope-area thresholds lose
  their physical meaning and the method degrades on sparse-contour input (JOURNEY §54).
  Census 310 faces (0.5%) — used as an independent connectivity check against Morse/skeleton,
  never as the channel definition.

## Anisotropic MLS C0 estimator (case-1 slopes)
Source: steered quadratic MLS over k-ring stencils (GEOMORPHOLOGY_METHODS §7/§9; DECISIONS
030 stop-flag). Verdict: **PRODUCTION — case-1 only** (`src/interpolate/aniso_estimator.cpp`).
- #117 measured its true mechanics (full tables in `backlog/completed/117_*.md`; consolidated in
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
  Numbers: `backlog/completed/123_*.md`; gates `gates/123_point_lab_GALLERY.md`.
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

## Strip Hormann densification (#146/#147)

`strip_refine` inserts free Steiner vertices between adjacent charted rungs with Hormann/HSS strip
heights; `strip_relax` moves only inserted vertices toward soundings under hard bracket and barrier
constraints. It remains an experimental opt-in because the corpus verdict is negative as a default
(15-pair geomean 1.050) and only neutral in its best measured knob combination (1.003). Keep it as the
measured strip baseline, not as evidence for enabling insertion by default.

## Greedy edge-split + immediate local relaxation

**Reopened 2026-12-14 (DECISIONS).** Insert one point → local repair → local relaxation is now the fixed
surface model (BRIEF §1.1). The verdict below is only "no Band-5 depth-RMSE gain"; it was never measured on
isobath shape, the objective since 2026-12-04, so it does not close the model. The sentence "the elastic
z-rule is not an adequate depth prior" is a depth-guard statement, not a shape verdict.


The selected lab operator splits the highest-tension free interior water edge at its snapped midpoint,
starts at edge-linear P1 height, immediately relaxes height with a dimensionless tethered prior, and
repairs only sliver topology. It is a lab smoothness winner (EU -30..-63% on five patches) but is
**rejected as production insertion** by the binding 15-pair Band 3/4 → Band 5 corpus: SOUNDG RMSE
geomean ratio **1.0010**, worst cell **1.0096**, over-depth p95/max essentially unchanged, invariants
clean. A budget-4096 probe does not move RMSE, so this is not under-densification. Interpretation:
edge-kink energy measures mesh smoothness, not seabed fidelity; the elastic z-rule is not an adequate
depth prior. A surface-preserving midpoint split is itself a P1 no-op. The extracted live implementation
was removed after the negative verdict to avoid another experimental insertion path; commit `c562fbb`
preserves the invariant-tested scaffold if a future height-source experiment needs it. Промер:
`backlog/glm/greedy_edge_split/corpus152/summary.tsv`.

## Mean-value elastic in the in-loop relaxation (#203 — adopted)

The #200 in-loop elastic averaged the barrier-guarded 1-ring with `1/d` weights. A weighted average
reproduces a plane only with linear-precise weights (`sum_j w_j (p_j - p_i) = 0`), which `1/d` is only on
a symmetric ring; on real CDT rings it pulls each height toward the densest part of the ring, i.e. the
shallow contour. **Adopted:** mean-value weights (Floater 2003) — positive on any simple ring, linear
precise, no Delaunay requirement (a constrained contour edge can make cotangent weights negative, which
is why Bobenko & Springborn's cotangent weight is used by the global solve and not here). Inverse distance
stays as the fallback for a ring a wall/land barrier cut open.

**Measured (frozen GR4APP12 hidden 100 m, budget 32768, r 1000 m / 32 sweeps):** `unexc50 17 → 6`,
`maxUnexc10 145.3° → 87.7°`, crop `ref→rec` mean/p95 `253.0/696.8 → 230.9/589.9 m`, bracket clamps
`4 557 258 → 2 601 971`, max in-loop shift `180.87 → 63.40 m`; the section's 50→200 m trough goes
`55.9 → 60.8 m` against a `68.3 m` global-solve reference (bias halved, not removed). **Negative inside
the same ticket:** a damped biharmonic correction added to the sweep (opt-in `localRelaxTension`) is
`O(h^2 k^2)` of the harmonic defect and cannot carry a contour slope — measured no positional change
(`989.1 → 989.8 m`) and worse smoothness at `omega = 0.5`; a real local biharmonic *solve* over the ball
remains untested. Промер: `data-local/inverse203/` (`run_site.sh`, `crossband_bench --holdout 100` +
`iso_quality --chart GR4APP12.chart --holdout 100 --bbox 26807.44,32365.42,34807.44,40365.42`),
recorded in DECISIONS 2026-12-14.

## Canonical adaptive insertion scheduler (#153): living candidates on the current TIN

`InsertScheduler` (`src/interpolate/insert_scheduler`) replaces the batch census: candidates live on
`LiveCdt` and are re-scored on the mesh as it is now. Each step: pop the best by the common metric,
revalidate (owner slot version, strictly inside, identity, land, spacing, bracket), insert one point by a
split + Lawson legalization, invalidate what the rewritten slots owned, regenerate on newborn and touched
faces only. Evidence sources are producers feeding the one queue: `CoarseFace` (P1 height, resolution)
and `FlatEar` (strip-profile height at a flat bend). Metric: isobath-error area the insertion removes,
`|z − z_P1| × (W / G) × meanEdge`; a coarse-face candidate carries no height evidence (benefit 0), so
coarse faces rank behind every ear and compete by the oversize ratio `meanEdge / max(link, 0.10 × W)`.
Not "a P1 insertion changes nothing": the split is coplanar, but the Lawson flips that restore the
Delaunay property re-triangulate the ring — 1024 coarse-only points on `JP34NC8G→JP54NC8H` change the
sampled depth at 937 of 3862 Band-5 soundings (up to 17.5 m, RMSE 8.508 → 8.464), on
`GR4APP12→GR5V6K02` at 2 of 294. Any corpus on this scheduler needs a coarse-only control.
Related measurement: rebuilding a mesh from the scheduler's `CdtInput` re-resolves wall-node depths
against the densified mesh (206 of 3862 samples there, up to 9.1 m); the scheduler itself keeps the
base-resolved depths, and with those a full rebuild samples identically (0 differences).

Verdict — **ADOPTED-ADAPTED as infrastructure, not promoted**: `leadline densify` stays naive P1. Check
soundings (GR4APP12, budget 1000): 876 coarse + 124 ears, run 0.75 s, all topology and #151 isobath
invariants 0; AU439145 (559k faces): run 5.5 s per 1000 insertions, no rebuild. The measurements that
changed the design are recorded in the task file: a size-only metric produced zero candidates on `curvy`
and buried ears on GR4APP12 (hence the benefit-first metric); the link factor 0.25 hammered 225 m slivers
toward 8 m on a 31.7 m-link chart (hence 1.0); a DEPARE-coverage water rule duplicated LNDARE (removed);
the #150 guard is live for ears here, unlike in `strip_refine`. Falsification tests in
`tests/insert_scheduler_test.cpp`. No depth-quality claim: a separate corpus run decides any height model
built on it. Open notes: `delaunayConstrained` hangs when a constraint runs along the scalloped hull
outside the triangulated region (pre-existing, needs its own ticket); the initial census is O(faces) and
dominated by rung nearest-point queries.

## Powell-Sabin C1 quadratic (rejected)

Deleted from the live build on 2026-12-03. It had no production caller and its measured free-edge crease
remained worse than naive P1 (7.4° versus 0.6°). The implementation remains recoverable from git history
if a future cited exact recipe justifies a fresh experiment.

## Self-similar between-contour SHAPE TRANSFER (#127 — learn g(t), replace HSS's linear diagonal)
Source: the *premise* is seabed self-affinity (Mandelbrot; Turcotte, *Fractals and Chaos in Geology*);
the mechanism itself was ours. Verdict: **REJECTED on real charts** — measured 2026-07-17, промер
`tools/profile_shape.cpp` (`--cv`, `--geo`), full write-up in `backlog/wip/127_*`.
- The idea: HSS *assumes* the between-contour profile is distance-linear (`z = l1 + t·(l2−l1)`).
  Observe it instead where the chart anchors it — every in-strip sounding gives `(t, znorm)` — fit
  `g(t)`, transfer it to bare strips of the same level-pair. HSS = the `g(t)=t` special case.
- Промер AGAINST (learnability, US409860): `t` explains only **8–40 %** of `znorm` variance in the
  0–30 m strips; per-`t`-bin sd 0.15–0.28 against **0.289 for a pure shotgun**. Best-possible `g(t)`
  still leaves **1.2–2.3 m** residual, against naive's **0.21 m** on the `slope` class that a
  between-contour prior serves (`case1_cv`, US5CA13M/US5NY1CM) — 5–10× coarser than what it would
  improve. Restricting to soundings that genuinely straddle their two rungs does not tighten it.
- Промер AGAINST (held-out CV, per strip, in metres): learned `g(t)` LOSES to HSS-linear once the
  strip is assigned without consulting the depth (+25.9 % / +31.9 % / +17.3 % on the shallow strips);
  and it is worse than linear on ~50 % of individual points even where it wins on the mean.
- **The trap — why the obvious CV lies.** Assigning each training sounding to the strip bracketing
  ITS OWN depth (the natural formulation) forces `znorm ∈ [0,1]` by construction: near the shallow
  rung only deeper-than-`l1` soundings survive, near the deep rung only shallower-than-`l2` ones. That
  one-sided truncation manufactures a flatter-than-diagonal mean curve *out of nothing*. A pure-math
  simulation with an **exactly linear** profile plus that censoring reproduces the measured departure
  (sim dev +0.122…−0.123 vs measured +0.138…−0.218). Train and test are censored identically, so a CV
  over cartographic soundings **confirms** the artifact (−15…−26 %). Production cannot use that
  assignment anyway — at a bare query it has no depth (`point_probe.cpp` uses `zRef = naive TIN read`).
- WHY/ЗАЧЕМ (what follows): HSS's linear diagonal **is** already the correct conditional mean between
  contours — there is no systematic bias left for a learned shape to remove, only variance that the
  cross-contour position cannot see. This strengthens the 091 verdict above rather than replacing it.
  Curvature that is not locally sampled cannot be recovered from `t`; the #123 escarpment overshoot
  needs the curvature-confidence gate, not a transferred profile.
- Not refuted: seabed self-affinity as such (a statement about roughness statistics, not about a
  deterministic profile recoverable from `t`) — see [[cited-is-not-fitting]]: the citation was for the
  premise, and the premise did not survive contact with our data.
- **Reusable guard:** whenever a prior is LEARNED using a quantity the query will not have, score it
  under an assignment that does not consult that quantity. `profile_shape --cv` runs both and shows
  the flip.

## Wider derivative support for the insertion spline (#138 — integration scale ρ beyond the 1-ring)
Source: `docs/refs/TIN_INTERPOLATION_SMOOTHNESS_DIGEST.md` §J (Weickert 1999 structure-tensor
integration scale; Jones-Durand-Desbrun 2003 feature-preserving bilateral; Stead 1984 gradient-from-
scattered-data). Verdict: **PLANNED — research on the v2 synthetic surface only** (author steer
2026-07-18: *"просто исследование на нашей синт поверхности"*). No production change in this task.
- **The idea.** Today `vertexDirections` accumulates the structure tensor `S = Σ_f A_f g_f g_fᵀ` over
  the **1-ring** (`src/geomorph/anisotropy.cpp:35-60`), and the spline endpoint gradient `vgrad`
  (read by CT/Nielson/Coons/TangentBlend) is a 1-ring least-squares plane
  (`aniso_estimator.cpp:208-268`). In structure-tensor terms both use integration scale ρ = 1-ring.
  Widen ρ so the insertion spline "sees" incisions (*резаки*) / slopes (*наклоны*) that begin beyond
  the immediate edge zone. (The MLS value-fit already reaches a k=2 stencil, but that widens the
  VALUE support, not the direction/normal that shapes the curve — a distinct knob.)
- **What already bounds it (do not re-measure these).** #117: isotropic bandwidth ≈ feature width
  smears (window-smearing, ~50 % closure ceiling). #127b: perfect normals buy ≈½ digit on the mean
  but **worsen MAX error** — derivative *quality* is already near-ceiling on the 1-ring. #123: the
  HSS distance-diagonal is already the correct between-contour conditional mean; curvature that is
  not locally sampled cannot be recovered from position. → **isotropic widening is predicted to
  LOSE.** The literature agrees: integration scale ρ↑ trades localization for noise-robustness.
- **Falsifiable form (what #138 actually tests).** Only an **anisotropic, breakline-guarded**
  widening has a literature basis for not smearing (reach along the coherence direction / isobath
  tangent; a dihedral breakline stops the reach). Sibling of #136 (which fixes the *direction* of
  the 1-ring tensor; this fixes its *reach*) and of **#139** (the topology / where-to-insert half —
  if no ρ reaches a bed-sampling node at a bridge-triangle, the cure is an inserted node (#139), not
  a wider z-rule). Промер: `case1_profile v2` (its NORMALS block prints
  the very endpoint tangents the splines read) + `point_lab v2 --at` across the v2 dredged-channel
  wall (резак) and the tanh escarpment / Dean slope (наклон); worst-case guard via `worst_cell v2`.
  DoD quantifier: the wider-support spline recovers the beyond-1-ring feature with **zero** regression
  on the smooth strata (worst-case-not-average). Kill: if the guarded widening does not beat the
  1-ring baseline on the beyond-ring feature, or regresses any smooth stratum → REJECTED, recorded.
- Check sounding: the #138 battery (to be built as a lab-only integration-scale knob on the gradient/
  direction builder, exercised via `point_probe`/`point_lab`, never production — the #136/#122 pattern).

## Tension length as a chart constant (#205 — the product default's `tensionScale`)

- **Verdict: WRONG SHAPE, not wrong value.** `L_t = tensionScale × medianEdgeM` is one global scalar per
  solve; the quantity that governs how much a tension change does is the **local** bracket-strip width
  `w(x)`. Промер (#205, `backlog/glm/205/LEDGER.md`, 11 variants × 5 #167 tune charts + 12 hold-out pairs,
  `iso_quality` #198+#199 + frozen whole-chart direction-1 sample):
  - base vs `ts = 10`, mean |Δdev| by local width bin 0–250 m … > 5 km: GR4APP12 `1/3/6/18/32` m,
    JP34NC8G `0/2/7/24/70/107` m; 75–92 % of the total change above the chart's bracketed p50; the
    *relative* effect rises too (GR4APP12 0.02 → 0.27 of the sample's own deviation, JP34NC8G 0.01 → 0.26).
  - chart constants do not order it: largest mean gain (JP34NC8G −20 % at ts10) and largest worst-case
    damage (GR4APP12 `d0` max 799 → 1208 m) on adjacent `medianEdge` (121.5 vs 83.0 m); largest
    `medianEdge` (US3EC08M 317 m) is the least sensitive.
  - the two #201 sites want `L_t/w` 0.097 (GR4APP12 bend, passing ts 2.5) and 0.080 (JP44MONC shelf, best
    available) — one band, while the chart averages differ by 1.8×. A constant `c ≈ 0.08` is therefore
    consistent but unverified (the JP44 shelf site never passes at any tested setting).
- **Do not tune the global scalar further.** One chart-derived global rule (R3 here) clears the two new
  hold-out charts and regresses two tuned ones; the shape of the control is the problem. Next step: per-vertex
  `L_t(x) ∝ w(x)`, ticket #213.
- **Status:** the product default keeps `tensionScale = 2.5` until #213 plus a #161 promotion report.

## Relaxation, normals and placement — state and literature map (2026-12-18)

**What relaxation is in the code.** Three paths share one energy: bending (cotangent `L M⁻¹ L`) plus
`1/L_t²` × membrane, plus a Fritsch–Carlson contour-normal penalty whose slope
fades across the strip beside the isobath (#298).
- `tension` (product default): regular seeding + ODT, one global PCG solve (250 iterations), zero-curvature
  hinge at contour vertices, then a post-solve clamp to the strip and DEPARE. `L_t = 2.5 × median edge`.
- `canonical` + `--sched-local-relax` (#200/#203): 4 Jacobi sweeps of a mean-value membrane in a 250 m ball
  after each insertion, clamped per sweep.
- #215/#216 QP: 3-ring ball (≤ 128 free nodes), `L_t(v) ≈ 0.35 × strip width`, bracket as inequality
  constraints (PDAS).
- Spring stiffness = edge weight `½(cot α + cot β)`, signed, within `±1e3` per triangle; a spring or an average takes at least `1e-5` (#230).

**Direction (DECISIONS 2026-12-18).** No regular grid: points go between the source data by chart-derived
laws (#228). C1 patches allowed as an opt-in path with a crease at source isobaths (#229). Overshoot is
governed by the normals at the source data, chosen by geomorphological rules (#227); solver bounds and the
clamp are a safety net.

| Literature | Status here |
|---|---|
| Clough–Tocher C1 surface (#055, `clough_tocher.cpp`) | Exists, quarantined as display/validation; free-edge folds (#065) → #229 |
| Range-restricted C1 interpolation on triangulations (Schumaker & Speleers 2010; Kong, Ong & Saw) | New: gradient conditions for #229, normal rules → #227 |
| Powell–Sabin C1 quadratic | Rejected and deleted 2026-12-03 |
| Fritsch–Carlson as a gradient limiter, not a penalty | Opt-in on both paths, P13 (`--tension-corridor-cap`, `--sched-slope-corridor-cap`); tension path near-neutral, QP one smoke run → #235 |
| Skeleton points between contours (Thibault & Gold 2000; Dakowicz & Gold 2001) | Known; as placement law → #228 |
| Lines of steepest descent between contours (Gousie 1998) | Doctrine known; as placement law → #228 |
| Delaunay refinement / off-centre sliver insertion (Ruppert 1995; Shewchuk) | Measured 2026-06-22; not in the present scheduler → #228 |
| Intrinsic-Delaunay cotangent Laplacian (Bobenko & Springborn 2007; Sharp & Crane) | Cited, not applied; #230 keeps the signed weights instead |
| ANUDEM / Topo to Raster ordering constraints (Hutchinson) | Cited; no ticket |
| Data-dependent triangulation (Dyn, Levin & Rippa 1990) | Known to breed slivers; no ticket |
| AMLE / ∞-Laplacian (Almansa et al. 2002) | Rejected as standalone (P12) |
| Intermediate isobath drawn as a curve (Gousie & Franklin 2003) | Rejected by the author (DECISIONS 2026-12-18) |
| Regular / ODT fill as the placement model | Rejected by the author (DECISIONS 2026-12-18) |

## Related practice — multi-role research protocol (2026-12-19)

A web check for comparable multi-agent and research-methodology practice (not exhaustive).
The individual mechanisms are established elsewhere; I found no published package with the
complete local combination: a written adoption rule in the ledger before candidates, open
and closed batteries, a mutation-tested battery, a per-access blind-map journal, a critic on
a different model without the executor's report, and harness-written `results.tsv`/`battery.tsv`.

| Component of the local protocol | Comparable practice |
|---|---|
| Orchestrator → workers → evaluator loop | Anthropic, [Building effective agents](https://www.anthropic.com/engineering/building-effective-agents) (Dec 2024): orchestrator-workers and evaluator-optimizer workflows |
| Multi-agent hypothesis generation with critique/refinement and tournament evolution | Google Co-Scientist, [arXiv:2502.18864](https://arxiv.org/abs/2502.18864) (Nature 2026): generation, critique, refinement, meta-review, test-time compute scaling |
| Literature search + experiment + data-analysis agents in one iterative loop | FutureHouse Robin, [arXiv:2505.13400](https://arxiv.org/abs/2505.13400) (human lab runs experiments) |
| Multi-stage research assistants with human feedback | Agent Laboratory, [arXiv:2501.04227](https://arxiv.org/abs/2501.04227): literature review → experimentation → report |
| End-to-end AI research with an automated reviewer | The AI Scientist (Sakana AI), [Nature](https://www.nature.com/articles/s41586-026-10265-5), [code](https://github.com/SakanaAI/AI-Scientist); its reviewer is an LLM evaluation, not an independent closed-holdout check |
| Separate critic and self-preference bias | Panickssery et al., [arXiv:2404.13076](https://arxiv.org/abs/2404.13076); tool-interactive critiquing, [CRITIC, arXiv:2305.11738](https://arxiv.org/abs/2305.11738) |
| Rule fixed before results | Center for Open Science, [Registered Reports](https://www.cos.io/initiatives/registered-reports): design/analysis reviewed before data collection and in-principle acceptance independent of outcomes |
| Competing hypotheses and pre-registered analysis | Kahneman, [Adversarial collaboration](https://www.edge.org/adversarial-collaboration-daniel-kahneman) |
| Blind holdout / avoid peeking at the answer | Roodman, [Blind Analysis in Particle Physics](https://www.phys.hawaii.edu/~teb/phys485/Blind_Roodman.pdf) |
| Hidden test set and contamination analysis | OpenAI MLE-bench, [arXiv:2410.07095](https://arxiv.org/abs/2410.07095): 75 Kaggle competitions with private leaderboards and pre-training contamination checks |

Local adaptations in #226: the written adoption rule lives in `tmp/landform-experiment/S226/LEDGER.md`
before any candidate is scored; the open battery lives in the executor scratch while the closed
battery and `heldout/` stay with the orchestrator; `tools/test_battery_mutations.py` validates the
battery itself against known injected defects; every blind-map access is journaled in
`heldout/BLIND_ACCESS.md` before viewing and a spent map is not reused; the critic runs in a
separate context on a different model family without `RESULTS.md` or the executor's reasoning;
and `scripts/research/score_run.py` writes the measurement rows to `battery.tsv` (runs to
`results.tsv`) so the verdict does not depend on the agent's own summary.

## Terrain-only depth-ridge channel axis (#236, 2026-12-20) — CONCEPT-SHELF, not adopted

Source: IHO S-32 channel/thalweg vocabulary; scale-space Hessian ridge detection (Lindeberg 1998,
IJCV 30(2):79–116; Steger 1998, IEEE TPAMI 20(2):113–125). Research artifact only; v12 stays the
research prototype (`F17/rA14/prototype.py`) and product defaults are unchanged.

- **Adaptation.** Use only raw `z_p1`: Gaussian scale-space Hessian ridge response with a line
  factor suppressing round basins, NMS, graph-diameter ordered axes, half-depth flank-crossing
  width (growth capped at 1.15x scale width), bank-crossing recentre, raw-depth per-section
  `center - max(left,right)` evidence/statuses, depth-range and longitudinal-hump gates, and
  corridor cells only around supported runs. Rule and code pointers: `backlog/glm/236/LEDGER.md`,
  `tmp/landform-experiment/F20/axis_prototype.py` (sha256 `a44dbe90...`).
- **Measured.** Open synthetic channels (straight/rotated/bend/branch/dx-wide) pass centre,
  width and IoU targets; basin/flat controls 0 axes/0 cells. AU439145 P 0.29 / R 0.33 / IoU 0.18
  (target 0.35/0.35/0.20 missed); pooled 11 tune P 0.24 / R 0.32 / IoU 0.16, corrected R 0.42;
  no-label DRGARE 2,005 (target <=827 missed). Closed smooth basin false axis was found and fixed
  by the hump gate. Critic ACCEPT_PARTIAL: support is width-relative/scorer-consistent (fixed
  ±60–100 m flank support along AU axes 0.07), flat-bottom closed pits and pit chains still emit
  false axes, a 60 m NaN strip is crossed silently, width saturates at max scale, and the emitted
  axis can be a depth ridge rather than corridor centreline. Real-chart control-centerline raw
  profile support is only 0.40 on AU439145 (0.13 in the middle y 65.5–69.1 km); depth alone cannot
  separate maintained DRGARE/FAIRWY channels from natural channels/extensions.
- **Check sounding.** `tmp/landform-experiment/S236/orch_rA_final_tune_valid.log`,
  `tmp/landform-experiment/S236/orch_rA_final_closed.log`,
  `tmp/landform-experiment/S236/critic_reports/CRITIC_REPORT_rA.md`; no product change.

## Source-evidence gate for depth-ridge channel axes (#237, 2026-12-21) — CONCEPT-SHELF, not adopted

Source: IHO S-57 Ed. 3.1 Appendix A `M_QUAL.CATZOC` (zone-of-confidence depth accuracy, A1
±(0.5 m + 1% d), A2/B ±(1.0 m + 2% d)); IHO S-67. Applied to the #236 axis prototype; research
artifact only, v12 and product defaults unchanged.

- **Rule (R2).** An axis section counts only if the chart observes it: a sounding in the centre box
  (`|s| <= w/2`, `|u| <= max(w/2, 2dx)`) or one source isobath level shallower than the centre crossing
  both flanks within `1.5w` (bracket). The TIN centre-over-bank margin must also exceed the CATZOC A1
  accuracy. Unconstrained sections are unknown (no cells). Gaps up to two median sounding spacings
  are bridged. This replaces the #236 global depth-quantile gate `DEEP_FRAC`.
- **Measured.** It keeps FAIRWY 1698 (recall 0.90) and real shallow RU5NTL01 waterways, rejects the
  RU5NTL01 interpolation wedge (no observation inside), the open basin control and a pit chain, and
  lowers no-label DRGARE 2,005 → 1,681. Pooled DRGARE/FAIRWY precision is 0.15 (global gate 0.24):
  the global gate mostly removed *observed natural* shallow channels. Only 4% of TIN-positive sections
  on emitted axes are unconstrained.
- **Lessons.** (1) Control precision against DRGARE/FAIRWY cannot score an observed-vs-interpolated
  rule, because it measures maintained-vs-natural. (2) The TIN margin at the emitted width is a
  lower bound on relief for narrow channels (1.6 m true → 0.53–0.88 m measured), so an absolute bar
  above the best survey accuracy (CATZOC A2/B) deletes real channels. (3) Dredged areas often carry
  no soundings; with depths/isobaths only they are honestly unconstrained.
- **Session 237-2 (multi-role, DeepSeek Flash executors, Qwen critic).** The research candidate is
  rC (`backlog/glm/237/session2/axis_prototype_rC_final.py`). A section counts if a sounding **or** a
  two-sided isobath bracket supports it; a mandatory-sounding gate deletes contour-only channels and
  was rejected. Pit chains are rejected by centre-depth continuity between closed depressions. Data
  gaps are bridged along the axis, but cells are never placed on NaN. A shape-based closed-loop gate
  (`P²/A`) misses elongated closed depressions, so closedness should be tested topologically
  (tongue vs ring).
- **Check sounding.** `backlog/glm/237/LEDGER.md`; `tmp/landform-experiment/S237/orch_R2_*.log`.
- **Session 237-3 (rounds rD–rJ, research candidate rI3).**
  - **Class spec first.** Classes are written before the batteries: a channel is open at one end
    and ≥ 6 widths long; closed pits, elongated depressions and pit chains are negatives.
  - **Controls drift from the definition.** Most older synthetic "channels" were closed at both
    ends, so gates had been tuned on mislabelled positives.
  - **Validation.** Generator batteries need an openness validator and a judge selftest.
  - **Method.** Closedness is tested by end-openness at the bar T, not by shape. Channels with no
    nearby isobath need a detrended sounding path.
  - **Result.**
    - final_blind4: 0/12 false axes (rC 5/12).
    - Real-chart numbers are unchanged, so the gains are synthetic only.
    - Synthetic charts from `grid_to_chart` under-sample channel beds (shoal-biased soundings),
      so curved sounding-only channels are untestable there.
  - **Check.** `backlog/glm/237/session3/`, `LEDGER.md`.
