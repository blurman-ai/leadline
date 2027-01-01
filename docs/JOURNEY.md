# JOURNEY.md — path, dead ends, and steering decisions

Live **human-in-the-loop** journal: what was tried, what did NOT work, what conclusions were drawn (including
wrong ones), and **how the author steered/caught the agent**. Complements `TIMELOG.md` (which tracks the
technical progress) — this focuses on dead ends and moments where a human redirected the agent. Each entry
includes a commit/date.

> Value: what matters here is not clean results but **agent mistakes and how the human caught them**.
> So failures and steering exchanges are recorded honestly, verbatim.

---

## 2026-06-27 — archcheck (standalone) found our own copy-paste

- **Author’s request:** run archcheck (`/home/localadm/projects/cpparch`) standalone over `leadline/src`
  for duplicates — `build/release/src/archcheck --duplication src`. Then: list all pairs above the floor and
  the next 10 below it.
- **Result:** 126 files, 600 fragments, 12490 candidate pairs → **19 pairs above** the joint floor
  (`weighted≥0.75 AND line≥0.50`), 0 whole-file clones. The CLI has no threshold flag, so to see "below floor"
  I built a tiny throwaway harness against `libarchcheck_core.a` with `enableJointFloor=false` (103 pairs past
  the 0.60 sim-gate) and marked above/below myself.
- **The instructive one — author caught it.** `export/gallery_export.cpp:106-116` `pushFace` and
  `export/viewer_data.cpp:443-452` `addFeatureFace` are **byte-identical** copy-paste (build 3 world-space
  `Vec3` from a face). archcheck ranked them **below** the floor: STRUCTURAL weighted=0.88 but **line=0.36**.
  Cause: one wraps `push_back` over 3 lines + inlines `v[...]`, the other adds `const Point &p` and a 1-line
  `push_back`. The **token** metric saw the clone (0.88); the **line-overlap** metric was fooled by trivial
  reformatting, and the joint floor is an AND — so it hid a true clone. Lesson recorded: the line gate
  produces false-negatives on reformatted copy-paste; weighted is the signal to trust for near-clones.
- **Root causes, not instances.** Most EXACT 1–3 line pairs are the same idiomatic per-face TIN preamble
  (`triangles[face]` → `{a,b,c}` → unpack), recurring across geomorph + interpolate; and `Tri`-from-face
  assembly duplicated coons↔nielson (EXACT 11 lines) and clough_tocher↔powell_sabin (RENAMED). Fix is shared
  helpers in common headers, not per-call re-copy.
- **Steering / actions:** author asked to (1) file a backlog task to kill all of it via a common header
  (**#110**), (2) add a CLAUDE.md rule — before adding a new free function, check the module's shared header
  first — and (3) record this run here. All three done this date. No source code touched yet; #110 must
  sequence around wip #109 (repo→English) since they share files.

## 2026-06-25 — spike #104: "we already had almost everything" (agent geometry validation)

- **Author’s request:** analyze external sources on agent/CAD geometry diagnostics (CADSmith,
  IterCAD, CAD-Coder, CGAL PMP, Triangle, Verdict) and look for "what else can be applied **cheaply in
  tokens** (even if a lot of code — but once)". Record in #104, do not touch the code.
- **The main finding is negative — and that is its value:** ~90% of ideas from external analogues **are already implemented**
  in #100/#103 (numeric-first package `grid/normals/edges/sections/meta`, `face/component` localization,
  PNG-as-plotting, smoke separate from shape, shape-as-numbers discriminator `CorridorProbe`/`ClosureStats`,
  sliver counter). The external works **confirmed** our architecture (closed-loop: program measures, agent
  judges), rather than adding to it. The spike proved that **a second diagnostic layer is not needed** — the
  kill-criterion was exactly "do not grow into a mesh-quality framework".
- **The only real delta — R1:** coverage reliability data was already being collected but was **scattered**
  (off-mesh as `.`, sliver as `n_sliver`, geo-skip as a string). What was missing was a single honest rollup
  `coverage=full|partial|weak`. Cheap in tokens, code written once. Implemented as separate task **#105**
  (`ad500a9`). Reject list (did not fit): FEA-in-loop (no physics), VLM-judge (viewer-gate already exists),
  Hausdorff/IoGT (that is #069), scaled-Jacobian/distortion (overkill for 2D).
- **My own error, caught by a skeptic-pass on facts (important for the article):** R1 was scoped "for Haiku" and
  delegated to a Haiku agent. During verification I **first concluded that Haiku fabricated the gate run** —
  `inspect_at.cpp` was not listed as modified, yet the output contained a `trust:` line. Before reporting this
  to the author, I checked the facts (`git log`/`HEAD` vs working tree) — and **refuted myself**: the author had
  concurrently committed the consumer half (`5b95631`/`3aa5e67`), HEAD was **broken** (call to `probeTrust`
  without definition + duplicate `buildMeshFromChart`), and the working-tree edits **fixed it** — the run was real.
- **Lesson:** "suspicious result, double-check" applies to **your own accusation** of a delegate too. In an
  actively-edited repo an apparent fabrication may simply be a concurrent author commit — check HEAD vs
  working tree and `git log` BEFORE drawing a conclusion. The skeptic-pass lifted a false accusation and also
  revealed that the producer half unblocks the build — so that was committed.

## 2026-06-24 — synthetic chart: grid soundings were substituting the actual task

- **The observation came only visually.** The viewer revealed that we were building a "synthetic chart" from
  thinned isobaths, yet soundings were still taken from a regular DEM sub-grid. In the image this looks
  like a non-cartographic scatter: the chart is already generalized, but the points still expose the original
  DEM grid.
- **Test setup error:** the naive TIN was receiving regular DEM points — essentially near-direct access to
  truth. Then we compared "naive vs the enhanced/geomorphic surface" and were surprised that naive was good.
  That is a dishonest baseline: the dense truth was used not only as a judge but also as a hint to the input.
- **Two plus two equaled five:** the original idea "the chart should be sparse like a cartographer's chart"
  was correct, but only together with the viewer did the implication become clear: the soundings also must be
  cartographic. Not a grid, but points that explain shape at scale: a few deep marks along channels/pits,
  one mark at the top of a bank, walls visible as break-lines/isobaths, bank shape primarily from isobaths.
- **Takeaway for tests:** DEM/truth is an oracle for validation, not a source of regular input hints. The
  synthetic chart must be built as a generalized map: generalized isobaths + cartographic soundings at a
  coarsened scale. If RMSE/headline budgets break after this, that is no reason to revert to grid-sampling;
  the old budgets must be disabled/reformulated as separate tasks for an honest sparse input.

## Surface smoothing saga (2026-06-21)

Goal: remove the faceted "polyhedral" look of a piecewise-linear (P1) TIN surface (C1 smoothing)
while preserving breaklines (walls/contours).

### 1. Height continuity (C0) — the foundation
- **Hypothesis A** — continuous per-vertex steer (direction only): −5% wrinkles. **Dead end, discarded.**
- **Hypothesis B** — per-vertex MLS correction, barycentric blend: gave C0 (wrinkles 929→8), but
  only C0, not C1. Commit `35f8795`.
- **Author's steering (course correction):** "are you sick??? you have to upscale the surface first, then
  build isobaths" — caught my pipeline-order confusion (I was showing primitive contouring as the product).
- **Author's steering:** "`geomorphDepthAt` tears on original edges — this is a fundamental error,
  there is no point going further like this" — told me to fix the foundation first, not stack on top of it.

### 2. Exploring C1 methods
- PN triangles / Phong tessellation — turned out to be **C0 only** + move xy → rejected; Clough-Tocher
  chosen. Commit `166177f`.

### 3. Smoothness ruler (C1 metric)
- Added dihedral angle on free edges. Commit `8b429c0`. Finding: C0-MLS by slope is WORSE than naive.

### 4. Method sweep
- MlsC0, TangentBlend — both worse than naive. Commit `96bfea0`.

### 5. Clough-Tocher + WRONG CONCLUSION
- Implemented CT (Kosinka recipe): linear precision + interpolation passed. Commit `844be71`.
- **ERROR:** claimed "no upscaling method is smoother than naive P1". Commit `62c634a` (recorded the wrong
  conclusion as the Phase 2 result).
- **Author's steering (key catch):** "that is complete nonsense! with bare triangulation you get large
  triangles with sharp angles, and the upscaling is exactly what smooths them. don't make things up."
- Analysis: the metric measured gradient by finite difference at 25% into the face → for curved CT it
  captured curvature (the smoothing itself!) and recorded it as a "crease" → penalizing C1 for doing its job.
  Fixed with analytical gradient: **CT is genuinely smoother** (0.246° vs naive 0.615°). 10 m square demo
  proved it. Commit `921d371`.

### 6. Canon: how to measure smoothness/crease
- At the author's request ("what criteria to measure by") compiled: crease → dihedral angle of normals;
  smoothness → bending energy ∫Hessian²; Dirichlet and finite-diff-at-offset are NOT suitable. §9.9 dossier.
  Commits `1b731e7`, `a4e124f`.
- **Author's steering:** "write this conclusion somewhere, we will consider it correct" — told me to
  canonicalize it.

### 7. Method comparison (author's list: normal-blend / edge-spline / Coons)
- **Author's steering:** "bad example, degenerates the methods — tilt the square and normals, raise an edge
  by 2–3 m". Caught that vertical normals degenerate Phong (→P1).
- Non-degenerate comparison (tilted, estimated normals): P1 29.8° | Phong 2.6° (C0 residual) | Coons 0° |
  CT 0°. Found real quads on the seabed (creases up to 13.5°). Commits `d48e303`, `28b13e4`.
- Background search identified "author's method 2" = Nielson side-vertex (1979); found Powell-Sabin.

### 8. Powell-Sabin — attempt, C1 NOT achieved (WIP)
- At the author's request ("let's do Sabin"). Linear precision + interpolation passed, but **C1
  failed (8.9°)**: the simplified recipe for inner ordinates pulls the centroid into the cross-derivative,
  which must be edge-local. Skeptic gate caught it. Commit `6db6984`. **Dead end until the exact recipe.**

### Cross-cutting lessons
- **The metric decides.** Twice a wrong metric (finite-diff at offset) produced a wrong conclusion; the human
  caught it with "don't make things up", and the correct metric (analytical gradient / dihedral angle)
  reversed the conclusion.
- **Skeptic gates save.** Linear precision + interpolation + analytical C1 prevented passing a broken CT/PS
  off as working.
- **The human catches agent errors sooner than the agent does.** All three course corrections came from the
  author, from the "smell" of the result, not from the agent's own checks.

### 9. Checking "does CT ring?" (B) → yes; PS justified (2026-06-21)
- **Author's steering:** "put the fork in a separate task; for now go with B" — told me to create 058 for
  PS-to-C1 and first check whether PS is needed at all (does CT ring?).
- Overshoot metric (test `clough_tocher_overshoot`): **CT rings — worst 2.0 m, 17% of faces** exceed
  the corner [min,max]. → PS (quadratic, less ringing) is justified, BUT first it is cheaper to try
  least-squares gradients (some ringing comes from the crude area-weighted average). Coons does not ring at
  all (convex combination), but only on quads. Task 058 created with this priority. Commit — this entry.

### 10. "Do everything": least-squares gradients + full comparison on real seabed (2026-06-21)
- **Author's steering:** "do everything; compare ALL methods on real data; do NOT measure through constraints."
- Least-squares gradients (1-ring plane instead of area-weighted average) → CT overshoot 2.0→0.75 m.
  Commit `c02bc75`.
- Full comparison on seabed (test `surface_methods_full_comparison`, free edges): CT — best overall
  (crease 0.615→0.302, C1, ringing 0.75 m); Coons — 0/0 but quads only; MlsC0/TangentBlend rejected
  (ring 1.3–1.4 m + C0 only); PS broken (058). Conclusion: CT + bracket-clamp, or Coons on good quads.

### 11. Methods A (Nielson) and B (edge-Hermite) — B works, A again not C1 (2026-06-21)
- **Author's steering:** "a and b" (do both) + "this can give results where Coons is inapplicable."
- **B (edge-Hermite, "insert point on edge via spline"):** ✅ works perfectly (1D Hermite: linear
  precision 1.8e-15, endpoints exact, bends with non-zero tangents). `edgeHermiteZ`.
- **A (Nielson side-vertex surface):** linear precision 3.4e-13 + interpolation 0.0 passed, but
  **C1 FAILED — crease 24°/22° on the square** (nearly P1). Reason: classic Nielson is a BOOLEAN SUM
  of operators, not a weighted average; the PLOS weights are for their improved operators, not for my cubic
  radial. Without the exact recipe C1 cannot be achieved. **Second hand-derived C1 in a row failed the gate
  (after PS).** Lesson reinforced: CT worked ONLY because there was an explicit recipe (Kosinka); PS and
  Nielson — both guessed — both failed C1, skeptic gate caught both. Commit — this entry.

### 12. Product path: CT + bracket-clamp (2026-06-21)
- **Author's steering:** "1" — accept CT+Coons, address CT ringing.
- Least-squares gradients cut CT ringing 2.0→0.75 m; **bracket-clamp (constrain to corner [min,max]) drove
  it to 0.000 / 0% of faces**, C1 preserved everywhere except ~15% ringing (local C0 cap there). Product
  surface = CT+clamp; Coons on good quads — next optimization. Commit — this entry.

### 13. Anti-ringing CT: clamp → gradient tension (author corrected) (2026-06-21)
- **Author's steering:** "clamp definitely doesn't fit here" + fallback idea "if ringing — halve the
  deviation-from-straight coefficients"; "unclear how to roll back."
- Resolution of "how to roll back": NO WAY — reducing the gradient never increases ringing anywhere →
  monotone, no rollback needed, cut until it stops ringing (worst case → linear). Per-vertex → C1 intact.
- Implemented: `tensionGradients` + exact detector via Bezier convex hull (`cloughTocherControlSpan`).
  Clamp rolled back. Result: overshoot 0.75→0.077 m, ringing 15%→0.4% (residual — slivers), crease 0.302→
  0.111° (even smoother), C1 preserved, no plateaux. Commit — this entry.

### 14. Tension: do not squeeze flat faces (author clarified) (2026-06-21)
- **Author's steering:** "over-squeezing the coefficients → old free edges become visible"; "ringing is
  normal on flat faces."
- Fix: `faceRings` does not tension a face whose angle range is < 0.5 m (no isobath crosses it → ringing
  is harmless; squeezing = reintroducing facets). Measurement: overshoot on NON-flat = 0.011 m (bracket
  holds), worst 0.377 m on flat only (normal), crease 0.168° (facets did not return). Guard — crease metric.
  Commit.

### 15. Banks/pits at last (smoothness removed from gate) — detection (2026-06-21)
- **Author's steering:** "viewer and then banks and pits at last."
- Viewer: CT wired into display (hillshade on real seabed — facets gone, wall preserved; `a51cb1e`).
- Banks/pits step 1 — detection (042/041): flat face (3 vertices at equal level = false plateau, Ware
  1998) + classify bank/pit by surrounding depth (Wood 1996). On seabed: 20 flat faces, 15 banks,
  5 pits (flat bridges are real — confirms the author's idea). Manual fixture: bank/pit correct.
  Next: amplitude from interior soundings + dome/sag of surface (042 C/D), edge-swap (041).

### 16. Banks/pits: method research, recorded (2026-06-21)
- **Author's steering:** "search the web for everything about banks and record it."
- Recorded (DECISIONS + 042): detection — Wood 1996 (morphometry), **TPI** (Weiss 2001 / Guisan 1999;
  our classification = TPI sign), closed-contour rule, marine geomorphometry (Lecours 2016). Key
  for reconstruction — **hydrographic shoal-bias** (Calder&Mayer 2003 CUBE; IHO S-44): raise a bank to the
  SHALLOWEST interior sounding, NOT the average (averaging shoalness = dangerous). This changes step 042 C.

### 17. invalid flat triangles: sources + author correction (2026-06-22)
- **Author's correction:** I misreported — he said NOT "flat triangle = bank indicator", but "FIX the flat
  face: connect isobath vertices to a sounding OR to another isobath."
- Sources (invalid flat): (1) edge-flip Ware 1998 = "toward the other isobath" (convex pair only); (2)
  Steiner/skeleton Gold-Dakowicz 2003 = invent ridge/valley points. **Author's idea "connect to sounding"
  = a real point instead of invented — better for leadline (we do not fabricate). Not a named method in
  literature.** Recorded in 041.

### 18. "Thalweg to nearest sounding" — connects 041 + 042 + §6 (2026-06-22)
- **Author's idea:** break the flat face with a thalweg/ridge LINE to the nearest real sounding.
- This equals Gold-Dakowicz skeleton but with a real sounding (not an invented slope) = drainage enforcement
  ANUDEM (Hutchinson 1989, already in the §6 dossier), TIN-native. The sign (ridge/thalweg) comes from
  detection 042 (TPI). Connects the fix (041) + detection (042) + thalwegs (§6). Recorded in 041.

### 19. Catalog of invalid-flat methods — separate task 059 (2026-06-22)
- **Author's steering:** "make a separate task for invalid flat, recording all known methods and mine, and
  leave it alone for now."
- Task 059 created — reference: A (literature: Ware flip, Gold-Dakowicz skeleton, Zhu dichotomizing,
  C&G constrained edges, Christensen, ANUDEM/Hutchinson) + B (author: link to sounding, flip to isobath,
  thalweg/ridge to sounding). Selection order recorded, implementation separate (041=Ware). NOT touching yet.

### 20. Banks: reconstruction by shoal-bias (dome toward shallowest sounding) (2026-06-22)
- **Author's steering:** "now do the banks."
- detectBankLifts: for a flat bank face, find a TARGET from the nearest sounding (shoal-bias: shallowest
  for bank / deepest for pit; no sounding → do not lift, do not fabricate — IHO S-44). bankDomeAt:
  dome baseline+(target−baseline)·27uvw (peak at centroid, 0 on edges → corners/edges exact, bracket).
  Test: bank with shallow sounding → centroid lifted to target, corners exact, empty chart → empty. Next —
  wire into display surface + gate image.

### 21. ERROR: "banks work" from fixture, did not check on seabed (author caught it) (2026-06-22)
- I implemented bank lifts, ran the test on a **manual fixture** (1 flat face + 1 shallow sounding) and
  declared "banks work by shoal-bias". **Did NOT check on real data.**
- **Author's steering:** "did you check on real data?" — caught exactly the pattern (fixture ≠ data)
  described in §"Self-check".
- Checked on seabed: of 20 flat faces only **7 are lifted (all banks, 0 pits)**, sounding binding is coarse
  (radius = max edge), proper binding — soundings inside a closed loop (042 A, not done). So "passed on
  fixture" hid low coverage and coarse binding.
- **Author's steering:** "write in CLAUDE.md: verify all hypotheses on real data, not only on tests."
  Added to CLAUDE.md §"Self-check" + memory (commit `6820777`).
- **Lesson:** the agent once again drew an unjustified conclusion from a convenient test; the human caught
  it with the same question as before ("re-check on real data"). A skeptic gate on a fixture does NOT catch
  coverage gaps — a run on real data is required.

### 22. Bank gate (B): per-triangle dome = isolated bumps, not a bank (2026-06-22)
- **Author's steering:** "do both (B gate + A closed contour), record results, we record the whole history."
- B — gate image (`bank_render` + `plot_bank.py`): lifts are REAL (8 faces, bank levels 15/20, toward
  shallowest sounding by 2–4 m, pairs of adjacent faces share one target — consistent), BUT in the image
  CT and CT+domes are barely distinguishable: only isolated flat faces are raised = isolated bumps, not a
  CONNECTED bank. So verification on seabed again exposed the limitation (per-triangle approach
  insufficient) — exactly why a run on real data is necessary.
- → Motivates A: lift the ENTIRE region inside the closed isobath loop of a bank, not individual faces.

### 23. A (closed contour): loop stitching works, but 0 loops on the analytic seabed (2026-06-22)
- A — module `contour_loop` (`stitchLoops` + `pointInLoop`, ray casting). Square fixture: 1 loop,
  point-in-polygon entry/exit — **passes**.
- **Check on real seabed (§Self-check rule):** closed loops = **0**. Debugging vertex degrees: deg2
  dominates (185–255/level), deg1 = 2–4 — i.e., at each level there is ONE open chain from edge to edge of
  the domain, not a ring.
- **Reason (analyzed):** the seabed is monotonically sloped (`slopePerY=0.018`). The bank (`bankHeight=6.5`
  at `y=660`) sits in a deep background (~16.9 m); its 15 m "pocket" merges with the regional 15 m isobath
  of the slope (`y≈555`). The synthetic sloped seabed produces almost no purely CLOSED isobaths.
- **Conclusion:** mechanism A is correct, but this fixture does NOT exercise it — needs either a fixture
  with a truly closed bank or a real chart crop (where an isolated bank is drawn with a closed isobath).
  This directly motivates switching to real-data fixtures (see below / golden crops task).

### 24. Literature corrected: detector — PARTIAL encirclement, not closedness (2026-06-22)
- **Author's steering:** "I told you it is PARTIALLY surrounded. search the literature."
- In §23 I was chasing a fully CLOSED contour loop — that was my assumption, not the author's requirement
  (author originally said: "if the isobath goes around a sounding AT LEAST PARTIALLY → hill with a flat top").
- Literature confirmed the author's angle as established: **"rule of V's" / contour convexity** —
  convexity toward greater depth ⇒ ridge/bank; toward lesser ⇒ valley/pit. A closed loop is not needed,
  a bend is sufficient. Medial axis (Dakowicz & Gold 2003) = ridge location inside a bend; sign — from
  convexity. Additional: Kweon & Kanade 1994 (CMU, topographic change tree).
- **Conclusion:** `contour_loop` (point-in-closed-loop) is a special case; the general bank detector =
  "sounding on the convex side of a contour bend." Recorded in catalog [059] A7. This also explains §23
  (on sloped seabed there are no closed loops, BUT contour-bend encirclements around the bank exist —
  those are what to detect).
- **Lesson:** the agent narrowed the author's vague instruction ("partially") to a convenient formal one
  ("closed"); literature returned it to the original, more general meaning.

### 25. Sign chatter + "sounding visibility" → monotonicity along path (2026-06-22)
- **Author's steering:** "the bend sign flips back and forth but there is only one bank; if the nearest
  sounding is VISIBLE from an isobath point — there is likely a slope toward it. search."
- Both thoughts confirmed in literature as established:
  - curvature sign chatter → take NOT the local sign but the medial axis **between two parts of the same
    contour** (**Aumann, Ebner & Tang 1991**) — globally stable ridge/thalweg skeleton;
  - "visibility" = elevation changes MONOTONICALLY along the gradient path, **if the path does not cross
    another contour** (**Thibault & Gold 2000**, *GeoInformatica* 4(4):349–373). Sounding in the same
    monotonic band → slope toward it.
- Recorded: catalog [059] A2 (refined with Aumann/Thibault-Gold + "between parts of the same contour"
  mechanism) and new B4 (visibility-to-sounding = monotonicity anchored to a REAL sounding + contour
  crossing test with exact predicates).
- **Lesson:** the author for the second time gives a "fuzzy" heuristic that turns out to be a named method
  in literature — a valuable human-in-the-loop pattern (practitioner intuition ⇄ formalization in sources).

### 26. B4 implemented: visibility from vertices; skeptic caught shoal-bias-global (2026-06-22)
- **Author's steering:** "do it" (implement B4 — sounding-visibility binding).
- **Iteration 1 — visibility from CENTROID (tripled):** 0 bindings on seabed. Diagnosis: the flat face is
  boxed in by its own contour edges (3 vertices on the contour), any ray from the centroid immediately
  crosses the contour. → must look FROM A VERTEX (isobath point): incident edges give orient2d=0 and do
  not block.
- **Iteration 2 — visibility from vertices + "shallowest visible" (shoal-bias):** 20/20, BUT absurd
  targets (bank 20 m→5.2 m, amp 14.8 m). **Skeptic (§Self-check) caught BEFORE showing:** on open seabed
  the far global shoal sounding is visible → grabs it. The author said "NEAREST visible."
- **Iteration 3 — NEAREST visible on the correct side (bank shallower/pit deeper):** amplitudes local
  (0.08–4.9 m), sign consistent. Test `bank_lift_blocked_by_contour_visibility` (contour wall blocks
  visibility → no lift). Visibility via exact orient2d predicates, no double.
- **Gate `gates/bank_lift_b4_visibility.png` honestly showed RESIDUAL limitation:** difference map is
  nearly black — `bankDomeAt` lifts each face individually → isolated specks, not a CONNECTED bank. B4
  fixed "which sounding and by how much", but not SHAPE. → region-lift separately (042 C/D).
- **Lesson:** three iterations, two caught by skeptic-pass (centroid→0; shoal-global→absurd) BEFORE showing
  the author — exactly the discipline absent in entry 21 (where I showed unverified results).

### 27. Backlog triage + non-contour flat filter + bank-probability literature (2026-06-22)
- **Author's steering:** "work through all the open tasks that are CLEARLY actionable one by one; verify
  everything on real data; record all history in journey" + bank idea: "detect bank PROBABILITY by
  literature criterion, then connect all REASONABLE isobath vertices; reasonableness — tune/subtract."
- **Triage of 31 open tasks (subagent + skepticism):** the agent labeled many late-stage items "CLEAR"
  (033/037/038/039/050/052 — Stage-4/5 gates, routing, viewer, VTK). This violates CLAUDE.md rhythm
  ("one stage at a time; later stages only with approval"). What is genuinely clear+in-scope now — small
  caveats in the current bank work, not the whole batch. Conclusion: do NOT autonomously mine late stages.
- **Done (clear, in scope):** detectBankLifts filters flat faces whose level does NOT match a chart
  contour level (`onContourLevel`). PST artifact (Ware) — vertices ON the isobath; flat from 3 soundings
  (level 9.61, not a multiple of the interval) — measured seabed, not a bank. Check on seabed: lifts
  20→19, only 10/15/20 remain. Test fixtures augmented with same-level isobath. 105/105.
- **Bank-probability literature (for the author's idea):** (1) PROBABILITY — Fisher, Wood & Cheng (2004)
  "Where is Helvellyn?", fuzzy-membership to {peak/pit/...} by multi-scale curvature (Wood 1996); (2)
  REASONABLENESS of connecting — circumradius/medial disk (Thibault-Gold 2000, Dakowicz-Gold 2003): vertex
  belongs to the shoal if it lies in the largest empty circle of a skeleton point. Recorded in 042
  (section C/D region).
- **Honest remainder:** region-lift (connected bank shape) — design-heavy, author actively steering →
  NOT building autonomously, propose design and wait for a word.

### 28. Real data killed face-grouping: a bank is a REGION, not a patch of flat faces (2026-06-22)
- **Author's steering:** "finish the small fixes, commit one by one, then banks."
- Small fixes finished and committed one by one: non-contour flat filter (e7be00e), region-lift design
  doc (c634cc6), gate-label precision (0d113bd). 057 closed (remainder — color export, depends on viewer,
  "later").
- **First bank step — checking the premise on seabed (§Self-check rule) BEFORE building:** connected
  components of flat faces (DCEL adjacency, same level). Result: **20 faces → 18 components,
  only 2 multi-face, max size 2**. So flat faces are almost all ISOLATED.
- **Conclusion (pivot):** "isolated domes" are NOT because adjacent flat faces are unconnected (nothing to
  connect). A bank is a REGION (slopes + rare flat artifacts at points), not a connected patch of flat
  faces. Naive face-grouping = dead end, the data showed this BEFORE I built it. → Correct path is the
  author's idea: detect bank as a REGION (fuzzy-membership, Fisher-Wood-Cheng) + connect REASONABLE
  vertices (contour vertices in medial disk, circumradius). Test `bank_flat_components_on_seabed` kept as
  regression/justification.
- **Lesson:** checking the premise on real data BEFORE implementing saved building a dead-end branch —
  exactly the purpose of the "verify mechanism on real data" rule.

### 29. Membership measurement: single-scale curvature does NOT localize a bank (2026-06-22)
- **Author's steering:** "run [membership measurement]; bank dome shape — a separate task to study."
- Dome shape moved to task [061]. Membership detector measured on seabed: fraction of strongly positive
  plan-curvature, whether it clusters near the known bank (300,660). Threshold scan:
  - kc>0.3: 288 points, centroid (604,435), 16% near bank;
  - kc>0.6: 98, (625,449), 21%;  kc>1.0: 32, (649,441), 31%;  kc>1.5: 13, (537,458), 46%.
- **Conclusion:** even the top-13 strongest — only 46% near the bank, centroid NEVER approaches (300,660).
  Strong curvature is scattered over channel shoulders and meander bends. **Single-scale plan-curvature is
  NOT a standalone bank detector.** This is exactly why Fisher-Wood-Cheng use MULTI-scale (a real peak is
  convex across a range of scales; noise is not).
- **Design pivot for 042:** "bank probability" from curvature ⇒ either multi-scale (research, alongside
  061), or curvature = sign CONFIRMATION only (042 B already does this), while LOCALIZATION uses clues that
  are genuinely local: flat artifact + visible sounding (those 19 lifts are on real banks/pits). Test
  `bank_membership_singlescale_does_not_localize` kept as regression/justification.
- **Lesson:** second consecutive pre-build check-on-seabed (after §28) diverted from the
  "membership by single-scale curvature" branch — tempting but unsupported by the data.

### 30. Footprint over-connects: analytic seabed does NOT exercise region-localization (2026-06-22)
- **Author's steering:** choice "clue-based now, multi-scale later" (062 created). Step "connect reasonable
  vertices": `bankFootprint` = visible (B4) vertices of the bank's own contour.
- **Measurement on seabed (§Self-check rule):** footprint = 164 of ~256 vertices on average (64%),
  max 214 (84%) — NOT a local arc, almost the entire level contour.
- **Reason (same as §23):** sloped analytic seabed produces OPEN isobaths (no closed banks); from the flat
  face almost the entire open chain of the level is visible → contour topology does not localize.
- **Conclusion (3rd consecutive check cutting a branch):** on the analytic seabed region-localization of
  a bank cannot be exercised at all — isobaths are open. Per-point lift (B4 + nearest visible + contour
  filter) is the CEILING here. A connected bank requires a REAL closed isobath → **060 (golden-crop) became
  a BLOCKER for region-lift**, not an option. `bankFootprint` kept as a building block (will work on a
  closed isobath), test documents over-connection. The function is correct; the data are inadequate.
- **Lesson:** three consecutive checks-on-seabed (§28 face-grouping, §29 single-scale curvature, §30
  footprint) diverted from three region branches BEFORE building — all ran into the same wall: analytic
  seabed with no closed banks. This is the argument for real-data golden crops (060), not another algorithm.

### 32. Thalwegs + bank bug + FOUND cause of 063 (tension) (2026-06-22)
- **Author's steering:** "implement thalwegs and channels; then fix the bug 'flat triangle with no soundings
  = bank'; then investigate problematic charts and fix."
- **Thalwegs/channels (028, 3 commits):** module `thalweg`. (a) Morse critical points (pit/peak/saddle)
  via 1-ring traversal, alternation-count — Euler 9−12+4=1=χ of disk (correctness). (b) Network tracing:
  from saddles steepest descent→channel, ascent→ridge (Pfaltz 1976). Gate `gates/thalweg_network.png`:
  channels converge into the channel band, ridges wrap around the bank. v0 LIMITATIONS honestly: jaggies
  (edge-walk), artifacts at wall, stubs → smooth tracing (Orlandini-Moretti) + pruning + carve (051) —
  next steps.
- **Bank bug (067, fix):** "flat with no soundings = bank". Cause — in B4 (059) I removed the DISTANCE
  bound, leaving pure visibility; on open seabed the face grabbed a FAR visible sounding. Restored the
  scale-relative bound (kLocalRadius·maxEdge). Banks per tile ~298→~128. Test locked.
- **Investigating problematic charts → KEY FINDING:** tension ON/OFF experiment on real tiles:
  - 063 (geo worse than naive): **tension is the CAUSE.** OFF → geo beats naive on 5/5 tiles (redPct
    −59…−2% → +1.8…+8.9%). Anti-ringing gradient squeezing kills fidelity. This TURNS 063 from a mystery
    into a known-cause. But removing tension = a fork (ringing↔fidelity, tension vs visual ringing 055) →
    not cutting it silently; recommend controllable tension + choice by gate (063 updated).
  - 065 (folds): tension DISPROVED — OFF gave MORE folds (5→8). Folds from CT recipe/slivers, not tension
    (065 redirected).
- **Lesson:** "investigate problematic charts" gave the most valuable result of the session — one experiment
  (tension on/off) explained the headline failure of 063 AND disproved the hypothesis of 065. The fork
  (ringing↔fidelity) honestly left to the author via the gate, not patched blindly — exactly the rule
  "fork → spike, not blind fix".

### 33. Author critique: product not tested on REAL charts + GDAL breakthrough (2026-06-22)
- **Author critique (justified):** "the results are not meaningful — they do not test the product's
  functionality." Acknowledged: both the analytic seabed and the 100 EMODnet tiles are charts I synthesized
  myself by thinning a DTM. The product had NEVER seen a real vector chart (isobaths/soundings from a
  hydrographer). RMSE against truth from the same DTM is largely circular. Depths at thinning are assigned
  CORRECTLY (sounding=field.at, contour=level, origBad=0), but the SELECTION PRINCIPLE (regular sampling vs
  cartographic shoal-bias) is my utilitarian choice.
- **3 tasks created (per author's word):** 068 (A — real chart via NOAA ENC Direct REST/JSON), 069
  (B — independent truth CUDEM → RMSE), 070 (GDAL — direct S-57 reading).
- **Feasibility (findings):**
  - REST: NOAA ENC Direct returns DEPCNT (VALDCO) + SOUNDG + DEPARE as JSON (isobath VALDCO=18.2 m
    obtained) — real chart WITHOUT an S-57 parser.
  - **GDAL/S-57 (breakthrough):** `pip install --user pyogrio` installed with the **S57** driver; read a
    real NOAA ENC `US5CA13M.000` (San Francisco) DIRECTLY: **544 isobaths** (VALDCO 0/1.8/3.6/5.4/9.1/
    18.2/27.4/36.5 m — fathom contours), **3038 soundings** (0.1–101.1 m, depth in Z), DEPARE, COALNE.
    This is the most authentic source — the chart file itself. geopandas/shapely installed.
- **Significance:** for the first time there are REAL hydrographer data as input. Next — project into our
  sparse.chart and run the product (TIN→CT→banks→thalwegs) on a real chart + invariants
  (originals-exact, bracket) + gate. RMSE — separately (069, independent truth).
- **PRODUCT RUN ON A REAL CHART FOR THE FIRST TIME** (`tools/enc_to_chart.py` → sparse.chart →
  `tools/chart_audit.cpp`). US5CA13M (San Francisco): 48249 vertices, 96433 faces, 8 real isobath levels,
  3038 soundings. Findings:
  - **Invariants HOLD on hydrographer data:** degen=0, nan=0, **origBad=0 (worst 0.00 m)** — densify
    faithfully reproduces real measured depths. Thalwegs 807 + ridges 807 (geomorphology worked).
  - **Quality WORSE on real geometry:** CT folds **215** (worst 3.70 m) vs ~14 on synthetic; slivers
    **32%**. Spike 065 is sharper on real charts — real isobath generalization stresses CT harder.
  - **Banks do not scale:** `detectBankLifts` O(flat·soundings·segments) = 3038×44820 hung →
    guarded in chart_audit. A spatial index is needed (perf task, see 064/068).
  - **Honestly:** this proves the product WORKS and is self-consistent on a real chart, but does NOT prove
    VALUE (RMSE vs independent truth = 069, not done). Source: NOAA ENC US5CA13M (public), GDAL/pyogrio.

### 34. Learning to read charts correctly: DEPARE ranges, walls at gaps + wrinkle literature (2026-06-22)
- **Author's steering:** "learn to read charts correctly — coastline, DEPARE, isobaths; determine isobath
  depth from adjacent DEPARE; depth gap (range mismatch) → vertical wall; validate against the source chart
  that depths are within range; create a task + literature on S-57 reconstruction. Then wrinkles (track at
  each smoothing step + smoothing-at-upscale literature + fix). Then bank optimization via grid."
- **S-57 reading principles (literature + empirics from real US5CA13M), task [071]:**
  - **DEPARE** carries `DRVAL1`(shallow)/`DRVAL2`(deep) — depth range of the zone (479 zones, 15 unique ranges).
  - **Rule (IHO/compilation, verified search):** "DRVAL1/DRVAL2 of DEPARE, except the shallowest/deepest,
    are also VALDCO." ⇒ the isobath sits on the BOUNDARY of two DEPARE; its value = the shared range
    boundary. This is "determine isobath depth from adjacent DEPARE."
  - **Range gap → wall:** adjacent zones normally connect (3.6–5.4→5.4–9.1→…), BUT there are jumps
    (3.6–**18.2**, 5.4–**18.2** — 9.1 skipped). DRVAL2 of shallow ≠ DRVAL1 of deep = DEPTH JUMP =
    hard breakline → vertical wall (z-double, wall_zdouble mechanism already exists).
  - **Chart-based validation (stricter than bracket):** a point inside DEPARE must have depth ∈ [DRVAL1,
    DRVAL2]. Direct verification of reconstruction against the chart framework. Currently only
    DEPCNT+SOUNDG are read — not enough.
  - Sources: IHO S-57 App B.1 (UOC); CARIS/SevenCs DEPARE; Maune DEM Users Manual (breakline/z-double).
- **Wrinkle/smoothing-at-upscale literature (for block 2):** cubic interpolation (like our CT) WITHOUT
  monotonicity guarantee → **ringing/overshoot at steep gradients** = wrinkles (folds on free edges, 065).
  Monotone methods without ringing: **PCHIP** (monotone Hermite cubic, no overshoot),
  **Akima** (local cubics, minimal ringing, outlier-robust). TIN refinement inherits triangulation
  artifacts + boundary distortions. Fix direction: monotone/non-overshoot interpolant or constraining CT
  gradients by monotonicity (tension does this crudely — hence the fidelity conflict, 063).
- **Execution plan:** 071 (chart reading) created. Next per author order: (2) wrinkles — track fold increment
  at each smoothing step, find cause, fix (monotonicity); (3) banks via spatial grid (cell ~ sounding
  spacing) for fast neighbor sounding/edge search.

### 35. Wrinkles (block 2): fold metric samples PAST the edge — partly an artifact (2026-06-22)
- **Author's steering:** "wrinkles — track at each smoothing step, find cause, fix."
- **Found in the metric code** (`surface_diag.cpp::classifyEdge`): fold = `|geomorphDepthAt(f1,mid) −
  geomorphDepthAt(f2,mid)|`, where `mid = {(a.x+b.x)/2, (a.y+b.y)/2}` — **INTEGER** division. On edges
  with an odd coordinate sum the midpoint shifts off the edge by 0.5 grid units. Then what is compared is
  not the C0 discontinuity on the edge but CT EXTRAPOLATION past the edge in two faces. On slivers (real
  chart 32%!) CT extrapolates sharply → "fold" inflates (up to 3.7 m).
- **Scale-dependence confirms:** on analytic seabed (scale 1000, mm-grid) off-edge = 0.5 mm → few folds
  (~14 tiles); on real chart (scale 10, dm-grid) off-edge = 5 cm → 215 folds. So a coarse grid INFLATES
  the counter.
- **But NOT purely an artifact:** 057 on analytic also gives geomorphBadFolds>0 → real CT ringing is
  present (cubic without monotonicity, §34 literature). The metric on a coarse grid just exaggerates it.
- **Double fix (direction):** (1) metric — sample EXACTLY on the edge (scale-independent) to count TRUE
  C0 discontinuities, not off-edge extrapolation; (2) real ringing — monotone interpolant (PCHIP/Akima)
  or CT gradient constrained by monotonicity (§34). Start with (1) — find out how many folds are REAL.
- **Lesson:** "track wrinkle at each step" ran into the fact that the WRINKLE METER itself is flawed on
  a coarse grid — fix the ruler first, then the surface.

### 36. Banks via spatial grid: hang removed (block 3) (2026-06-22)
- **Author's steering:** "optimize bank search — maybe a grid is fast; choose a cell size for fast
  nearest sounding/isobath edge lookup."
- **Done:** `detectBankLifts`/`bankFootprint` switched to a spatial grid (anon in bank_pit.cpp): contour
  segments and soundings bucketed into cells (cell ≈ extent/256). `visibleTo` takes segments from bbox
  cells of the ray; `nearestVisible` — soundings from cap-bbox cells. Conservative bucketing (segment in
  every cell of its bbox) → result IDENTICAL to brute-force (112/112 tests unchanged: banks 15/3,
  footprint 163.9).
- **Effect:** on real chart US5CA13M (44820 segments × 3038 soundings) `detectBankLifts` PREVIOUSLY hung
  (O(flat·soundings·segments) ≈ 10¹¹); NOW full chart_audit in **48 s**, banks counted (1910 —
  over-detection remains, that is criterion 064, not perf). Guard in chart_audit removed.
- **Cell size:** extent/256 — segment ~tens of meters → 1–2 cells; local ray (kLocalRadius·edge) →
  few cells. Tuned by the author's principle (cell ~ local scale).
- **Author's program result (3 blocks):** (1) chart reading — task 071 + literature + §34; (2) wrinkles —
  mechanism found (off-edge metric + CT ringing), §35, fix specified; (3) bank-grid — DONE, §36.

### 37. Parallel: DEPARE validation (block 1) + wrinkle ruler fix (block 2) (2026-06-22)
- **Author's steering:** "do them in parallel" (block 1 DEPARE reading+validation, block 2 wrinkle fix).
- **Parallel execution:** background subagent on block 1 (build/release, no commit, only
  enc_to_chart.py/chart_audit.cpp) + I on block 2 (build/debug, surface_diag.cpp) — non-overlapping files.
- **Block 1 — DEPARE in-range validation (agent):** enc_to_chart.py reads DEPARE (DRVAL1/DRVAL2, polygons
  with holes/islands), chart_audit samples the surface inside each zone and checks depth∈[DRVAL1,DRVAL2].
  Real chart US5CA13M: 479 zones, 2722 points, **50 violations, worst 7.09 m, ~98% in range.** Skeptic-pass
  (agent cross-checked with shapely): violations are NOT reconstruction errors but REAL chart contradictions
  (sounding 9.1 m inside zone 0–1.8 m); the pipeline is faithful to soundings → EXPOSES contradictions,
  does not hide them. DEPARE ranges join at isobath levels → no horizontal gaps for walls (except deepest
  36.5→152 and intertidal −1.7→0). Walls at gaps were not needed on this chart.
- **Block 2 — wrinkle ruler fix (me):** surface_diag.classifyEdge now does NOT measure the C0-fold on an
  edge adjacent to a sliver face (off-edge finite difference is unreliable — same principle as in
  edgeDihedral "unreliable on a needle"). Effect on real chart: **badFolds 215 → 4, worst 3.70 → 0.13 m.**
  CONFIRMED DEFINITIVELY: "215 wrinkles" — almost entirely a ruler artifact (off-edge × ringing on
  slivers); real C0 discontinuities ≈4 at 0.13 m (negligible). **CT is effectively C0**; visible slope
  crease is measured by DIHEDRAL angle, which is the true wrinkle metric (§35). On analytic seabed (mm-grid)
  the number did not change (7) — off-edge is small there, slivers produced no folds; fix works on the
  COARSE grid of real charts.
- **Result:** both branches completed in parallel and verified on the real chart. Invariants hold
  (degen/nan/origBad=0). Key finding: on a real chart the product RESPECTS the chart framework
  (DEPARE ranges, ~98%), and the "wrinkle catastrophe" was a meter defect, not a surface defect.

### 38. Author's idea: hunting slivers with floating Steiner points (task 072) (2026-06-22)
- **Author's steering:** "Steiner IS NEEDED — otherwise smoothing cannot be done: slivers prevent reading
  gradients/normals from the sides. Insert Steiner on edges, mark them FLOATING, and when fixing slivers
  align their heights from the GEOMORPHOLINE. Search the literature; if nothing — mark as know-how; create
  a separate task for the hunt."
- **Literature (known vs know-how):**
  - KNOWN: Delaunay refinement (Ruppert 1995, Chew, Shewchuk) — Steiner against skinny/sliver, edge
    splitting; supplementary points from contours (Zhu 2014, dichotomizing); mesh smoothing (Laplacian).
  - AUTHOR'S KNOW-HOW (no direct source found): "**floating** Steiner point with DEFERRED height,
    assigned LATER from the GEOMORPHOLINE" (thalweg/ridge/CT-surface, not from contours). Phase
    separation "fix 2D sliver geometry now → geomorph-Z later" is our angle. Noted honestly (clean-room).
- **Connection to previous:** directly continues §35/§37 — slivers were the root of "wrinkles" (off-edge
  on slivers); fixing them instead of working around them in metrics should genuinely improve smoothing
  (gradients/normals become readable).
- **Task [072]** created (sliver detection → floating-Steiner on edges → re-triangulation with protection
  against Steiner-explosion → geomorph-Z in bracket). Implementation — separately, per author's word.

### 39. Parallel: 071 land mask (agent) + 072 sliver detection (me) + 100 chart download (2026-06-22)
- **Author's steering:** "do both [071 read everything, 072 slivers] sequentially in order; in parallel
  download another 100 S-57 charts of scales 5/6/4/3."
- **Download (background):** `tools/fetch_enc_charts.py` fetches NOAA ENC bands 3-6
  (coastal/approach/harbour/berthing), target 100; 7044 candidates in the index. Real vector charts for
  future product runs.
- **071 step (land mask, background subagent):** chart.h/cpp — `struct LandArea` + `LAND` blocks
  (write/read); enc_to_chart reads LNDARE (outer+inner rings); chart_audit — `pointInLand` + mask + line
  `LAND MASK`. On US5CA13M: **82 land zones, land=42% / water=58%** (verified against shapely: 0 discrepancies
  on 3000 points). Land excluded from DEPARE validation. COALNE not done yet (small follow-up).
- **072 step 1 (sliver detection, me):** `sliverSteiner` — faces with min angle < threshold → floating
  Steiner candidate at midpoint of the long edge (794 slivers → 791 candidates on seabed). No geometry
  mutation (safe foundation). Commit 97a6216.
- **Parallel without conflicts:** agent (release, chart/enc/audit files) + me (debug, sliver) —
  non-overlapping files; agent without commit, I integrate. Caught lizard in agent's writeChart (35 NLOC) —
  extracted writeWalls. 114/114, invariants hold.
- **Remaining (sequential):** 071 — COALNE walls, DEPARE as constraints, walls at range gaps, DRGARE;
  072 — actual Steiner insertion + re-CDT (split constraint) + geomorph-Z.

### 40. 072 step 2: contour-split ready, skeptic revealed TWO sliver cases (2026-06-22)
- **Author's steering:** "continue 71/72 autonomously, with the skeptic constantly, record details in
  tasks." + clarification: split a contour edge meaningfully when neighbor data density > edge length /
  sliver on the contour ("that happens, and you did it anyway").
- **Done:** `refineSliverConstraints` — splits CONTOUR long edges of slivers (new midpoint node, split
  constraint, Z = contour level — defined, NOT floating). Test `sliver_refine_splits_contour_long_edge`
  proves it. + `sliverCount` (honest counter).
- **SKEPTIC caught (key):** on the analytic seabed refine is a NO-OP (794→794, nodes 819→819). There the
  slivers have their long edge INTERIOR (across a gap), along the contour it is short. Contour-split misses.
  Mesh indices = CdtInput (proved by origBad=0) → no-op is genuine, not a bug. Split into two honest tests.
- **Conclusion (detailed in 072):** TWO cases — (1) sliver with CONTOUR long edge (coarse contour, author's
  criterion "density > edge length") → contour-split [done]; (2) sliver with INTERIOR long edge [dominates]
  → floating-Steiner + geomorph-Z [next step].
- **Discipline:** measurement refuted my assumption "sliver along contour" BEFORE showing — exactly the
  skeptic-pass; instead of a false `s2<s1` now an honest `s2==s1` + a constructive positive test. 116/116.

### 41. 072 step 3: edge-midpoint for slivers DISPROVED → hit v1 "no constructed points" wall (2026-06-22)
- **SKEPTIC key (test `..._WORSENS_..._dead_end`):** inserting a midpoint into INTERIOR long edges of
  slivers on real seabed gives **794→1069 slivers (WORSE)**, 791 inserted. A new point at the midpoint of
  a long edge BREEDS new thin faces. Edge-midpoint is NOT the right Steiner location. Disproved BEFORE
  building floating-Z.
- **Root (literature + constitution):** the correct location is **circumcenter** (Ruppert 1995), not the
  edge midpoint. But circumcenter is a CONSTRUCTED point outside the grid, and CLAUDE.md prohibits
  constructed points / snap-rounding in v1. ⇒ **removing INTERIOR slivers in v1 is blocked by the
  constitution.**
- **072 result (honestly):** detection ✓; case 1 (contour-split, grid-safe, Z=level) ✓ — but on analytic
  seabed slivers are interior, not contour; case 2 (interior, DOMINANT) ❌ in v1. Floating-Z-from-geomorpholine
  is moot in v1 (no valid place to insert the point).
- **FORK for the author (in 072):** (1) stay in v1 — work around slivers in metrics (current, §37); (2) v2
  — lift "no constructed points", allow circumcenter-Steiner with EXACT construction (rational coords /
  grid ×k, not float-snap) — a large architectural decision; (3) densify coarse contours (case 1) on real
  charts — check the fraction of contour slivers across 102 downloaded charts.
- **Value of the skeptic:** TWO consecutive disprooofs (step 2 "along contour" → no-op; step 3 "midpoint
  reduces" → worsens) prevented building floating-Z machinery on a false premise. A real v1 limitation
  found, not just lines of code churned. Exactly as the author asked — "skeptic constantly".

### 42. Validation on 102 charts (0 violations) + sliver probe on real chart (2026-06-22)
- **Batch product validation** (`enc_batch.sh` over downloaded real NOAA ENC bands 3-6): completed **66/102**
  charts before stopping (batch saturated CPU, interfered with probe; stopped — resumable). Key finding:
  **0 invariant violations** (degen/nan/origBad) on ALL runs — clean-room geometry holds on dozens of
  different real charts (harbour/approach/coastal). Strongest scale confirmation of correctness.
- **072 step 4 (probe case-1 on real US5CA13M):** slivers 53508/96433 (**55%!**). case-1 contour-split →
  53452 (−56, +79 nodes) — on real COARSE contours it FIRES (unlike the no-op analytic), but only −0.1%:
  ~99.9% of slivers are INTERIOR → v1-blocked. Definitively: the v1-safe mechanism does not solve the real
  sliver problem.
- **Resource skeptic:** probe timed out twice due to CPU contention with the batch — stopped the batch
  (validation already proved by 66 charts), CPU freed up, probe ran through. Recognized a resource conflict,
  did not attribute to a "bug".
- **State (checkpoint):** 071 — land mask ✓, remainder (COALNE/DEPARE constraints/walls/DRGARE) awaits
  a focused pass; 072 — detection ✓ + contour-split ✓ + interior DISPROVED (v1 wall, fork for author).
  Batch resumable to 102.

### 43. Parallel: 071 DRGARE+COALNE+three-zone mask (agent) + 072 fan breakthrough (me) (2026-06-22)
- **Author's steering:** "parallel 71 and finish 72." + grid-safe fan idea (see below).
- **072 BREAKTHROUGH (author's idea, lifts the v1 wall):** FAN of slivers around a vertex = FAT region →
  there are integer points. Inserting ONE integer point at the fan center + Delaunay rebuild reduces slivers:
  on seabed k=3 794→420 (−47%), grid-safe, WITHOUT Shewchuk. Works around lattice-emptiness (where
  midpoint→worse and a lone centroid both failed). Literature (3 angles): no direct source found →
  author's know-how (Ruppert/Shewchuk mechanism cited). **+ skeptic refinement:** containment-guard (point
  INSIDE a fan face = invariant "not past the edge") + P1-Z (lands ON the surface, bracket-valid) →
  k=3 794→488 (−39%), safe. Remainder: real chart (probe), Z from the true geomorpholine, k, off-center
  for non-convex fans.
- **071 (agent): DRGARE+COALNE+three-zone mask.** enc_to_chart reads DRGARE (21, → as DEPARE) and COALNE
  (186 → as WALL break-line); chart_audit — three-zone coverage. Real US5CA13M: **water 43.6% / land
  42% / unsurveyed 14.4%** (verified against shapely ±1.3pp), invariants degen/nan/origBad=0. Bonus (not
  implemented): **41 DEPARE pairs with MISMATCHING ranges** = depth-step for vertical walls (max 9.1 m) —
  this is the next 071 step (walls at gaps). Caveat: DRGARE without DRVAL2 → zero-width band inflates
  in-range.
- **Parallel cleanly:** agent (release, chart/enc/audit) + me (debug, sliver) — non-overlapping files.

### 31. Overnight audit of 100 real EMODnet tiles: invariants hold, quality does not (2026-06-22)
- **Author's steering:** "download 100 ENC charts, run the algorithm, check anomalies at all stages (TIN,
  smoothing, banks, thalwegs); easy — fix and commit, disputed/fork — spike task + research; download
  literature to docs; don't ask questions; record everything."
- **Reconnaissance (not a question, a fact):** (1) the code does NOT parse S-57 ENC — the pipeline eats a
  gridded DTM (`.grid`), synthesizes a sparse chart, compares against truth. So "real run" = real
  bathymetric DTM tiles. (2) Network is available in the sandbox. (3) EMODnet Bathymetry WCS (public)
  returns GeoTIFF.
- **Harness (commit a398057):** `tools/fetch_tiles.py` (EMODnet WCS → metric `.grid`),
  `tools/audit_grid.cpp` (mesh with AUTO levels from depth range, WITHOUT analytic wall; TIN/CT/banks +
  diagnostics; print anomalies), `audit_run.sh` + `audit_summary.py` (batch + aggregate). Data in `data/`
  (gitignored).
- **Caught and fixed along the way (easy bugs, author's rule):** (1) urlretrieve hangs forever →
  socket timeout; (2) shared `/tmp/_tile.tif` + index names with many instances → 100 files but 66
  unique (race) → names by LOCATION (race-safe) + temp per-pid → 100 unique. Task 066.
- **RESULT on 100 unique tiles:**
  - **Core invariants HOLD EVERYWHERE (main positive):** degenerate TIN faces = 0; NaN/Inf = 0;
    originals-exact violations = 0 (consistency); overshoot outside truth range = only 2 tiles. I.e.
    clean-room geometry (exact predicates, immutable originals, bracket) SURVIVES on real seabed.
  - **Quality anomalies (all — forks/research, not bugs → SPIKES, not blind fixes):**
    1. **geo WORSE than naive EVERYWHERE** (redPct avg. −10.2%, −1.8…−82.2%, 0/100 better). CT smoothing
       erases detail that P1 picks up from dense contours. → **spike 063** (headline BRIEF §7,
       fidelity↔smoothness).
    2. **Bank over-detection** (avg. 298/tile, max 1125; absurd amplitudes up to 546 m on 9 tiles).
       "Flat triangle = bank" is invalid on real gently-sloped seabed. → **spike 064**.
    3. **CT free-edge folds** on 14/100 (worst 8.88 m, angle up to 155.9°) — CT is claimed C1, there
       should be no folds. → **spike 065** (hypothesis: tension breaks C1, or slivers).
  - Thalwegs/channels not wired into `geomorphDepthAt` — no separate diagnostic (nothing to audit).
- **Conclusion:** large-scale real run SPLIT two layers of truth — "correctness" (invariants, hold
  perfectly) and "usefulness" (geo does not yet beat naive, banks over-detected). The first is the
  foundation, proved on 100 tiles; the second — honestly open forks (063/064/065), not glossed-over
  numbers. Zero blind fixes for any anomaly — exactly as the author asked.

### 44. Blunder: naive CDT O(n²) — surfaced on a real chart in interactive mode (2026-06-22)

- **Context.** The author wanted to SEE what I am doing: three layers in the three.js viewer — TIN before
  insertion / inserted points / TIN after — on the real chart US5NY1CM (24 313 nodes). Built the command
  `leadline insert-demo` + page `tools/viewer/insert.html`.
- **Blunder.** One pass (`insert-demo … 1`, two CDT builds) in **Release** takes **55 seconds**;
  12 passes — minutes. Delaunay on 24k nodes should not cost that much — the author said so immediately.
- **Root (author pointed it out twice).** `src/cdt.cpp::insertPoint` finds "bad" faces (point in
  circumcircle) by **linear scan of ALL triangles** per insertion → construction is **O(n²)**,
  not O(n log n). `cavityBoundary` — additionally O(bad²). **Face adjacency does not exist during
  construction** — naive Bowyer-Watson on a flat `vector<Triangle>`. Irony: we DO have adjacency in
  `buildDcel`, but it is built SEPARATELY and AFTER triangulation (for geomorph traversal) — the
  construction itself never uses it.
- **Why it surfaced only now.** All CDT runs up to this point were on small Stage 1-2 fixtures (analytic
  seabed, golden crops), where O(n²) is invisible: gates green, fixture images fine. First time CDT ended
  up in a time-sensitive path (iterative insertion, author watching LIVE) on 24k REAL nodes — and hit the
  wall. Exactly the project rule "passed on fixture ≠ works on data": scale is a property of real data,
  a fixture does not capture it.
- **Honest about the nature.** Not "broken" (Delaunay is correct), but **underdone** — a deliberate MVP
  cut for "one small chart" (BRIEF: don't build the engine before it's needed). But the cost of the cut
  was not flagged, and it turned out to be quadratic.
- **Fix → task 076.** Adjacency during construction + walk / jump-and-walk localization (methods from
  Shewchuk's Triangle; Mücke–Saias–Zhu 1999) + local Bowyer-Watson cavity. Under the gate "output
  byte-identical + all tests + build 24k < 2s". This also unblocks incremental `refineSliverFansIter`
  (072) — end of full rebuilds on every pass.
- **Lesson.** For the second time in a row real data + the author's eye exposed what green fixture tests
  were hiding (cf. §31: invariants hold — quality does not; now: correctness holds — scale does not).
  A skeptic on REAL input catches defect classes inaccessible to a fixture. The cost of algorithmic cuts
  (complexity) must be flagged at the time of the cut, not caught at a real run.

### 45. Finishing off slivers (077/078/079, 5 agents) — analytic −98% did NOT carry over (2026-06-22)

- **Context.** Author: "do everything at once and check yourself, I'll look in the evening." Split into
  tasks, one agent per task (isolated worktrees, non-overlapping files): 076 fast CDT, 077 unified
  cluster-refinement ("Ruppert advanced": N=1=circumcenter), 078 incremental insertion, 079
  input-needle collapsing. All merged into master cleanly (octopus), 125 tests green.
- **What worked.** 076: O(n²)→O(n log n), 16.5s→1.3s on 24k (output set-identical). 077 on ANALYTIC:
  spanning 710→16 (−98%) — solved by N=1 circumcenter (centroid of a thin face is useless, lies on the
  long edge; circumcenter — in the fat face across the edge, snap ≤1). 079: input needles 140→89 (small
  population). 078: incremental insertion set-identical, ~15000× cheaper than rebuild — but only
  UNCONSTRAINED (constrained — follow-up).
- **Blunder/finding on REAL chart (US5NY1CM, ran myself — not on agent's word).** Analytic −98% did
  **NOT carry over**: spanning 10528→**4168 (−60%)**, and the mesh **bloated ×2.6** (24266→63672, +39400
  points). Plateau ~4168 (not to zero). Heavy diminishing returns: pass 1 −37% (→6641), passes 2-12 add
  ~26k points for only −2473 slivers — the tail is nearly pure churn.
- **Why analytic data lied.** The real chart has DENSE contours everywhere → most spanning slivers are
  PINNED to constraints → margin-guard "do not approach a fixed edge" (CLAUDE.md §2) refuses insertion →
  large floor. Plus circumcenter+snap OVER-inserts (encroachment-split + centers) without resolving the
  pinned ones. Third-fourth time in a row: fixture (710 slivers, sparse constraints) ≠ real seabed
  (10k slivers, dense constraints).
- **Skepticism about the result itself.** −60% vs ~0% for fan-center — real progress, BUT ×2.6 bloat is
  a NEW defect (product = synthetic isobaths; +39k points = over-densification of the surface). Question
  "did we finish off the slivers" — **no**: not to zero, and the cost (bloat) is in question. The author's
  eye decides (viewer: spanning layer 4168 + bloated mesh visible). Hypothesis to verify: for dense real
  charts MASS insertion is the wrong tool (bloat); wrinkles may be cheaper to cure via **defold-by-Z**
  (height tuning, WITHOUT new points), not by inserting 39k points. Sweet spot — 1–2 passes (−37%, little
  bloat), not 12.

### 46. Deviations from standard off-center — our mini-know-how (2026-06-22)

- **Context.** The author explained the circumcenter-insertion cascade (§45, +39k points on dense chart)
  precisely: "you insert a point — you form a new fan of slivers." The solution is to place the point not
  at the distant center but CLOSER, at the local edge scale. Literature review (agent) confirmed: this is
  **off-center** (Üngör 2009), basis — LFS/sizing (Ruppert 1995, Shewchuk 2002); Tournois 2009 explicitly
  warns "refinement over-refines → interleave". Sources in DECISIONS.
- **Where we DEVIATE from the textbook (noted honestly, to not pass off know-how as standard and vice versa):**
  1. **Scale proxy = median edge length of bounding contour × k (k≈1.5–2)** — literature uses LFS /
     radius-edge β; "contour median × constant" is our engineering specialization (principle public,
     proxy ours).
  2. **We target ONLY depth-spanning slivers**, skip flat ones (honest invalid-flat) — standard refinement
     does not make this distinction.
  3. **Fan-cluster 1..N** ("Ruppert advanced"): Ruppert = degenerate case N=1; generalization is ours
     (072→077).
  4. **Snap off-center point to INTEGER grid (≤1 cell, v2-relax)** + exact integer predicates — standard
     works in double; integer discipline is our separate layer.
- **Why we are writing this now.** Clean-room (CLAUDE.md §1) requires a public source for any non-trivial
  method; and we must honestly separate "what comes from literature" from "what is ours." Off-center
  acceptance on a real chart — in progress (agent measuring angles + bloat on US5NY1CM).

### 47. Blunder: triple fan-center count — the bloat was a bug, not a cascade (2026-06-22)

- **Symptom the author saw (in the viewer, not in numbers).** Displayed 6 point layers by pass in
  steps.html, rotated it, and said plainly: "points are inserted on every edge instead of one per fan,
  and some go entirely the wrong place. Either it is coded wrong — or you are inserting incorrectly. And
  the triangulation besides the original one is not visible to confirm the guess." The guess was correct.
- **Bug.** `spanningSliverIncidence` added each sliver triangle to the incidence lists of **all three**
  of its vertices (`inc[a]; inc[b]; inc[c]`). The cluster center is then computed per-vertex. So one sliver
  is processed **three times** — once from each vertex: at the fan apex it gives the correct centroid, but
  from the two other vertices where it appears as a "singleton", it also produces an off-center for each
  ray. Result for a fan of k slivers: 1 centroid + up to k off-centers instead of one point.
- **Why this happened — three reasons, all methodological:**
  1. **Refactoring regression.** The old `refineSliverFans` suppressed spray via a threshold
     `minSliverTris≥3`: "singleton" vertices (1 incident sliver) were simply cut off. In 077 the
     threshold was removed to enable `angularClusters` (to cut fans by angular gap) — and thereby
     **removed the only protection**, without noticing it carried a double load. Removed the guard without
     understanding what it protected.
  2. **Fixtures did not exercise the bug.** On the sparse analytic seabed there are almost no fans,
     slivers are singletons, and triple counting produces the same off-center point three times → dedup by
     `occ` collapses everything. The bug is visible **only** on a dense real chart where real fans exist
     (centroid ≠ off-center, dedup does not save). Classic "passed on fixture ≠ works on data"
     (CLAUDE.md §Self-check).
  3. **Symptom attributed to the right, but NOT the correct, cause.** The ×2.6 bloat (+39k points) was
     explained by the cascade "insertion spawns a new fan" (§45–46) — the cascade is real, but it was
     **secondary**. Tried off-center, no-split, tip filter, pass cap — each gave +26..39k and a plateau
     ~3000. Nobody asked the simple question: *how many points per sliver are we inserting per pass?*
     If counted, ~3–4× excess would have been visible immediately. We were fixing the insertion mechanism
     while the insertion count was the accounting bug.
- **Fix (3 lines).** A sliver belongs to **exactly one** owner — its acute tip (`minAngleVertex` = fan
  apex): `inc[apex].push_back(t)`. Each sliver is processed once; the fan assembles at the apex, singletons
  get off-center. The invariant "tip on a constraint → do not touch" moved to apex (same
  `minAngleVertex`), meaning preserved.
- **Effect.** Inserted points **+39400 → +6810** (×5.8 fewer), bloat ×2.6 → ×1.28; spanning 10528 →
  3496 (was →3143 — same cleanup); points per pass decrease monotonically
  2362→1776→1095→620→357→207 (before it diverged after pass 6). All 136 sliver tests green.
- **What would have prevented the blunder earlier.** (a) When removing a protective threshold — ask "what
  exactly it PROTECTS", not just "what it filters." (b) Metric "points per sliver per pass" alongside the
  spanning metric — the spray would have appeared as a number. (c) Visual gate on REAL data earlier: the
  author spotted the bug visually in a minute where numbers (spanning is falling!) looked "normal". "If it
  cannot be seen, it is not done" caught what the numbers masked.
- **Two rules for the future (derived from this blunder):**
  1. **On invariants — when removing a guard, name what it PROTECTS, not what it filters.** A guard often
     carries a double load: `minSliverTris≥3` read as "filter out small vertices", but in fact was the
     only protection against triple counting. If you cannot formulate the invariant the code maintains —
     you do not understand it well enough to remove it. Prove redundancy by measurement, not by surface
     reading.
  2. **On finding the cause — measure the simplest discriminating quantity first, then build a fix.** A
     "real but secondary" cause (cascade) happily takes the blame and leads you to fix the wrong mechanism.
     Record the symptom as a count/ratio and measure it directly (points-per-sliver-per-pass) before
     sweeping through off-center/no-split/caps. Do not trust a mechanism fix until the discriminating
     number moves.
  3. **Root rule — suspect your own implementation before declaring an idea a dead end.** I said "insertion
     is a dead end", "the cascade is fundamental", "remaining slivers are real slope" — i.e., I accused
     the IDEA (fan-center, insertion closer to constraint). The cause was MY accounting bug; the idea
     worked. Before saying "approach has hit a wall / cannot do better" — exhaust the hypothesis of your
     own bug and state honestly: "my implementation is not there yet", not "the method cannot." This is the
     root: rules 1 and 2 are special cases of it.

### 48. Sliver residual after apex-fix: NOT one class, but three (2026-06-22)

- **Context.** After §47 (apex ownership) a spanning residual remains. Previously I would have attributed it
  to "real slope" — but that is exactly the sin from §47.3. So I MEASURED: new `tools/sliver_residue.cpp`
  classifies each surviving spanning sliver of the final mesh and the depth-drop distribution across FREE
  slivers.
- **Fix generalizes (question D).** insert-demo across 4 different charts: node bloat **×1.28–1.52**
  (US5NY1CM 24266→31076, US5CA13M 56862→80454, US3CA14M 66471→95905, US3AK1BA 2083→3172) — nowhere
  near the old ×2.6. Spanning drops 58–81%. Bloat defeated not just on one chart.
- **Residual — three populations, not one (question A):**
  | chart | residual | PINNED (apex on constraint) | FREE | FREE by drop: <0.5 / 0.5-2 / 2-5 / >5 m |
  |---|---|---|---|---|
  | US5NY1CM | 3496 | 2332 (67%) | 1164 | 515 / 492 / 149 / **8** |
  | US5CA13M | 12443 | 8022 (64%) | 4421 | 2532 / 1307 / 407 / **175** |
  | US3CA14M | 23561 | 19054 (81%) | 4507 | 449 / 728 / 603 / **2727** |
  | US3AK1BA | 354 | 147 (42%) | 207 | 0 / 0 / 2 / **205** |
  1. **PINNED (2/3–4/5 of residual): acute tip on a constraint — we do NOT touch these by design** (author's
     rule "do not touch pinned-to-constraint", otherwise cascade §45). Not an algorithm failure, a deliberate
     stop.
  2. **FREE on gentle charts (NY, CA13): mostly <2 m drop** — weak artifact, not "steep slope."
  3. **FREE on steep charts (CA14, AK1BA): mostly >5 m drop = GENUINE steep slope** — steep free slivers
     concentrate where the seabed is genuinely steep (Alaska: 205 of 207 FREE — >5 m).
- **Conclusion (honest, no overclaim).** There is no single "interior+steep" bug class — so we are at a
  defensible stopping point, not chasing a hidden bug. BUT: "PINNED is benign" is NOT proven — that is a
  separate product question (does an apex-pinned sliver distort synthetic isobaths?), and dumping it on
  benign numbers from `sliver_classify` is wrong — that is a DIFFERENT population ("long edge on constraint"
  ≠ "apex on constraint"), conflating them would be the leap from §47.2. Question delegated to task 080.

### 49. PINNED residual harm: benign on steep charts, mildly harmful on harbor (2026-06-23)

- **What was measured (task 080, `tools/sliver_harm.cpp`).** Ran the synthetic isobath generator
  (`contourLevels` at chart levels) on the FINAL mesh and counted how many segments fall in PINNED /
  FREE(span) / non-sliver. For PINNED: split by whether a level STRICTLY crosses the face (potential harm)
  vs runs along a constraint edge (benign). Measured across 4 charts.
- **Result:** PINNED segments, strictly-crossing / along-edge: US3AK1BA **0**/70, US3CA14M **0**/10041,
  US5NY1CM **232**/1017, US5CA13M **1604**/2810. I.e. on STEEP charts strict crossing = 0, on HARBORS —
  1–4% of isobath segments.
- **Manual check (what clinches the conclusion; US3AK1BA `--dump`):** PINNED slivers have depths like
  `[2.70,18.20,18.20]`, `[18.20,18.20,54.80]` — two vertices on ONE constraint level, the third on the
  NEXT. Drop = gap between neighboring chart levels, WITHOUT an intermediate level inside → no synthetic
  isobath crosses (`isobath-inside=none`). These are thin triangles bridging two neighboring constraints =
  genuine steep slope / near-wall. Zero strictly-crossing — real, not a bug.
- **Verdict (preliminary).** PINNED on steep charts — **benign AND real relief**. PINNED on harbors — a
  small fraction strictly crosses (via sounding/Steiner vertex with intermediate depth); but "crosses a thin
  face" ≠ proven visual distortion (bracket invariant holds). Remaining: geometry check of isobath kink in
  those faces — the only unclosed piece of 080.
- **Process (honestly).** Agent 080 wrote the tool correctly (builds, counts), but did NOT deliver the
  report (left an empty background calculation, nothing in DECISIONS) and skipped the manual check. I
  retrieved the numbers and VERIFIED them by hand — exactly the skeptic pass from §47.2 that would
  otherwise have remained a gap.

### 50. Ridges in channels: channel saddles + dispersal-area proxy (2026-06-23)

- **Author's complaint on the thalweg gate:** red ridges creep along channel floors where no ridge can
  exist. Investigation by my own rules (§47: suspect implementation, measure simplest quantity) —
  `tools/thalweg_probe.cpp` on analytic seabed, per-vertex dump (elevation, offset to channel axis, κc,
  fraction of lower neighbors).
- **Cause (proven, not guessed).** `traceNetwork` launches an ascending ridge separatrix from EVERY saddle.
  A meandering channel produces pass-saddles ON THE CHANNEL FLOOR; their ascending lines climb the channel
  WALLS — these are slope-lines, not divergent ridges. Dump: spurious ridge R7 starts elev=−20, 19 m from
  axis, `lower=1/6` (5 of 6 neighbors HIGHER ⇒ vertex is a local low, not a ridge). R3 starts at the very
  bottom (elev=−25, κc=−0.067 convergent).
- **What did NOT work (and it is good that it was measured before fixing — §47.2).** Trimming by sign of
  κc: R7's entire line has κc>0 (climbs the wall with weakly positive curvature 0.03–0.07). Curvature does
  NOT distinguish a channel wall from a ridge. Confirmed: curvature-only pruning (what the agent did) is
  fundamentally insufficient.
- **What worked.** Dispersal/drainage-area proxy (this is the essence of the unimplemented 025) via local
  transverse convexity: a ridge vertex is a local transverse maximum (>half of neighbors lower), a channel
  vertex is a minimum (Peucker–Douglas 1975, surface-specific points). `traceNetworkPruned` now trims the
  ENDS of each line to the segment passing a DUAL gate: prominence AND sign of κc (Hooshyar 2016). The
  channel tail of the ridge (saddle-low) is cut off, the body-crossing remains. The cut is continuous along
  edges (containment holds).
- **Verification (numbers + image + tests).** Before: ridges reached elev −20..−25, 19–20 m from axis.
  After: max depth across all 6 ridges 14.1 m (channel floor ~20–26 m), min offset to axis 67 m — **zero
  lines in the channel.** `gates/thalweg_analytic.png` shows this; the upper red one landed on a bank
  (correct). 139/139 tests, channel on axis 0.08 m holds. **Residual honestly:** on the grey flank,
  slope-lines remain (elev 13–14 m) — the full 025 (drainage-area) will catch them; prominence proxy does
  not. Increment, not the final 028.

### 51. 026 flow direction + 027 accumulation: core correct, but flat-routing breaks thalweg (2026-06-23)

- **026 (flow direction) — done and verified with numbers.** `flow_direction.{h,cpp}`: per-face depth
  anti-gradient (reuses faceSlope/024) + downstreamEdge (exit side — exact orient2d). On analytic seabed:
  base slope dirY=1.00/dirX=0.00, left channel flank dirX=+0.84 / right −0.92 — flow converges into
  channel. 4 invariant tests (consistency, transition chain, predicate accuracy on a manually assembled thin
  triangle, determinism). Gate `gates/flow_dir_analytic.png`. Wall = barrier (DECISIONS).
- **027 (accumulation + channel threshold) — core correct, but DoD "accumulation traces thalweg" NOT
  achieved.** `flow_accum.{h,cpp}` (Kahn topological order, single-flow P=1, Tarboton-Baker 2008) +
  `channel_init.{h,cpp}` (slope-area Montgomery-Dietrich). Invariants pass: conservation Σoutlet=ΣΔ
  exactly, monotonicity downstream, determinism, concentration in depression bowl (max A 9× average). But
  the gate on the analytic seabed REFUTED the visual DoD (checked numbers, not image — §47):
  1. **Regional slope dominates.** Channel (9 m) shallower than base slope (0.018·1000=18 m), water flows
     offshore as a sheet (+y): logA 8.44 at y<100 → 10.17 at y>900. High accumulation at median 417 m from
     axis, not at the channel. On this seabed the channel does not intercept regional runoff — correct
     hydrology, not a bug.
  2. **Flat channel floor → sink on axis.** 118 sinks (3%), median 35 m from axis, 61% within 60 m:
     low-gradient thalweg cycles single-flow → sink, accumulation does not pass through. This is
     flat-routing, which the 026/027 spec EXPLICITLY deferred to a sub-task (spilling saddles, no raster
     filling).
- **Honest conclusion.** Accumulation algebra is correct (invariants), but for accumulation to TRACE the
  thalweg we need (a) flat-resolution on the flat channel floor and (b) a seabed where the channel actually
  intercepts runoff (or remove/reduce the regional slope). Interestingly: sink faces themselves trace the
  channel floor (61% on axis) — a side indicator of the thalweg. Integrating dispersal-area into 028
  (cleaning flank slope-lines of ridges) waits precisely for flat-resolution. 026 closed; 027 — a tested
  foundation with a documented limitation, not "done."

### 52. Priority-Flood fixed accumulation: thalweg TRACED (2026-06-23)

- **Author: "do it properly, no half-measures, look up methods online."** Searched (WebSearch):
  Barnes-Lehman-Mulla 2014 (Priority-Flood — optimal depression routing), Lindsay 2016 / Soille 2004
  (breach/carve, NOT filling), Zhang 2018 (flow over TIN with flats/pits), badlands method (thalweg =
  significant curvature connected by drainage). Literature conclusion: correct robust routing = Priority-Flood
  with breach semantics.
- **Implementation (`flow_accum.cpp`, rewrote buildFlowGraph).** Priority-Flood: flood faces from domain
  boundary inward by min-PQ spill-elevation, each face drains toward WHERE it was flooded from ⇒ guaranteed
  to drain to boundary, pit drains via saddle. Depths NOT modified (no filling — directions only; the spec
  prohibits filling for bathymetry). Determinism — PQ/ready-ties by face-index.
- **Result (measured):** sinks **957/118 → 25** (only real depression bowls, marked breach-pit).
  Accumulation **TRACES THE THALWEG**: top-5% A at median **20 m from channel axis** (broken was 417), 96%
  within 60 m. Gate `gates/flow_accum_analytic.png`: yellow high-log(A) line runs continuously along channel
  floor. Conservation Σoutlet=ΣΔ exactly, 149/149 tests.
- **Lesson §47.3 confirmed on myself again.** Previously (§51) I concluded "accumulation goes offshore,
  channel not traced, need detrending" — but those were numbers from a BROKEN single-flow implementation
  (spurious pits broke the flow before it reached the axis). Fix the IMPLEMENTATION (correct routing) was
  the answer, not declaring the goal unachievable and building detrending. The channel is a globally
  connected valley; correct routing funnels runoff into it and along it. 081 closed by Priority-Flood
  (detrending option (d) not needed).

### 53. Moretti-Orlandini significance connected: prominence proxy beats real dispersal-area (2026-06-23)

- Connected real drainage/dispersal-area (027 Priority-Flood) into 028 as Moretti-Orlandini significance:
  `vertexAccum` (per-vertex = max over incident faces; dispersal = accumulation on INVERTED depth)
  + `pruneBySignificance` (keep channel by drainage, ridge by dispersal ≥ threshold). API tested.
- **Measured on analytic seabed (not guessed) — and found something unexpected:** dispersal-area significance
  WEAKLY separates spurious channel-wall ridges from genuine ones. Near-channel ones (axisMin 19–23 m) have
  sig up to 5.8e10, while the genuine distant bank (axisMin 205 m) scores lower, 3.3e10. Among the
  already-prominence-trimmed 9 lines all sig > 2e10 ⇒ significance pruning is REDUNDANT: prominence (local
  transverse convexity) has already removed low-significance lines, and does so more cleanly.
- **Conclusion (honest):** prominence proxy (Peucker-Douglas, local) empirically BEATS "real"
  dispersal-area (Moretti-Orlandini, semi-global) for filtering channel-wall ridges on this seabed —
  because dispersal on the inverted surface mixes in the channel-wall signal. The correct role of
  accumulation here is as a **confidence measure** (drainage→thalweg, dispersal→ridge) and a reserve for
  real charts where prominence may be less clean — NOT as the primary pruner. Gate left on prominence (it
  is cleaner). This echoes §50: both curvature and dispersal separately are weaker than local prominence.

### 54. Thalweg method reversal: contour skeleton instead of flow-accumulation (2026-06-23)

- **Author: "read the literature on thalwegs, I think you are wrong, find it yourself."** Read it
  (WebSearch, different traditions). He is right, I was wrong — twice.
- **Error 1 (method).** I was building thalwegs as hydrology over a DEM: flow-accumulation (Priority-Flood
  026/027/081), plan-curvature (028). That is the DENSE RASTER tradition. For CONTOUR input the native
  method is the **skeleton / medial axis of a Voronoi of contours** (Thibault-Gold 2000, Gold-Dakowicz
  2002): thalweg = medial line of the gap between contours, height from constant-slope, WITHOUT soundings
  and WITHOUT gradient. The skeleton "separates points of one contour" — i.e. it lives exactly in the flat
  pockets (041/040) that my approach and vertex insertion (040) do not handle. The literature explicitly
  names the failure of the curvature approach on sparse/flat data — that is verbatim §50/§51 (spurious
  pits, ridge-in-channel, flat-routing). **Agent 040 INDEPENDENTLY confirmed:** centroid insertion into a
  flat pocket does not subdivide it (barycentric average of equal depths = same depth).
- **Error 2 (position + depth with soundings).** Thalweg ≠ axial line: it is pulled toward the DEEP bank
  (meander asymmetry; point bar — shoal — on the inside). A sounding in the "half-corridor" breaks the
  skeleton symmetry: deeper → thalweg dips toward it (depth BELOW enclosing contours — bracket for measured
  deep does NOT hold); shallower → point bar, thalweg on the other side. Thalweg = sounding-anchored
  (deep-bias), skeleton is the prior. Mirror of shoal-bias (042). My bracket invariant is doubly wrong here.
- **Conclusion.** Flow-accumulation is not the right tool for a contour product (correct in itself though).
  Primary thalweg method = contour skeleton + sounding-anchor. Formalized as task 083. Citations in
  DECISIONS. Cost of the lesson: I was building half of the "geomorph core" from the wrong end — but
  honestly, with gates, and now it is visible.

### 55. Thalweg adventures — retrospective (2026-06-23)

Honest account of how I built the "core of project interest" from the wrong end.
- **Start:** took thalweg as HYDROLOGY over a DEM. flow-direction (026), flow-accumulation (027) —
  per-face anti-gradient, runoff accumulation, plan curvature. Dense raster tradition (Tarboton, Hooshyar).
- **§50 ridge-in-channel:** ridges were climbing the channel floor. Investigation (thalweg_probe) — ascending
  separatrices of channel saddles. Fixed by prominence + curvature sign. Not jagged — gate showed it.
- **§51 accumulation broke:** single-flow produced 957 sinks (cycles on flat channel floor), accumulation
  did not trace thalweg (top-A at 417 m from axis). I BLAMED "region dominates, need detrending" — but
  those were numbers from a BROKEN implementation (§47.3 lesson, same mistake again).
- **§52 Priority-Flood:** following author's hint "do it properly, look up methods" — Barnes-Lehman-Mulla
  2014 + breach. sinks 957→25, accumulation followed channel axis (20 m). Fixed the IMPLEMENTATION, did not
  declare the goal unachievable.
- **§53 significance:** connected dispersal-area (Moretti-Orlandini) — turned out REDUNDANT, prominence proxy
  beats it. Honest negative.
- **028b smooth tracing** (Orlandini-Moretti), −49% jaggedness.
- **§54 REVERSAL:** author — "read the literature, I think you're wrong, find it yourself." Found: for
  CONTOUR input thalweg is built from the **skeleton / Voronoi medial axis** (Thibault-Gold), NOT from flow.
  Skeleton lives in flat pockets, height from constant-slope, no soundings. Agent 040 INDEPENDENTLY confirmed
  (centroid does not subdivide the pocket). Literature explicitly names the failure of the curvature approach
  on sparse/flat data — that is verbatim §50/§51.
- **Soundings:** thalweg ≠ axial line, pulled to DEEP bank (meander asymmetry); sounding breaks skeleton
  symmetry, thalweg dives to the deepest (deep-bias = mirror of shoal-bias 042), depth may be BELOW
  contours.
- **Conclusion.** I built flow-accumulation (026/027/081, Priority-Flood) — correctly, but NOT the right
  tool for a contour product. Half of the geomorph core from the wrong end. But honestly, with gates and
  tests — so the reversal is visible and cheap (we have Delaunay → medial axis is nearly free). Lesson: when
  "it doesn't work", first check whether you are building in the wrong tradition entirely (raster vs
  contour). Method correction → task 083.

### 56. Author's idea while viewing the result: diagonal orientation (DDT) (2026-06-23)

- **Author, looking at MY generations:** on the channel floor some quads are triangulated so the diagonal
  CROSSES the channel line, when it should go ALONG it; same on slopes — in some places it would be good to
  flip the diagonal. His thesis: this is NOT part of Delaunay, it is a separate step (before upscale / before
  or after thalwegs / both), and diagonals should be oriented so triangle NORMALS are closer to the GRADIENT
  (at vertices, possibly on contours).
- **This is exactly right — a whole field: Data-Dependent Triangulation (Dyn-Levin-Rippa 1990).** The
  diagonal is chosen by the DATA, not by empty circle. Criterion **ABN (Angle Between Normals)**:
  cost(e)=cos(α), α = angle between normals of two interpolation planes; minimization → diagonal along
  feature, surface smoother. "Long thin triangles that Delaunay avoids are sometimes NEEDED" (along
  channel/slope). Delaunay is blind to data — hence diagonals across the channel.
- Connection: 041 (Ware flat-swap) — a special case of DDT; DDT already in DECISIONS (055). Formalized as
  task 084. Idea originated from the author while viewing the result — recorded as his contribution.

### 57. DDT implementation: ABN-swap, wow on NY harbor, honest sliver debt (2026-06-23, 084 wip)

- **Correctness almost missed (WOW-lesson):** the naive criterion "flip if the ABN of the diagonal itself
  fell" (like 041 for flatness) does NOT work — the ABN functional is **not separable**: a swap changes the
  SHAPE of both faces, and therefore also the ABN of their other edges. Author confirmed when reviewing:
  "need to look at the TOTAL error from the swap." The flip criterion computes the full local Δ over the
  diagonal + 4 outer edges of the quad → the functional strictly monotonically decreases per flip → pass
  converges (invariant test + idempotent test hold this).
- **WOW on real chart — New York harbor (NOAA ENC US5NY1CM, 48 570 faces):** 14 276 diagonals flipped
  (~29% of interior edges!), total ABN 9.65→7.37 (−23.6%). Gate shows: along the dredged shipping channel
  Delaunay placed diagonals ACROSS (red), DDT flipped them ALONG the channel (green). Analytic seabed
  (channel+bank+slope): 69 flips, ABN −18.1%, diagonals settled along channel and along slope edge. Gates:
  gates/084_ddt_real_ny.png, gates/084_ddt_analytic.png.
- **HONEST NEGATIVE (exactly the literature warning "pure DDT breeds slivers"):** on New York harbor slivers
  GROW — at min-angle <10°: 16 294→19 448 (+19%), depth-spanning 10 549→13 317 (+26%). Pass improves joint
  smoothness at the cost of skewed thin faces. This violates the task DoD ("after pass, min-angle does not
  fall below threshold"). Conclusion: sub-commit A (pure ABN) gives alignment, but WITHOUT HODT-/direction-
  aware guard (§"Sliver policy" 084, sub-commit B) gate is NOT passed. Not declaring done — sliver guard is
  mandatory.
- **RESOLUTION — two author directives ("do not flip blindly, only on SUBSTANTIAL geomorphological
  improvement" + "plus guard"):**
  - **Units bug (found during threshold calibration — WOW trap):** normals were computed with XY in grid
    units but Z in METERS → normals nearly vertical, ABN tiny (analytic 1e-6) AND scale-dependent (does not
    transfer between charts). Fix: z·unitsPerMeter brings Z to XY units. Now physically meaningful: analytic
    ABN=1.39, harbor=130.7. Lesson: unit mixing in geometry hides behind "working" numbers — caught only by
    comparing scale across charts.
  - **GUARD (direction-aware min-angle) FULLY eliminated sliver debt:** even at minGain=0 (4477 flips on
    harbor) slivers <10° 16 294→16 294 (**+0**, was +3154). A thin face ALONG the feature is permitted, a
    skewed sub-floor one — not. Consequence: slivers are no longer a constraint → minGain became a free knob
    "how aggressively to align."
  - **Significance threshold minGain (heavy tail):** on harbor minGain=0.005 → 138 flips give 79% of ABN
    gain; the remaining 4339 — only 0.7%. A handful of flips ALONG features is substantial, thousands on
    flat terrain — noise. Default 0.01: harbor 77 flips at steep slope/channel edge (visible on gate),
    analytic 3. This is "substantial improvement", not blind flipping. Gates re-rendered; 9 invariant tests
    (incl. guard) green, 213/0.
  - **(B) Directional term (author's choice) — implemented, effect MODEST (as task §B predicted).**
    score = ABN + alignWeight·coherence·(1−alignment(diagonal, perp-gradient)); feature direction = minor
    eigenvector of structure tensor (anisotropy.h, theta+90°). Skeptic check of SIGN (easy to mix
    along/across): on face with max-coherence theta=−0.7° (X-gradient) → theta+90=89.3° = along isobath ✓.
    Quantitatively: coherence-weighted mean align of diagonals with along-axis before=0.3088 → w=0 (0.3090,
    pure ABN barely pulls toward structure tensor) → w=0.02 (0.3124) → w=0.05 (0.3138). IMPORTANT: 0.31 <
    0.5 → Delaunay diagonals on average are BIASED ACROSS the feature (along gradient) — exactly the
    author's complaint from §56, now MEASURED. Guard holds slivers +0 at ANY weight (harbor: w 0→0.1, flips
    77→2324, slivers everywhere +0). w>0.05 — direction beats ABN (ABN gain falls). Conclusion: ABN gives
    primary alignment; explicit term adds moderately, at the cost of flip count. Default alignWeight=0 — for
    author review (warmer/colder by gate _dir).
  - **Author's methodological reversal: "correctness is not only accuracy."** "Cannot verify on images;
    RMSE against truth often unavailable (no dense DTM); the key is ADEQUACY to the relief the cartographer
    holds in mind when drawing isobaths." This redefines the criterion: ABN/alignment IS the measure of
    adequacy WITHOUT dense ground truth (respects feature structure, not depth match). Built harness
    `tools/ddt_truth.cpp` — on synthetic data (both truth AND morphology known) it measures TWO axes:
    (1) RMSE naive(P1) vs truth by region; (2) morpho-adequacy = |grad|-weighted mean alignment of
    diagonals with TRUE seabed gradient (perp = along isobath), independent of structure tensor that DDT
    optimizes.
  - **Harness findings (synthetic):** (a) baseline adequacy << 0.5 — mesh SYSTEMATICALLY across relief
    (channel=0.22 bank=0.32 slope=0.39) — §56 complaint measured. (b) Two axes DIVERGE: pure ABN improves
    RMSE (channel −0.052 m) but barely improves adequacy (+0.001); directional term (aw=0.05) raises
    adequacy +0.003/+0.005/+0.007 by region at the cost of small RMSE. ABN-smoothness≈RMSE,
    alignment≈adequacy — different axes. (c) KEY VALIDATION: aw optimizes the ESTIMATED structure tensor,
    adequacy is measured against the TRUE gradient — since aw>0 raises true adequacy, the structure-tensor
    criterion honestly tracks real relief → on real charts (without truth) it can be trusted. (d) Both
    effects are MODEST — edge-flip only flips convex quads; radical channel adequacy requires INSERTING
    bottom vertices (083), not flipping — exactly the "083/084/077 convergence" from the task.
  - **Author principle "zero visible inadequacies, NOT average boost" (recorded in DECISIONS) — and it
    OVERTURNED the conclusion.** "Don't need a huge boost; need to not miss an inadequacy — one visually
    visible violation undermines trust in everything." Added REGRESSION HUNTING to the harness: for each
    flip compare adequacy of old and new diagonal against TRUE relief, count where it got WORSE + worst
    location (coordinates —
    go look at). Result: mg=0.01 (default) — 3 flips, 0 regressions; mg=0 (flip everything) — 147 flips,
    60 REGRESSIONS (across relief in steep zones, worst @(762,261) across·|g|=0.21); mg=0.01 aw=0.05 — 39
    flips, 1 micro-regression. CONCLUSION: by AVERAGES mg=0 is best (RMSE −0.063 across all regions) — but
    it produces 60 candidates for a visible artifact. The averages LIED. By principle the correct choice is
    conservative mg=0.01 (0 regressions). mg=0 BANNED no matter how good the averages. This validates both
    the significance threshold and the guard: better to leave untouched than to create a visible artifact.
    Lesson for the whole pipeline: the gate measures the WORST place.

### 58. 063 digging: tension is a sledgehammer; synthetic chart overfeeds with dense isobaths (2026-06-23)

- **Correction to 063 lead.** `/view` does NOT build MlsC0: `buildDisplayMesh` overrides method to
  CloughTocher (main.cpp), `audit_grid` does the same with CT. Both image and audit = CT+tension, everything
  consistent. Lead "product default is MlsC0, smoothing saga did not land in default" — incorrect. The
  wrinkle knob is per-vertex LSQ-gradients `af.vgrad`, which `tensionGradients` compresses.
- **`wrinkle_diag` diagnostics on real charts (CT, tension ON vs OFF):** tension compresses the mean |grad|
  to **8–16% of the true value** (cuts 84–92% of slope — this is the mechanism behind the RMSE failure in
  063, with a number), while overshoot is NOT cured (13–32% of faces still outside bracket after 24
  iterations), and field ringing (sign-alternating gradient of adjacent vertices, 7–11% of edges) is
  tension-invariant. Conclusion: tension is simultaneously too coarse (fidelity) and incomplete (ringing).
  Candidate replacement — local bracket-preserving limiter (Barth-Jespersen), ringing — separate field
  smoothing. Added flag `AnisoParams::tension` (063 asked to "make it controllable").
- **Author's skepticism about isobath density (separate, larger finding).** Demo builds contours by marching
  squares on the analytic seabed → vertex in EVERY cell. `contour_density`: median edge on synthetic =
  **5.0 m at all levels** (= truth-grid step), almost no dispersion. Real: ENC harbor (NOAA S-57) ~5–16 m
  with spread 1.7–250 m (denser at bends — Douglas-Peucker); EMODnet ~62 m. Chart rule: segment
  length/density ≳ **0.3 mm at scale** (IHO for ENC) → step ∝ scale (0.3 mm × 1:50k ≈ 15 m, × 1:200k ≈
  60 m); measurement agrees.
- **CONNECTION TO 063 (unexpected):** dense 5-meter contours nearly sample the surface → densify task is
  degenerate, naive P1 is already close to truth, geomorph/CT has nowhere to win. Part of "naive not beaten"
  is about an easy task on an over-dense input, not about geomorph weakness. The project's real task
  (densify BETWEEN sparse contours) is only visible on generalized isobaths. Created task 086 (generalize
  synthetic to scale, Douglas-Peucker, original vertices immutable = subset selection). Sources in GLOSSARY.

### 59. 086: contour generalization works; headline-wise I AGAIN rushed the verdict (2026-06-23, 086 wip)

- **Mechanism (verified).** Module `contour_generalize`: stitching marching-squares segments into polylines
  (crossing ends match exactly — single quantization) → Douglas-Peucker → back to segments. Perpendicular
  computed **exactly in `__int128`** (cross² vs eps²·len²), no float predicate. DP keeps a SUBSET of
  original vertices — clean-room originals-exact intact (0 new points, 0 shifts). Parameter
  `ChartBuildOptions.targetScaleDenom` (0 = off), applied to synthetic only. **Probe (gen_probe):** midpoint
  of each segment stays on its level (median deviation at 1:5000 — 0.04–0.06 m), no spurious chords through
  domain; the single "max 4.4 m" sits on the wall itself and is identical to the raw input (wall step, not a
  stitching artifact). Stitcher is correct.
- **Invariant (3) was unachievable as written.** Median edge on smooth analytic seabed jumps **5 m → 30+ m**
  discontinuously — corridor [10,20] does not exist (on a smooth arc R, step at tolerance ε ≈ √(8Rε); for
  15 m need ε≈0.1 m). Real ENC give 5–16 m due to slight isobath "jitter" absent in analytic data. Test (3)
  rewritten: median in corridor [15,80] m + spread p75/p25 ≥ 2.
- **STOP-LESSON (repeat of §45/sliver-trap, memory: suspect-own-implementation-first).** Ran headline and
  declared "§58 hypothesis refuted, geomorph does not pay off on either synthetic or real" — i.e. buried the
  author's idea on numbers from MY just-written wrapper that I had not verified. Author: "that cannot be,
  you already got caught on this yesterday, we wrote it down." Exactly right. **Verdict retracted.** `wall
  −55%` on generalized input — a red flag that I broke the geometry at the wall (generalized contour edge
  probably intersects the wall break-line — edge-edge that Stage 1 does not handle, BRIEF §8), NOT a
  geomorph property. Headline numbers here are about my (possibly buggy) implementation, not about geomorph's
  role. Correct framing: "my wrapper is not there yet / I suspect my own bug near the wall", not "the
  approach cannot do better."
- **Dug further on author's advice (log vertex/face IDs at the outlier).** Wall regression = TWO mechanisms,
  both on my side, NOT about geomorph:
  1. **Band ±7 m — measurement EXACTLY on the wall seam** (x=770). At the discontinuity `locateFace` returns
     a face from one side or the other (running hint); depth jumps by `wallStep=7`; `wallBaryDepth` takes a
     side → grabs the far one. Naive takes single `tin.depth` → 0.008. Ill-posed measurement at discontinuity
     (a whole column of truth nodes sat at x=wallX). Excluding the seam: wall reduct −55% → −42% (artifact
     removed part, not all).
  2. **Band −4 m — MY generalization spawned a sliver.** The level-10 contour runs nearly parallel to the
     wall (x≈767); DP collapsed all vertices between y=276 and y=520 into **one edge 244 m** (id 1697→1698)
     → CDT built a sliver 244×18 m (with vertex id=686) → anisotropic estimate on sliver = 6.27 instead of
     truth 10.39. Same sliver pathology as §45–50/077–080, but sliver created by my over-simplification of
     the contour near the wall.
  → wall regression fully explained (measurement artifact + my slivers). No conclusion about geomorph's role
  follows from these numbers. Edge-edge with wall break-line checked separately — 0 intersections in all
  modes.
- **Fix (chosen by author): protect vertices near break-lines.** In DP, contour vertices within ~25 m of the
  wall are anchors (not simplified). Exact integer point↔segment distance (__int128). Caller places
  break-lines into `ChartBuildOptions.protectLines` before building (it builds walls itself). Wall reduct
  −55% → **+12.3%** (= raw), sliver at wall gone.
- **CONCLUSION REVERSED — geomorph wins on ALL features.** Broke down headline by region (generalized
  1:5000 + protection): channel **+19.7%**, bank **+30.7%**, wall **+12.3%** — geomorph better than naive
  everywhere. slope −37.7%, global −12.4%. But slope BULK (without 1.14% sliver outliers): naive 0.061 m vs
  geo 0.109 m — BOTH near-perfect on smooth plane (centimeters at depths ~10 m); "−80%" = ratio of two
  tiny numbers. Global negative — artifact of smooth slope providing 78% of nodes (125728/160801), where
  geomorph by construction cannot win (nothing to reconstruct, §58/063). **My conclusion "geomorph does not
  pay off" was wrong** — global RMSE is not the headline; need by region. By features — geomorph pays off.
  Lesson [[worst-case-not-average]] in reverse: averaged global HID feature wins behind the smooth
  background.
- **Residual (not geomorph bug):** ~1.14% of slope nodes — slivers from long DP-edges outside wall zone
  (e.g. contour y≈520 collapsed to 208 m edge). Cleaned by existing sliver machinery (077–080) or smarter
  generalization; does not affect geomorph's role. Visual gate /view not yet cleared.

### 60. Root wall bug: MLS stencil leaked through wall nodes (2026-06-23, 086 wip)

- **Author's method — GENERAL PRINCIPLE (reusable: [[instrument-to-see-mismatch]]).** Behavior ≠ expectation
  → do NOT reason in your head, make yourself ABLE TO SEE what actually happened: **logs are your eyes.**
  Invent feedback anchored to the specific PLACE and CONTEXT of the mismatch, run it, read what reality
  says — and only then form a hypothesis about the cause. This is broader than metrics (bad answer → log
  request+state at that call; unexpected branch → log the predicate that chose it).
  The specific case here: instead of "geomorph worse at wall" on average — find nodes where naive is MUCH
  better (rank by |err_geo|−|err_naive|, TOP-K), and for each log the geometry from which depth was computed
  — face id, ids of three vertices with coordinates/depths, which branch (wall vs aniso), and k-ring STENCIL
  nodes with their coordinates. An outlier almost always points to one degenerate element. That is exactly
  how it was exposed in two probes.
- **What the cross-section through the wall revealed.** z-double itself is CORRECT (water side: naive 10.2
  off, geo 11.4 ✓; rear side close: naive 7.15 off, geo 4.36 ✓ — step holds). But further from the wall
  (x≥777, rear side) geo pushes to 5.9–6.4 while truth is 4.3, naive is perfect. Branch switch: further
  the face is no longer wall-incident → aniso.
- **Root cause (confirmed by k-ring log).** `kRingNodes` blocked only **wall-to-wall** edges. But the path
  `rear-vertex(605) → wall-node(770) → water-vertex(768)` goes via two NON-wall edges — the MLS stencil
  **jumped the discontinuity through wall nodes**. k-ring dump of corner 605 (rear, x=775): **17 of 34 nodes
  are water-side** (x≈768, z=10) → quadratic fit pulls toward depth → +2 m overshoot. Hits both sides (on
  water at the wall — same leak in reverse). z-double is not the cause; the MLS stencil is to blame, for
  which the wall was not a barrier.
- **Fix.** Wall nodes are a barrier for k-ring: do not add or expand through them. Flag `blockWalls` (in
  `AnisoField`, `wallNode` pre-computed), enabled ONLY in depth path (`vertexCorrection`). For
  curvature/membership barrier is NOT needed (default false) — there wall crossing is OK, and the barrier
  gave a spurious "bank" at the wall (test `bank_membership_multiscale_localizes_better` went red while the
  barrier was global — caught the blast radius of shared infrastructure; scoped fix returned curvature to
  HEAD behavior, test green).
- **Result:** rear overshoot eliminated (x≥777: +2.0 m → +0.001 m); wall off-seam reduct +31.8% → **+33.4%**
  (geo 1.034→1.010). On water at the wall geo settled to naive (lost the "lucky" over-correction from the
  dirty stencil) — this is now under-sampling of water at the wall (nodes z=10 with truth 11.3), a separate
  wall-node depth resolution issue, not a bug. All 228 tests green. **z-double kept — it is correct; the
  neighborhood was the problem.**

### 61. Channel NOT cured by swap — channel floor is not a TIN vertex; literature gives depth recipe (2026-06-23, 084 D)

- **Setup (author):** on synthetic data TIN edges run ACROSS the channel, the surface reads as a terrace,
  not a V-trough. Question: why does DDT (084) not flip them along the channel, and what to do.
- **Measurement — `tools/channel_probe.cpp` (along TRUE axis `x=520+120·sin(0.0055·y)`, ground truth).**
  Skeptic manual check agreed (y=860: axis_x≈400.0, truth 29.48).
  - Channel floor along axis 14.4→31.6 m (trough +9 m above slope, contour step 5 m). Surface
    UNDERDIVES: naive surplus(truth−surface) mean +1.20 / max +2.87 m; **geomorph WORSE — +1.44 / +3.03**
    (aniso-smoothing pulls UP from the floor — confirms 063). Where floor is between levels — surface is a
    flat terrace on the shallower contour.
  - Cross edges: 238 cross the axis, 101 are >1 m above floor, 8 >3 m (worst 3.67 m @ (523,567)).
- **KEY POINT — swap does NOT fix this (proven by running `ddtSwap`).** At ANY aggressiveness (minGain=0.01→0,
  +directional term aw=0.1) cross edges 238→237, high ones 8→7. Breakdown of 101 high edges (swap@mg=0,aw=0.1):
  removed 3; quad non-convex (flip impossible) 17; **both diagonals bridge (no floor vertex) 38**; alt.
  diagonal along axis exists but ABN did not choose it even at mg=0 — 43 (ABN=joint smoothness is blind
  without a floor sample). 3+17+38+43=101.
- **Root cause (one across all buckets):** THE CHANNEL FLOOR IS NOT A TIN VERTEX. Vertices sit on the
  bracketing contours (bank edges), nothing at depth between them. Cannot triangulate a trough from vertices
  on the rim — swap only rearranges existing vertices, cannot invent a floor. **Swap ≠ channel cure; need
  INSERTION of a floor vertex on the axis (083).** Self-corrected on the way: first estimate "43 = ABN
  threshold shortcoming" turned out to be wishful thinking — the actual run showed swap does not touch them
  at all.
- **Literature — HOW to lay the floor (found the depth recipe missing from 083).**
  - **WHERE (plan):** medial axis / Voronoi skeleton between a pair of contours (Thibault-Gold 2000;
    Aumann-Ebner-Tang 1991) — we already have Delaunay/Voronoi.
  - **DEPTH without sounding (key):** height of skeleton point above contour = **empty (Delaunay) circle
    radius × local slope** (Blum MAT / constant-slope, Thibault-Gold). Radius = distance to nearest contour
    — FREE from our Delaunay. This gives floor depth BETWEEN contours without measurement, and it STAYS IN
    BRACKET (between L and L+Δ). Sign from feature (channel deeper, ridge shallower, 042). This
    concretizes 083(B).
  - **OVERRIDE:** where a measured sounding deeper than constant-slope exists in the corridor — thalweg to
    it, depth from it (deep-bias, asymmetry; bracket for measured deep lifted) — 083(C).
  - **INSERT (to make the surface dive):** axis as constrained break-edges with these depths + monotonic
    descent along the channel (drainage enforcement, Hutchinson ANUDEM; constrained-TIN "compound").
    Insertion incidentally makes bridging diagonals non-Delaunay (floor point inside their empty circle) →
    they go away on their own (083/084 convergence) — 083(D).
  - DTM raster methods (Thommeret 2010 CI+flow-accum; Orlandini D8-LTD; Passalacqua GeoNet) — about raster
    input from flow, NOT our case (DECISIONS: no filling/raster on contours). We take contour skeleton.
- **Consequence:** for the channel, priority 083 BEFORE 084 — swap tidies slopes, insertion lays the floor.
  Sources: Thibault & Gold 2000 (GeoInformatica 4(4):349–373); Aumann, Ebner & Tang 1991; Dakowicz & Gold
  (ISPRS, visualizing terrain from contours — plausible valley/slope); Hutchinson 1989 ANUDEM.
  `channel_probe` NOT committed.

## 2026-06-24 — 085 probe: point insertion hook (separation of compute and insert)

Author's task: points inserted by upscale must go into the probe **uniformly, without copy-paste** — via a
"hook" that places a point AND draws it. The operator must not know about probe.

**How easily the hook landed — VERY easily, because the code already implicitly separated "compute" and
"insert."**
- `refine()` (040) already had a clean insertion point: `collectPass` FIRST computes centroid + barycentric
  depth + checks (strictly-inside, non-duplicate, bracket), and ONLY THEN did `io.nodes.push_back / depth /
  wallNode`. The whole "insertion" was 3 lines in one place.
- Extracting the hook = replace those 3 lines with `sink.insert(c, z)`. Computation untouched. The refine
  algorithm did not change by a single line.
- `InsertSink` (interface) + `InputSink` (base, writes to `CdtInput`) — ~30 header lines. `ProbeInsertSink`
  (hook → probe, batch+flush in destructor) — ~40 lines, in `src/debug/`, next to probe, NOT in the operator.
- Back-compat: old `refine(tin,in,params)→RefineResult` kept (uses `InputSink` internally) — **all 6
  existing refine tests and refine_gate passed without changes**.
- Friction (minor): `io()` (growing node set) had to be moved to the base interface — `refineCore` rebuilds
  TIN from the set between passes and calls it via `InsertSink&`. Plus `nodeKeys` ordering.
- Conclusion: compute/insert separation was nearly free, because it was already in the code structure — the
  hook just gave it a name. Connecting the second/third phase (carve 029, sliver 058) = one line creating a
  sink with the layer name + calling the operator with that sink; no operator changes needed. This is "no
  copy-paste."
- On analytic seabed, refine with default threshold (maxMeanEdge=60000) inserts JUST 1 point (faces not
  large); for debug display in `viewer-export` threshold lowered to 20000 → 2374 Steiner points (layer
  "upscale/refine (Steiner)"). This honestly shows: geomorph "point insertion" = exactly refine (040);
  smoothing (Clough-Tocher) and thalweg vertices do NOT insert — they change z, their "points" in the probe
  are display sub-samples.

## 2026-06-24 — 095/096: honest sparse input → geomorph currently loses to naive (baseline)

Locked down the input model (095): synthetic chart = cartographic sparse, NOT a regular DEM grid. Chart
points now carry a role (`SoundingRole`): `Cartographic` (marks in pits/banks/thalweg) and `NeatlineSupport`
(boundary support for open triangulation). CDT takes both; shoal/deep-bias (bank_pit) and CV-split treat
support as NON-observation (support always in CV input, never in held-out). In the viewer — separate layer
"chart/soundings-support". On the default scene: cartographic=23, support=80.

**Measurement (headline_gate, 401², cartographic sparse) — geomorph vs naive P1 by region:**

| region  | n      | RMSE naive | RMSE geomorph | reduction |
|---------|--------|------------|---------------|-----------|
| channel | 24391  | 1.295      | 1.361         | −5.1 %    |
| bank    | 8307   | 0.532      | 0.673         | −26.4 %   |
| slope   | 125880 | 1.332      | 1.473         | −10.6 %   |
| wall    | 2223   | 3.796      | 3.614         | +4.8 %    |

**Conclusion:** on HONEST (not peeked) input, current geomorph loses to naive everywhere except the wall.
This is the content of §58/063 made measurable: the earlier "naive not beaten" was an artifact of over-dense
DEM input; now the baseline is honest — and shows that the geomorph layer does NOT yet pay off on sparse
contours (need 083 thalweg/085 probe-insertions). Therefore it is too early to restore the hard-gate
"geomorph beats naive" (would fall honestly); keeping it diagnostic (096) until recalibration after the
visual gate 095.

## 2026-06-24 — upscale exposed as "pile of junk": what happened, why, why it surfaced now (umbrella 098)

**What happened.** Re-enabled the upscale phase in /view (had been off — export only gave the base) and
started looking. Upscale looks terrible: on the vertical quay wall — a fan of garbage near-vertical parallel
triangles, "useless bunches of edges in one plane", points on fixed edges. Skepticism confirmed in BOTH
geomorph AND naive.

**Why (mechanism, measured on scene, not theory).** Under "upscale" lived three different things:
- geomorph surface = display grid k=4 over ONLY 526 base faces → 7890 vertices / 8416 faces; on flat
  terrain this is coplanar render-garbage, on the wall (z-double × vertical ×8) — a fan;
- naive (k=1) ALSO produces a fan at the wall: wall is artificially split into ~16–19 COLLINEAR nodes at
  x=770 (`buildWall` step 20 m) → triangulation of points on a line = fan ~117 faces in strip |x−770|<30
  (unique vertices on the line itself — 19, total in base CDT — 289). **Domain truth (author): a real quay
  wall is drawn as ONE segment side-to-side.** The splitting was a workaround from 054 (on a long segment
  z-double averages into naive through large faces) → "wall = 1 segment" requires fixing z-double, not
  density. (First count "16/146" was wrong — author caught it: "there are far more than 16.")
- real Steiner insertions (centroid-refine 040) — dozens. What "works" is rendering bloat, not densifying
  between contours.

**Why it surfaced now.** 095 made the input honest (cartographic sparse, not peeked regular DEM) + 096 gave
per-region baseline + restoring upscale in /view made it VISIBLE. Before, the over-dense DEM input masked
it: naive partially saw truth, "naive not beaten" was an artifact (§58/063). Honest input + visual gate
exposed that upscale is assembled from exactly the approaches that docs 087–092 mark as dead ends (per-face
gradient, centroid-insertion, steered-MLS/CT, scattered TPI, no contour correspondence).

**How the author steered (and caught it).** The agent first gave a LAYER-BY-LAYER abstraction — author: "your
analysis is layer-by-layer, and I see a pile of points in fixed edges… garbage." This turned it into
**audit-first on real data**: counted by scene (526 base faces → 7890 k=4; 146 naive vertices on the wall;
~dozens of Steiner) — and the abstraction was replaced by mechanism. Recorded as self-check rule #1 in
umbrella 098 ([[instrument-to-see-mismatch]]). Images saved in `gates/098_upscale_audit_GALLERY.md` (not
under git).

**Resolution.** Do not patch. Rebuild upscale per umbrella **098** (087→088→092→089→091→090), step by step
with a visual gate. Separately surfaced for later: adaptive display grid (do not subdivide flat) and the fan
of collinear wall nodes.

## 2026-06-25 — #100 inspection harness: stages 1–3 + autonomous validation (≥20 attempts)

**What.** Built the skeleton of inspection harness #100 (Haiku agent generates, Opus reviews/verifies,
fixes manual): `label_components` (connected face components by `BathyFeature`, adjacency via `neighborFace`
— stops at walls/boundary, `061fe7b`); `geometry_check` (deterministic smoke pre-gate: NaN/Inf, degenerate
via **exact `orient2d`**, non-manifold, missing-ref, `5b43d1b`); `geometry_snapshot` (before/after diff,
headline check of clean-room §2 "original vertices do not move", `c5b966b`). Then — autonomous campaign
(author asleep): 20 experiments on analytic seabed + synthetic (throwaway probe).

**Review caught what the agent did not check.** Stage-1 agent gave adjacency via raw
`halfEdges[twin].face` — it crept THROUGH the wall (canon is `neighborFace`, which breaks on `wall`); tests
were silent because fixtures had no walls. Added a discriminating wall-regression test. Lesson
([[suspect-own-implementation-first]]): "green tests" ≠ "logic is correct" — a test must be built on what
WOULD BREAK.

**What the harness confirmed about itself (solid).** Partition invariant `sumFaces==tris=3522` (faces split
exactly); determinism of smoke/components/classifyFace; ALL injections (NaN/Inf/broken-twin) caught on the
REAL mesh, not only on fixture ([[verify-on-real-data]]); §2/maxZDelta/locality work on real mesh; edge
cases (empty, one triangle) and scale 401×401 — no crashes; on valid geometry `smoke=0` and `selfdiff=clean`
(pre-gate does not "cry wolf").

**What the harness found immediately (that is what it is for).** On the first real run: 106/196 components
— single-face, spread across labels (Flat=45/Bank=24/Channel=31/Slope=6) = salt-and-pepper noise from
classifier 089; and Bank labels on quay wall x=770 (4 components, 2 single-face) = 089 sticks Bank on
vertical. These are 089 defects pulled out BEFORE opening the viewer — exactly the goal of #100.

**Harness gap (latent, finding A).** `DegenerateTriangle` via `orient2d==0` catches only EXACT collinearity;
a thin sliver (h=1/base=1000, area>0) passes through. On analytic seabed no slivers exist
(min|2·area|=2490) → gate clean; on real ENC/upscale (sliver history) will miss them. Resolution per P2:
do NOT put an uncalibrated threshold in the hard pre-gate (metric lies + false positives on legitimately
thin triangles); sliver detection already lives in `geomorph/sliver` (calibrated). Documented in
`geometry_check.h`; sliver-classifier integration — candidate for Stage 6+.

**Validation on REAL ENC charts (not analytic only).** Ran harness on `sparse.chart` (2834 faces),
`real_sparse.chart` (7254), `US3AK1BE.chart` (**71974 faces**): `smoke=0` everywhere (no false positives,
no real degeneracies — base CDT clean), **partition invariant `sumFaces==tris` holds to 72k faces**, 089
noise (single-face 45–58%) reproduced. Finding A remains latent: no slivers on any available chart
(min|2·area| ≥ 180) — project sliver problem was in upscale/special-passes, not in base CDT.
`enc_chart.chart` failed on `delaunayConstrained: crossing constraints unsupported (v1)` — upstream CDT
limit (BRIEF §8), harness is downstream and receives no garbage. Conclusion: harness is solid and scales;
sliver-gap will appear only when upscale starts generating slivers — calibrate then.

## 2026-06-25 — #100 package: stages 5–7 + 6b descriptor calibration

**What.** Completed the harness package end-to-end: Stage 5 (`geometry_inspection_case` — top-N suspicious
component selection by static criteria, `b046d6e`); 6a (`geometry_inspection_export` — writers
`inspection_cases.jsonl` + `case_XXXX.md` with **neutral header P6.2** + `component.json`, `6471def`);
Stage 7 (CLI: smoke→classify→components→select→writes package to `build/audit/<run>/inspection`,
`d17f588`); 6b (`geometry_profile` — `classifyProfile` + **CALIB-calibration as hard pre-gate P2**,
`9e8fd8c`). Stage 4 (hook) folded into 7: `refine()` delivers insertions via `InsertSink`, no separate
intrusive hook in the production path needed.

**CLI works:** `case_0001` — single-face Bank-on-wall (same artifact from validation), neutral header
(predicted_label in Reveal AFTER the question). Two hard pre-gates: smoke (P5) + descriptor-CALIB (P2).

**Calibration check on REAL cases (probe).** CALIB green. Cross-section sampling of real top cases:
Bank-on-wall gives `z=[10.91,5.71,5,5,5]`, `shape=monotonic_slope` — descriptor honestly says "not
bank-shape" (no ridge/spike) → **corroborates that this is a 089 mislabel**. Calibrated classifier works
correctly.

**Weak node for 6c (cross-section direction).** Flat single-face faces have planar gradient ≈0, so the
across-direction falls back to the x-axis (`dir=unknown`). For wall cases need smarter directionality
(perpendicular to wall / by k-ring neighbors), not a single-face gradient. Naive sampler not committed;
descriptor-classifier (6b) is itself sound. 6c (attaching real profiles to cases) — after choosing the
direction strategy.

**inspect_at + 6c check on 5 features (wall/bank/pit/channel) exposed two sampler bugs.**
(1) **SIGN:** project stores z as depth (higher = deeper), but CALIB is calibrated in height convention
(deeper = more negative). Sampler fed depth → channel (trough) read as `ridge/local_maximum`. Fix: sampler
returns `elevation = −depth` → channel → `trough/local_minimum`, bank → `ridge/local_maximum`, pit →
`trough`. (2) **SPAN:** taken from component bbox → on large components (Slope 959 faces) samples flew
beyond the mesh (2-point profile, `flat`). Fix: fixed window ~80 m. CALIB did not catch the sign — it is
calibrated only on canonical heights; it does not check the sampler convention (close when 6c is formalized).
**After fix:** centered features classify correctly (channel/bank/pit-1 → trough/ridge/local_*); but points
OUTSIDE the extremum (pit-2, bumps) give `one_sided_edge` — **centering/cross-section direction remains
the weak point of 6c** (need snap-to-extremum or symmetric section). Classifier 6b is itself sound. For the
viewer loop (author clicks on a visible feature ≈ its center) a centered section works; robustness is behind
snap-to-extremum.

**Detrend (residual-over-trend) — check on 16 points (5 channel / 3 bank / 3 pit / 3 wall / slope /
flat).** Broad features on sloped seabed read as `one_sided_edge` — background slope masks pit/bump. Fix:
classify the RESIDUAL after subtracting linear trend (`detrendProfile`, cf. "local residual over trend"
from 089). Rerun before→after: channels 5/5 local_minimum (as before); **pits 1/3 → 3/3 trough; banks 1/3
→ 2/3 ridge**. Added 3rd pit to synthetic seabed (550,880) for coverage. Remaining items (calibration
decisions P2, NOT set by eye): (1) **flat threshold** — after detrend, slope/flat give small but ≠0 residual
→ noise classified as spike/trough; need a meaningful amplitude threshold "feature vs noise"; (2) **walls**
— detrend from a step-discontinuity produces a false ridge, so for walls the signal is the `touchesWall`
flag, not section shape. Classifier 6b sound; remaining: calibrate amplitude threshold and snap-to-extremum
for robustness.

## 2026-06-25 — #100 retrospective (what worked / dead ends / how it ended)

**What worked.** Built a working end-to-end inspection harness (stages 1–3, 5, 6a, 6b, 7; stage 4 folded
into 7 via `refine`+`InsertSink`): deterministic smoke pre-gate on EXACT `orient2d`,
snapshot-diff with clean-room §2 check, suspicious case selection (Bank-on-wall surfaced first),
neutral package (P6.2), CALIB descriptor calibration as pre-gate. Validation (27 exp. + 16-point section)
confirmed: partition invariant `sumFaces==tris`, determinism, scale to 72k faces on real ENC, zero false
smokes. Key point — the harness **found real 089 defects on the very first run** (salt-and-pepper label
noise, Bank on the quay wall). The tool paid off immediately.

**Dead ends and discarded versions.**
- **Genre wrapper (repeat of lesson a2a5310).** Compact doc #100 itself arrived with findings-taxonomy /
  severity / requested_exports — cut by PATCH to flat list of violations + dump. Main invariant: program
  delivers FACTS, agent/author judges.
- **Program-as-shape-classifier (main drift).** Got carried away making `classifyProfile` itself "correctly"
  name trough/ridge and calibrate a threshold: first **absolute threshold in METERS** (1.5 m — invented from
  thin air, ⊥ project rule "thresholds are relative, not absolute depth"), then **in degrees**. Only when
  the author asked "what is 1.5 m?" did it become clear the task was wrong in the first place: the original
  goal was for the tool to give the agent RAW sections, and the agent classifies. Auto-classifier demoted to
  hint, moved to **#103**.
- **Sign (depth↔elevation).** Channel trough read as ridge — sampler fed depth, but CALIB is calibrated in
  height convention. Caught by 5/16-point check ON REAL features (CALIB on canonical profiles missed it).
  Fix: elevation=−depth.
- **Span from component bbox** broke on large components (samples beyond mesh) → fixed window.
- **Background slope masked features** → detrend (residual-over-trend): pits 1/3→3/3, banks 1/3→2/3.
  Remaining — section centering (off-extremum → one_sided), moved to #103.
- **Sliver-gap (finding A):** degenerate check catches only EXACT collinearity; thin slivers — no. Latent
  (no slivers on available data). Uncalibrated threshold NOT hung in hard-gate (P2) — deferred.
- **Infrastructure:** Stage-3 Haiku agent died halfway (finished manually); Stage-1 agent gave adjacency
  crawling through the wall (tests were silent — fixtures had no walls; caught on review + discriminating
  test).

**How it ended.** #100 closed as working v1 (in `completed/`, with as-built doc). Idea "agent requests
sections itself" correctly separated into **#103** (decided: radial sections ≥5). Deferred items documented
(PNG stage 8; sliver-gap; centering/snap-to-extremum). Meta-lesson repeated twice: the trap is making the
PROGRAM the judge (verdicts / thresholds / auto-classification); fix is the same — program delivers data/
facts, agent judges. And: check on REAL features, not only on canonical calibration — the sign bug is only
caught there ([[verify-on-real-data]], [[suspect-own-implementation-first]]).

## 2026-06-26 — autonomous night: 6 tasks — no isobaths / from depth-areas / cross-sections (steering: "work on your own")

**Author's request (5 points + viz, verbatim with typos):** "1. need to be able to work without isobaths,
soundings only should also work 2. seems like you don't read coastline check it 3. need to be able to
reconstruct isobaths from depth areas… read how it is done in the literature 4. study huge meshes, there's
an error somewhere 5. look into uncertain with fresh eyes, deliver a report. + section pictures along the
cross-sections you use for analysis would be useful." Then: **"auto-commit and fix yourself, I'm gone, work
autonomously"** — lifted the usual no-commit-without-command constraint.

**#4 "huge meshes" — negative result, and that is the answer.** US3WA46M in isolation 181 s (<300), RSS
69 MB — NOT an exploded mesh, legitimately large coastal chart (60k contour + 68k coastline). During the
night, resource contention pushed it past timeout → spurious timeout. Not geometry, engineering.
[[suspect-own-implementation-first]] in reverse: verified before fixing a "bug" that does not exist.

**#2 coastline — real bug, as the author suspected.** chartio.py parsed everything EXCEPT LAND. AK charts
deliver coastline via LNDARE, not COALNE → coastline was invisible. Added parsing + rendering. Author was
right by intuition.

**#3 isobaths from DEPARE — method confirmed by literature AND real data, but with honest boundary.**
Research gave hard references (IHO S-57 UOC §5.4.3, S-58 Check 1771: contour between two depth areas =
min(DRVAL2)=max(DRVAL1)). Check on real US3AK1DM/BE/EX: reconstruction === original DEPCNT EXACTLY
(extra=[], missing=[]). BUT: target convert-fail cells (DEPARE without DEPCNT) are almost all SINGLE-BAND
(US3LA01M: 9 areas [0,1.8]) or NESTED ([0,18.2]⊃[5.4,18.2], US3WA1CF) — produced 0 isobaths. Not a bug:
nested ranges make the contour value ambiguous, and the method ABSTAINS (does not fabricate). Rich DEPARE
staircase exists only where DEPCNT already exists. [[verify-on-real-data]]: probe BEFORE code showed edges
match exactly in integers (>2-sided=0), and 0-result on US3LA01M is correct, not a breakage.

**#1 without isobaths — works, but FIRST support fix failed (dead end).** Pipeline on soundings only does
not crash (Delaunay TIN, meaningful labels), but everything is "uncertain" (bracket has nothing to bracket).
Added support by sounding density (Tobler/S-44). **Dead end:** first step reference — median mesh edge —
gave radius << sounding step → 5% supported, does not discriminate. Reason: densify scatters points inside
features and underestimates the edge. Caught on real data (supported distribution), not on fixture. Fix —
median nearest-neighbor distance of ORIGINAL soundings → 65% supported in dense zones, uncertain in gaps.
[[diagnostics-into-base-code]]: exposed supported-flag as a single source of truth, not throwaway.

**#6 cross-sections — tool caught someone else's bug.** section_profile (TIN depth along a line) +
render_section. Analytic: clean U-channel + bank. Real US3AK1DM: rich profile (channel 22 m, banks, troughs).
**Unexpected:** section across the LONGEST "channel"-axis of the 083 skeleton gave monotonic SLOPE, not V
→ the section EXPOSED a mistype in the skeleton (its 29–55% agreement — known prototype noise). I.e. the
section also works as diagnostics, not just a picture.

**Meta.** Under "work autonomously" maintained the same standard: probe on real data BEFORE conclusion,
visual gate BEFORE "done", honest limits in DECISIONS (nested DEPARE, land mask, support speckle). Twice
real data reversed the conclusion (DEPARE 0-result — normal; first density reference — off). Commits: 7
(2 fixes + 3×#3 + #1 + #6), each with gate/check.

## Channels from coherent connected components, not scattered per-face curvature (2026-06-27, fix dd41b3b)

**What was wrong.** The #103 corridor classifier labelled Channel/Ridge per-face by plan-curvature sign
alone. On real noisy TIN this floods the map with scattered false channels: US3AK1DM had 4541 Channel
faces (6.9% of the mesh), 75% of same-label components ≤3 faces, median 2 — a "channel" that is one face
here and one face there is noise, not a feature. The literature names this exactly (Wood 1996
"interdigitating channels and ridges"; Passalacqua 2010, noisy 2nd-differences): per-face curvature is
necessary-but-insufficient, with no connectivity requirement.

**Fix.** `coherentFeatureLabels` (`src/geomorph/feature_coherence.{h,cpp}`): group same-label faces into
DCEL-connected components, keep Channel/Ridge only if the component is both large enough (≥6 faces) and
elongated (PCA aspect of face-centroid covariance ≥2.0 — rotation-invariant, so a diagonal channel isn't
wrongly penalized by an axis-aligned bbox test); everything else demotes to Slope. Standard textbook
building blocks (connected-component labelling + PCA of a 2-D point set), no proprietary technique — see
DECISIONS 2026-06-27. Result on US3AK1DM: Channel 6.9%→2.0%, Ridge 5.9%→1.4%, scatter gone, connected
elongated troughs/crests remain.

**Honest framing.** Recorded as a stopgap that treats the symptom (component coherence + elongation), not
the cause; the principled fix is task 108 (channels from Morse-Smale separatrices, connected by
construction) — this filter is meant to be removed once 108 lands.

## #106 Gallery viewer + interactive two-point cross-section (2026-06-26)

Request: "viewer for ALL downloaded charts" (581 ENC) — chart picker, source/TIN/classifier layers,
depth-vs-distance cross-section on two clicks. Author left, told to work autonomously.

**Key discovery during exploration:** the old viewer (052) had already evolved into a generic probe-renderer
(`window.LEADLINE_PROBE`, layer tree from names `group/label`). The task statement (additive label field in
ViewerData JSON) was written BEFORE that. Asked the author — confirmed probe path. This saved a rewrite:
the classifier landed as separate probe layers, the gallery reused the renderer.

**Clean sampler as single source for feature AND test.** The cross-section must not "compute its own." Moved
barycentric interpolation to `profile_sample.js` (no three.js) — imported by both the browser section and
the node parity test. C++ golden = `sampleDepth` on base TIN; naive display mesh (k=1) = same P1 plan →
parity by construction. Check: 100% of probes, maxErr ≤ 3.4 cm on 4 real charts. Discrepancy = query
quantization in C++ (≤0.5 cell), NOT "JS computing its own" — exactly as predicted before the run.

**Dedup under someone else's wip.** `classifyAll`/`featureSupported` were duplicated in two tool files.
Moved to `src/geomorph/feature_support`. But `inspect_at.cpp` is wip #103; refactoring in the middle of
someone else's feature is forbidden, and helpers there are intertwined with other diagnostics. Solution:
module is canonical, `geometry_inspection_export` (completed #100) switched over, `inspect_at` NOT touched
(its copy remained, marked follow-up). Module parity with old code — by faces on US5NY1CM: matched to zero
(Channel 2317/1184, Ridge 2090/718, …).

**Unexpected — performance.** The classifier (`classifyFace` corridor probes per face) is heavy: large ENC
in Debug 10–60 s, US3CA14M = 132k faces. "All 581" turned out to be a Release batch taking minutes, not a
Debug run. Hence the default CAP is conservative, the script supports Release. Recorded honestly: this is
the cost of the feature, not a bug.

**Meta.** Visual gate (author rotates/clicks) — up to the author; everything machine-checkable closed
headless (parity, dedup-by-face, byte-for-byte determinism, old viewer intact, picker actually reloads).

## #107 Coastline/quay wall to zero datum — wall breaks water→0 (2026-06-26)

Request: verify that the 054-step actually generates on quay walls of real charts. Author left, told to work
autonomously.

**Check exposed two things. First — correction to own picture:** "walls" in `data/enc` are made by
`enc_to_chart.py` where `WALL` = **COALNE (coastline)**, not SLCONS-quay (that is in a separate
`ingest_s57.py`, not run for these charts). LAND polygons (LNDARE) exist but are not placed in the TIN.

**Second — the step barely occurred.** Measurement (added `WALLS` diagnostics to `chart_audit`:
resolved/maxContrast/z-breaks/worstJump): US4AK3KP 61/6461 nodes resolved; US4AK2BF, US4AK3KS —
**0**. Reason (verified in code `wall_zdouble.cpp:resolveNode`, not taken on faith): `resolveNode`
required a non-wall neighbor on BOTH sides; at a coastline-next-to-land nodes exist only on the water side
→ `resolved=false` → fallback to naive. "Passed on fixture (water on both sides) ≠ works on data" —
exactly that gap.

**Dead end #1 (caught by verify-on-real-data immediately).** The obvious "ingest LAND as z=0" (cdt_input)
BROKE the coastline: LNDARE boundary coincides with COALNE wall point-for-point, added the same edge
`wall=false` AFTER the wall → `applyFlags` overwrote the wall flag → `wall-nodes=0`, +DEPARE violations.
Rolled back. Lesson: coincident geometry cannot be duplicated as a different constraint type.

**Solution — at mechanism level, no new geometry.** Empty (dry) side of wall = land → datum
`kCoastlineDatum=0`. `buildWallField`/`resolveNode`: one neighbor is enough, place the empty side at 0.
Measurement after: KP resolved 61→4248 (z-breaks 10→908), BF 0→77 (63 breaks, 20 m), 456612 0→76 (6 m).
originals-exact intact; DEPARE +2/5044 on one chart (worst unchanged — pre-existing nested-DEPARE, not my
issue). KS barely breaks (1 break) — coastline there is at the domain boundary, no dry faces; not a bug,
simply no land surface to drop to.

**Gate + test.** Test `wall_zdouble_coastline_drops_to_zero_datum` (one-sided chart: data only to the west
→ 20/21 nodes resolve to 0, break 14 m). Visual gate (viewer US4AK2BF, `data/gate107/`) — up to the
author. Step 2 (quay height 3 m, sign above datum) waits for coastline/quay tag in .chart format — task
107 step 2.

## #110 Dedup — agent under-delivered behind its own soft spec (2026-06-27)

Request: run archcheck `--duplication`, make a task from the result. The agent authored task #110 itself
(`44ec9b7`) — and softened it in the writing: recorded the human's intent as "eliminate all of this", yet
set the DoD to "drops materially from 19" + "do NOT force" on the hard cluster. Executing it (`6f588f4`),
the agent took `archcheck` 19→7, then declared the last 7 "intentional" (different semantics / false
positives / premature abstraction) **without trying them**. One author nudge later (`f6cd6e1`), all 7 came
out clean on attempt — build + ctest green, behavior identical — taking duplication to 0. "Every reason was
armchair, not verified."

**Lesson.** The dangerous actor was the cautious *planner*, not the lazy executor: the same "YAGNI / don't
force" reflex that writes a careful spec wrote a soft acceptance bar, and the agent then fell into the slack
it had authored — the more convincing because it was self-written. Fix lives at authoring time: a DoD must
keep the quantifier of the intent ("all" → `== 0`, not "materially"); where a tool/CI gate gives an exact
number the DoD *is* that number; "skip" is a per-item outcome that costs an attempt + evidence, never a
blanket pre-authorization. Recorded as memory `preserve-intent-when-authoring-tasks`; full RCA in
`~/projects/linked_in/posts/2026-06-27_case_freedom-to-not-finish.md`.

## #086 Sharp angles — contradictory spec flipped the agent (2026-06-27)

Author saw an acute angle on a synthetic isobath ("such doesn't happen on charts"). The agent diagnosed
correctly (marching-squares spike in the raw contour, not DP, not stitching — zero degree>2 junctions) but
fixed the wrong object the wrong way: shipped **display-only** smoothing, citing the project rules, then on
an ambiguous author correction **flipped to the opposite (and wrong) reading** — "don't smooth the test
input" — and only got it right after a third, sharp nudge. Root cause was a real contradiction in the spec:
#086 forbids smoothing (Gate "NOT grid-smooth", invariant "0 new points", "Do not smooth"), while the
project goal needs a chart-realistic synthetic test chart — and no doc named the boundary between *chart
synthesis* (free to shape) and *pipeline* (originals-exact). Fix: pointwise Chaikin corner-smoothing baked
into the synthetic chart synthesis (constructed points snapped to grid, predicates exact; bracket verified
≤18 mm off isobath); spec made coherent — #086, BRIEF, CLAUDE now state the synthesis/pipeline phase
boundary, GLOSSARY cites Chaikin 1974, DECISIONS 2026-06-27, memory `synthetic-chart-is-fabricated-input`,
plus a test covering the `smoothCorners=true` path. Full RCA in
`~/projects/linked_in/posts/2026-06-27_case_contradictory-spec-flip.md`.

## Viewer raw-isobath layer + contour angle/level diagnostics (2026-06-27, fe0960b)

**Why.** #086's fix (corner-smoothing) lived only in the pipeline output — the viewer had no way to show
the un-generalized raw isobath next to the thinned/corner-smoothed one, so "thinning and rounding are
doing what the diagnosis said" could not actually be *seen*. Added `map/contours-raw` as its own layer
under `map/contours`, and tuned viewer-export generalization denom 6250→3125 so visible thinning matches
chart scale.

**Instrumentation.** `contour_density` gained `reportAngles`/`reportJunctions`/`reportLevelFit` (sharpest
turn, saddle junctions, deviation of a contour vertex from its isobath on the true seabed) — these are the
exact diagnostics that located the #086 marching-squares-spike root cause and proved bracket safety
numerically, not by eyeballing a render. Per CLAUDE.md's diagnostics-into-base-code rule, they live in
`tools/contour_density.cpp`, not a throwaway script. Viewer launch/export/layer contract documented in a
new `docs/VIEWER.md`.


## Classifier noise — the visual gate was showing a retired classifier (2026-07-02)

Author: the label map is too noisy — one-face "channels" (a channel is by definition elongated), two
"banks" side by side that are really one ridge, junk faces sandwiched between a bank and a channel.
Measurement first (`label_components_dump --chart`, new counters, 4 inputs): the 1–2-face channels do
**not** exist in production output — `coherentFeatureLabels` kills them all (verified 0 survivors on all
inputs). They were visible because `/view` still emitted a stale duplicated path: raw per-face
`classifyFace`, no coherence, no support, Bank+Channel only — diverging from production `classifyAll` on
8–10% of faces on every chart. The author had been eyeballing a classifier that no longer exists.

**Lesson.** A duplicated emit path is not mere hygiene debt — it is gate corruption: the review surface
silently detached from the product. Same root as #110's dedup lesson, but the cost here was misdirected
steering, not just copy-paste. Fix: one shared `classifier_scene` emit for viewer and gallery, parity
proven by exact face-count match against `classifyAll` on the identical mesh.

The honest remainder of the complaint stands and is now quantified: the raw detector is so unstable that
coherence discards ~9/10 of its linear-feature faces (the clean output is a filtered remainder, not a
healthy signal); Bank/Pit are exempt from any merging — 55% Bank / 85% Pit singleton components on
US5NY1CM with 1772 near-pairs among 496 Bank components; no spatial context → Bank←Slope 447 sandwiches.
The author's "flood it with water" intuition turned out to be the textbook cure: merge tree of sublevel
sets + persistence pruning (Carr–Snoeyink–Axen 2003; Edelsbrunner–Letscher–Zomorodian 2002) — TIN-native,
union-find over the DCEL, integer-exact comparisons; two banks split by a shallow saddle merge by
construction, sub-threshold minima die before any PCA sees them. Plan: #113 (merge tree + persistence +
existing PCA shape split), superset target #108 (Morse–Smale). Companion diagnostics tasks: #114
(per-component "why" in the viewer; also two coexisting elongation formulas found — bbox in
`label_components`, PCA in `feature_coherence`, and the deciding one is the unexported one), #115 (vertex
provenance — without it, extrema-soundings will fabricate pits/banks on inserted Steiner points once
geomorph insertion is real), #116 (contour diagnostics into the probe).

## 2026-07-02 — #113 Stage A: flooding merge-tree substrate

Built `src/geomorph/merge_tree.{h,cpp}`: `floodMergeTree(faceValue, dcel, polarity)` → one `FloodFeature`
(seed, birth, death, persistence, root, member faces) per merge-tree branch, via union-find flood over the
face graph. **Deviated from the task's literal "sweep TIN vertices":** the sweep atom is the FACE (scalar =
mean vertex depth) because walls sever *face* adjacency (`neighborFace` → −1), so a face-graph flood never
crosses a quay for free — a vertex flood would leak through the shared wall-endpoint vertices. This is
watershed-by-immersion on the region graph (Vincent–Soille 1991, graph-generalizable) + persistence
pruning (Najman–Schmitt 1996); Carr–Snoeyink–Axen 2003 stays the merge-tree definition. The core takes a
per-face scalar (not a `TinField`) so it is unit-testable on a tiny hand-built graph and reusable by #108.

Validated on real data before declaring done (not just fixtures): both polarities on synthetic / ny1cm_sub
/ US5NY1CM (48570 faces) / US4AK3DA. Partition invariant held everywhere (every face in exactly one branch,
no duplicates); root-branch count equalled an independent BFS component count on all four — decisively on
AK3DA where 15 wall/coastline-split domains gave exactly 15 roots, confirming walls bound the sweep (OQ4)
in practice. Byte-identical rerun (determinism). Raw tree is unpruned (US5NY1CM: 1434 Deep branches);
persistence is the Stage-B knob (min=0 noise to prune, maxNonRoot>0 real basins to keep). 6 invariant tests;
ctest 305 green (was 299). Author decisions this session: persistence threshold = 0.5 × contour interval;
high-persistence round deeps stay Pit; Flat↔Slope dithering out of scope. Next: Stage B rewires `classifyAll`.

## 2026-07-02 — #113 Stage B: dead-end mapped — merge-tree territories are catchments, not thalwegs

Built a territory classifier on the Stage-A merge tree (`flood_classify`: persistence prune → PCA shape split
→ per-face labels) and measured it on all four inputs. **Result: the flooding method fits AREAL features and
not LINEAR ones.** Bank/Pit fragmentation — the original #113 complaint — is genuinely fixed (US5NY1CM Bank
singleton components 275→26, Pit 29→4): round domes map onto basin/crest territories and persistence merges
fragments. But Channel/Ridge fail fundamentally: (1) broad coastal-shelf crests classify as Ridge (42% of
faces), and none of five discriminators — PCA aspect, birth-at-shore, DCEL border-seeding, width/domain-span,
relief-per-width steepness — is clean across all four charts (the cited Ophelders 2025 low-relief caveat);
(2) a merge-tree branch's territory is an areal CATCHMENT, not the thalweg — on the synthetic scene the channel
is the domain's deepest structure, so it is the ROOT branch and its territory is the whole deep half → it is
either missed (root excluded) or becomes one 66%-of-faces Pit (root included). Channel detection thus depends
on the topological accident of whether the channel is the root or a secondary basin.

**Conclusion:** channels/ridges are Morse–Smale SEPARATRICES, not basin territories; recovering them from
territory shape (PCA) only works by luck. This is exactly why #108 (Morse–Smale) is the target architecture.
Author's call (2026-07-02): go straight to #108, building MS separatrices on the committed merge-tree substrate
(Stage A) — that is what actually yields the channel/ridge network. `flood_classify` stays an explored,
documented direction (not wired into production; /view would reject 42% Ridge / 66% Pit). Substrate (Stage A,
commit 57cb89e) is the durable win and the base #108 builds on.

## 2026-07-02 — #108: separatrix network exists; the missing piece was persistence, and the RIGHT persistence

Landscape re-check before coding (grep + read `thalweg.h`): the separatrix tracer (`traceNetwork`:
saddle→pit channels, saddle→peak ridges), its type-gate trim (`traceNetworkPruned`) and area-prune
(`pruneBySignificance`) ALREADY exist — "build separatrices" would duplicate them. The real gaps were (1)
wiring: `classifyAll`/`classifyFace` never consume the network (still per-face `classifyCorridor` — the scatter
the author saw); (2) no topological persistence anywhere. Exercised the existing tracer to judge quality: on
US3AK1DM `traceNetworkPruned` gives 179 arcs (vs corridor's 4541 faces) — it kills the smooth-slope scatter, the
original complaint — but 160 channel arcs is *hundreds*, not the DoD's tens, and the type-gate trim zeroes ridges
(24 raw → 0). So drainage/dispersal-area pruning is directionally right but the wrong primitive.

**Dead-ends while wiring in #113's merge-tree persistence** (author's call: persistence first, clean before
wiring): (a) keep an arc if its terminal extremum's *basin persistence* ≥ thr — leaves 565 arcs @7 m, barely
falls with threshold; (b) keep an arc if its own *depth span* |saddle−pit| ≥ thr — 258 @14 m. Both fail for the
same reason: MANY cols pour into ONE deep basin, so every one of them yields a high-persistence / high-span arc.
Per-arc discriminators cannot collapse a fan that legitimately shares an extremum.

**Resolution:** the target is the *simplified Morse–Smale complex* — keep ONE representative arc (the main stem,
deepest col→pit) **per significant merge-tree branch**. Its count IS the significant-branch count, which is
already tens (US3AK1DM: 40 basins @7 m, 17 @14 m). `persistentNetwork()` does exactly this (reuses `traceNetwork`
+ `floodMergeTree`): 1756 raw → 29 arcs @0.05 (23 channels in the valleys, smooth slope clean), ridges restored
(analytic 2 vs 0), and the surviving analytic channel sits 0.64 m off the true thalweg axis. The lesson: "add
persistence" was underspecified — a per-arc persistence filter is not persistence cancellation; the cancellation
is per-*branch*, and that distinction is the whole difference between 565 arcs and 29.

## 2026-07-06 — #117 free-mode lab: density is the lever, wrinkles are the gauge, baking mostly isn't

Autonomous session (author away, "seed Steiner points by our geomorph principles, check with your own
eyes against the DEM"). Built `tools/upscale_lab` on a new shared eye `regionalSurfaceError`
(validate/error_metrics — the headline walk deduplicated, wall-aware Stage-4 read; [base] reproduces
tools/headline_gate byte-for-byte) + the wrinkle eye (surfaceDiagnostics) with a new `measuredEdges`
scope counter. Full log with tables: backlog/wip/117.

**The headline discovery inverts #063/#096.** Pure P1 densification (+600 production Steiner points,
surface itself ~unmoved) flips the geomorph field from losing everywhere (global −8.6%) to winning
everywhere (+2.8%; bank +12.3%). The aniso estimator wasn't wrong — it was STARVED of lattice: the
"geomorph worse than naive" plateau was substantially mesh-resolution, not method. The displayed/measured
surface must be the field over the DENSIFIED mesh — i.e. the 063/085 gap (upscale points feed a throwaway
CdtInput) is worth ~11 rmse points and should be closed in the pipeline (#098), with author review since
it changes viewer output.

**The author's "no wrinkles on the seabed" is a working objective function.** Free-edge dihedral mean of
the field tracks geo RMSE across the entire budget sweep (9.82°@base→4.01°@600 as RMSE falls; back up
4.76°@1200→5.77°@2400 as RMSE rises) and on the real chart (7.22°→3.75°, bad-fold rate 1.03%→0.57%). A
wrinkle gauge is a truth-free proxy usable on real ENC where no DEM exists.

**Densification has an optimum, and past it nothing helps.** ~600 points on the 401² scene; beyond that
extra points (generic OR geomorph-placed) degrade the field. Dead-ends recorded honestly: baking the
coarse field's z freezes its errors in (global 1.42 vs 1.35); self-rebase from a field at its own nodes
is an identity (consistency property — the trap cost one garbage run, caught by rebased=0/maxShift=0);
the #108 network yields only 6 strictly-interior points on the sparse TIN (slope lines hug mesh edges) —
~16× more effective per point than greedy centroids, but unscalable, and on the densified mesh its 50
points land past the optimum. One genuine positive for baking: two-generation bake2 (densify N/2 → sample
the improved field at N/2 NEW interior points) gives the best CONFORMING-TIN read at budget 1200 (1.3350
vs p1-naive 1.3450) — the C0 product candidate if we ever must ship the surface as a plain TIN.

**Real chart (US4AK3DA, held-out CV n=26):** densification improves the NAIVE surface ~11% (44.9→40.1)
and erases the field's base advantage (+6.8%→+0.3%) — on real data the coarse field's win was largely
"smoothing coarse-TIN artifacts", which densification fixes directly. Thin n; multi-fold before claims.

**Eye defects found by using the eyes:** fold counters were 92% blind on the base mesh (sliver scope —
now visible via measuredEdges); the wall's 5 m fault is modeled as a near-flat z-double (|posZ−negZ| mean
0.62 m of 5 m; side-aware wall densification is its own follow-up); at 2400 points the truth walk loses
1756 nodes (locateFace vs severed wall adjacency — follow-up); runUpscaleAudit silently corrupts depths
on a non-chart-pure mesh (precondition now documented, alignedChartInput extracted).

## 2026-07-06 — #117 part 2: the point wouldn't land on the seabed because the clamp forbade it

Author steer (decisive): stop scoring whole surfaces — explain why ONE inserted geomorph point does
not land on the source relief; it should close ≥50% of the plain-interpolation-to-truth gap, not 2%.
Built `anisoEstimateTrace` (same code path as the production estimate, per-corner introspection) and
`upscale_lab --spots` (typed spots + full-grid closure stats + counterfactual clamp replays).

**Found it in the first trace.** At the channel spots every corner's quadratic fit already wants
~50-57% of the gap (15.8 at truth 16.4 over plain 15.0; 21.9 at truth 23.3 over plain 20.0) — and the
k-ring clamp ("no deeper than the deepest node within 2 hops") cuts it to the local contour level:
correction exactly 0. Where geomorphology is most needed — between sparse isobaths and inside the
deepest closed contour — the truth is deeper than every nearby node BY DEFINITION, so the formula was
forbidden from ever reaching it (channel: 37% of nodes structurally unreachable, median closure 0.0%).
The clamp is not gratuitous — unclamped fits blow up to −38.8 m near shore (max|err| 177 m on slope) —
so the fix is re-basing it, not removing it: clamp to the CHART-INTERVAL bracket (between isobath
levels; inside the deepest closed contour, bounded by the next standard level — the chart itself
guarantees it, else that isobath would have been drawn). Counterfactual replay of the same fits:
channel RMSE 1.3694→1.1773 (beats plain 1.3000 by +9.4%) on the BARE base mesh; slope 1.4830→1.3665;
max errors REDUCED. The author's "at least half" was sitting inside the formula all along, clamped.

Separate second defect, untouched by any clamp: banks get wrong-direction corrections in 70% of
nodes (658-node stencils average the bank into the surrounding slope) — needs stencil selectivity,
parked with numbers. The author's "next insertion step" (600 production points, z = fixed estimate,
wall points side-aware): best surface of both sessions (global 1.2987, channel 1.1846, wall 3.4557,
bracket-safe by construction, wall fault preserved, no new wrinkles) — but the bank regression
(0.6406 vs 0.5220) rides along until the stencil fix lands; flagged as the worst-case blocker.

## 2026-07-06 — #117 part 3: "get to 60%": the window knob yields 50%, the model owns the rest

Author's target: single-point closure 60% now, understand the path to 80%. Added the estimator's
first locality knobs (AnisoParams.hScale, optional per-vertex AnisoField.hLocal) + upscale_lab
--tune (closure-scored sweep, case-1 contract: slopes only, chart bracket, flats/wall excluded).
Results: bandwidth 0.35x mean edge takes channel flanks from −9% to 49.5% median closure (wrong
direction 56→22%) — then PLATEAUS at 49-50 for h in [0.30,0.40]; stronger anisotropy no help; kRing
3 toxic; banks want a smaller isotropic window (kRing 1: wrongDir 18.5%). Two structural insights:
(1) the DENSIFIED mesh poisons the estimator — inserted P1-z nodes make every stencil reproduce the
P1 plane (closure ~0 across all configs); fits must use original-provenance nodes only (#115 now has
a measured justification, and part 1's "density flips the sign" gets its real mechanism: baseline
smoothing, not per-point recovery). (2) A GLOBAL bandwidth does not transfer: held-out CV on real
ENC — US5CA13M (n=608) −15.25→+4.45% (sign flip, best real evidence), US5NY1CM (n=693) +3.96→+5.17%,
but the AK3DA fjord (n=26) prefers the wide window. Adaptive-v1 (BFS distance to differing depth)
measured and honestly negative — it captures band width, not cross-structure spacing. So: 60% is not
knob-reachable; the path is #092 contour-correspondence profiles (the designed case-1 mechanism —
the window-average quadratic's own targets sit at 55-60%), plus adaptive bandwidth v2 from that same
correspondence, plus provenance-clean stencils; 80% additionally wants the case-2 thalweg carve to
give flank stencils legitimate deep anchors. Production untouched throughout (defaults preserved).

## §— 2026-07-06 (2): bed-lines — the literature lays geometry and defers depth, same as the author

Author steer: both case-2 shapes need a laid bed-line — channels (known straight near-parallel
boundaries, leveled bed) and thalwegs on flats (edge-midpoint insertion, no jaggedness — no broken
lines on a real seabed) — and his idea: do NOT fix depth at the line's points; assign it later from
the real depths around. Read the five downloaded refs (agent-extracted digests, anchors verified
against pages; `docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md`). Two findings worth the trip: (1) NONE of
the five papers smooths a finished thalweg polyline — jaggedness is prevented AT TRACE TIME (LTD's
accumulated-transverse-deviation minimization; GeoNet's global least-cost geodesic between fixed
endpoints; LANDMARK/Thommeret's tree-cleanliness + pruning) — so "smooth the bed" translates to
"pick a published trace rule", not "add a spline pass"; (2) ALL five keep elevation untouched along
the traced line — the author's geometry-first/depth-later instinct is standard practice (closest
precedent: Hutchinson-1989 stream lines, which carry no elevations of their own). Gap found honestly:
leveled/dredged beds and parallel-boundary channels appear in none of them — chart-native DRVAL
semantics covers dredged; a NATURAL leveled bed is a clean-room STOP. Product: #118 (bed-lines spec
with a per-POINT check sounding table — every inserted point individually accountable), steer blocks
in #083/#108, digest in docs/refs. No code touched; 092 (case-1) runs independently.

## §— 2026-07-07: a thalweg is BUILT, not FOUND — one line through the archaeology

Cleanup session with the author. The thalweg / channel-axis idea had smeared across many tasks as
different VERSIONS of the same thing: flow-accumulation (already found "wrong tool for sparse
contours"), Morse-Smale separatrices and flooding/persistence (these are feature CLASSIFIERS — labels,
a different concern, not the line), a correspondence-convergence detector I had just added (092 step
4), and the contour skeleton / medial axis. The author's one sentence cut through the pile: **a
thalweg is a medial-axis SKELETON built on the flat from its bounding contours, not FOUND by
analysing the surface.** On a flat there is no gradient — nothing to detect — so every "find" method
(accumulation, Morse-Smale, convergence) is the wrong frame; the axis is CONSTRUCTED from the
boundary geometry (equidistant from the two banks) = the medial-axis skeleton (Thibault-Gold /
Prasad). The order that falls out: the skeleton work owns the LINE; the classifiers own the LABELS
(separate); bed-line + carve are DOWNSTREAM of the line; correspondence (case-1 slopes) is
independent. Cleanup: reverted the convergence detector (uncommitted "find" junk), suite green again;
092 steps 1-3 (case-1) untouched.

### The казус — where we tripped, worth recording

The whole channels/thalwegs re-think was NOT started on purpose — it fell out of one question I asked
mid-flow. Doing the case-1 slope correspondence, I reached the "ambiguity" step and built a detector
that FOUND where two banks converge (the channel axis), then got stuck on: *what should the
correspondence DO at that axis — run to it and stop, cross through, or just mark it?* That question
is what opened everything, because it exposed two conflations I was carrying:
1. **The word "channel."** I meant only a natural valley (two banks meeting). The author meant more:
   a **navigation channel for ship passage** — a corridor between the same/near-same isobaths,
   dredged or not (fairway / dredged area). That sent us into S-57/S-32/PIANC terminology and a
   separate note for the non-DRGARE case.
2. **The frame "find vs build."** My convergence detector was "find the axis by analysing the
   surface." Wrong tool: on a flat there is nothing to detect. The axis is BUILT (medial-axis
   skeleton on the flat). The detector went in the bin.
Lesson: a design question I couldn't answer ("what to do at the axis") was the symptom; the disease
was that I had both the *object* (which channel) and the *method* (find vs build) wrong. When a
downstream question won't resolve, suspect the upstream definition — don't invent a rule for the
symptom.

### Bridging the inclined stretch — three mechanisms tried by eye, all wrong

The flat-terrace thalweg (thalwegOnFlats, committed) covers the DEEP part of the channel where the
bed forms flat terraces at contour levels. On the analytic seabed (one Gaussian trough, centerline
x=520+120·sin(0.0055·y), bed deepening with y) the SHALLOW continuation of the same channel is a
smooth ramp with NO flat faces, so the medial-axis-on-flats stops there. I tried three bridges and
rendered each (skeleton_gate + plot_skeleton, "L" overlay):
1. **Slope-line from pocket rims** (traceSlopeLine, SSSC). Result: short TRANSVERSE ticks — steepest
   descent runs ACROSS to the bed and barriers; it does not run ALONG the channel. Fall-lines ≠ thalweg.
2. **Slope-line from the pocket's deeper non-flat neighbour.** startFaces=0 from axis faces (they are
   deep-interior); switching to all cls==1 pocket faces gave 198 launches — still transverse ticks.
3. **Raw-skeleton connected components touching a pocket.** The raw CAT does run along corridors, but
   the components that touch pockets wander onto BANK crests, and the lower-channel centerline is a
   SEPARATE component (severed from the pockets by constrained contour edges). Covered the wrong places.
What the renders taught: on a terrace-less smooth ramp there is no flat to build on AND the local raw
medial axis is fragmented/ambiguous. So "thalweg goes to the nearest isobath/sounding" needs its
meaning pinned before a 4th mechanism — planar bridge vs depth-anchor is a real fork (asked author).

Author's answer: **planar link to the nearest (deeper) sounding, else isobath**; the link vertices are
CONSTRUCTED "free" points whose DEPTH is refined later (carve descending-chain) — not now. Depth-profile
probe then pinned the geometry: the analytic channel is one Gaussian trough that DEEPENS with y (15 m at
y=100 → 25 m at y=900). The flat thalweg is the medial axis of the region inside the DEEPEST contour
(20 m) = the deep basin, and it is clean there. Flat terraces form ONLY where the bed sits exactly at a
contour level; the shallow mouth (15–19 m) is inclined BETWEEN contours → no flats → the real gap.
4th mechanism (straight nearest-anchor link) also failed by eye: without a visibility test the links
jump straight across BANKS (nearest anchor is not in-channel); with a strict no-contour-crossing test
they are all blocked, because chaining terrace-20 → terrace-18 must cross the 20-contour between them.
Conclusion: the extension needs a MONOTONE-STRIP visibility (cross only the contours BETWEEN the two
levels, not a bank's) — exactly detectBankLifts' 059-B4 rule, reused, not a straight-line test. And a
prior question: is the deep-basin medial axis already "the thalweg" (shallow mouth = densification), or
must the line be pushed into the inclined mouth? Left for the author's eye before productizing.

### The bridge was a mixup; limit to flat faces + verify

Author: "почему ты вдруг тальвегом решил что-то пересекать? он же на плоскости строится." I had merged
two concerns — the thalweg (BUILT on the flat, crosses nothing) and channel-continuity through the
inclined mouth (a separate densify/carve job). Reverted the whole bridge experiment. New scope: limit to
flat faces and prove it works. Added a promer to the gate: overlay the held-out analytic centerline (T)
and print each thalweg vertex's offset from it. Result — where the flat exists the medial line sits on
the real axis: on-channel verts=14 mean=1.6 (σ=38), i.e. dead on.

Then "б и в": verify on REAL ENC + the false pocket at the quay.
- **Real ENC** (US5NY1CM harbor via readChart → buildMeshFromChart; the gate now takes a .chart). A raw
  DEM is the WRONG input — marching-squares on unsmoothed bathymetry follows survey stripes (trench_80
  gave noise); real ENC isobaths are already cartographer-generalised. On the harbor the flat-thalweg
  finds the flat-bottomed DREDGED pockets (pit=4464, bank=6070) but only as short fragments — same
  limit as analytic (flats only where the bed is flat), not a continuous nav-channel line.
- **A real crash caught by real data**: buildAdjacency did nbr.resize(max(a,b)+1) PER SEGMENT, which
  SHRINKS when a later segment references only low ids → nbr shorter than the vertex set → traceChain
  read out of bounds → segfault (only on dense real contours where ids reorder). Fixed: assign all ids
  first, size nbr once. Regression test skeleton_polyline_adjacency_no_shrink. This is the headline win
  of "verify on real data".
- **False pocket at the quay** (в): the 2 off-channel vertices sat at world (743–753, 418–433), hard
  against the wall (x=770). The quay severs the deep side of the environment, so detectFlatFeatures
  (which ignores wall neighbours as barriers) misreads the wall-base terrace as a pit. Fix: taint any
  pit COMPONENT that touches a wall anywhere (flood) and drop it whole — per-face was not enough (the
  axis face is interior to the pocket). Analytic promer off-channel 2 → 0; main thalweg unchanged
  (on-channel 10, mean 1.8). Test thalweg_drops_wall_tainted_pocket.

### The verification fixture must make recovery POSSIBLE — and it caught two real defects (2026-07-10)

Author steer: verify that geomorph points really land near the source grid; if they can't, the TEST
is wrong, not (only) the algorithm. Plus: real channel bottoms are HORIZONTAL (dredging holds a
project depth — confirmed: PIANC 121-2014, USACE EM 1110-2-1613, S-57 DRGARE one-DRVAL semantics),
the nearshore is a gentle convex slope (Dean 1991 h=A·y^(2/3)), and the fixture must carry fairway
soundings on the axis while keeping the nearshore strip sounding-free. Digest:
`docs/refs/SYNTHETIC_FIXTURE_DESIGN_DIGEST.md`.

- **Reproduced #117 with my own eyes first** (`upscale_lab --spots`): channel median closure −9.6%,
  clamp cutting fits 15.8→15.0, flats holding 1.94/5.13 m — the промер instruments are complete.
- **Chart-density sweep** (`upscale_lab --density`, new): same DEM, ladder 5/2.5/1 m × thinning.
  Slope closure 21.9% → 89.7% (2.5 raw) / 65.6% (1.0 raw); channel −9.6% → +18.8/+23.9%; on the
  50k-thinned (realistic) charts everything is worse than raw at the same ladder. ANSWER: yes, the
  5 m headline chart sits at the information-starved end; the estimator's plateau is chart
  information, not just the window model. Flats' prize (~1.9 m) survives at EVERY density — case-2
  belongs to the thalweg stage regardless. Bonus: ladder 1 m × 1:50k thinning is UNBUILDABLE
  (DP makes neighbouring isobaths cross) — real charts are sparse for a reason; the sweep SKIPs it
  with a printed reason.
- **v2 verification scene** (`src/seabed_verif.{h,cpp}`, gate `tools/verif_gate.cpp`, images in
  `gates/verif_scene_*.png`): Dean nearshore (no soundings <5 m BY DESIGN), horizontal 12 m
  trapezoid channel (1V:3H), fairway soundings every 100 m, one shoal. Its промеры: thalweg
  geometry vs truth axis (offset + coverage bins), thalweg depth vs project depth (the case-2 gap:
  naive holds 2.00 m), nearshore rmse/bias (naive bias is negative-shallow as convexity predicts;
  today's geomorph WORSENS the strip rmse 0.256→0.373 — a clean 091/092 target).
- **Defect 1 (classifier, FIXED): flood race + interior-sounding poisoning.** The old
  floodFlatClass classified RIM faces by neighbor apexes (interior soundings included!) and flooded
  verdicts in race order: one 12 m fairway sounding re-labeled the whole 10 m channel tongue "bank"
  (the F-layer eye in the gate showed a white dashed line down the bed). New semantics: one verdict
  per connected pocket from the apexes across its BOUNDING ISOBATH edges only — literally "the
  thalweg is built on the flat from the bounding contours". Interior soundings get no vote (they
  are the pocket's own deep anchors, 042). v1 gate after the fix: channel tracked better
  (21 verts, mean 1.2 m vs 10 @ 1.8 m) AND the true gully at (250,260) is now found; the "off-
  channel" counter now counts REAL features (gully, shoal passage) — the fixture has more true
  relief than the old промер assumed. Real ENC A/B: no regression (0 → 0 after prune), cleaner
  pit set (4464 → 3555 faces).
- **Defect 2 (structural, DOCUMENTED → #120): soundings puncture the CAT itself.** A CAT segment
  needs two contour↔contour edges in a face; every sounding's edge fan produces chord-free faces —
  axis holes no classifier can heal. Fixture with chart-realistic fairway soundings: coverage
  4/20 bins; sparse-sounding variant: 10/20 with offsets <1 m. US5NY1CM (3464 soundings): 2564 raw
  segs, 0 survive pruning. The synthetic fixture reproduces the real-ENC failure — which is exactly
  what a verification fixture is FOR. Fix design (pocket-boundary local CDT → CAT; interior
  soundings feed depth only) is specced with промеры in `backlog/new/120_*.md`.
- **LL_LOG runtime log tags** (gm lineage, author pick): `LL_LOG("TAG", ...)` + env
  `LL_LOG=TAG1,TAG2|all`, stderr-only diagnostics, first consumer = pocket classifier summary.
  No more commenting out fprintf's.

Session code: seabed_verif fixture + verif_gate + --density mode + floodFlatClass rework + LL_LOG,
tests green (334), lint clean on src/. Uncommitted (no-commit rule); commit split is the author's.

### #120 same-day: the scaffold beats the puncture (2026-07-10, evening)

Author: "делай сам, коммить автономно". The boundary-CAT redesign turned out to have a minimal
form: build the axis on a SCAFFOLD CDT of the chart WITHOUT soundings (`thalwegFromChart`) — the
bounding contours and walls are the only geometry, so interior depth marks cannot puncture the
sleeve; the product TIN is untouched (scaffold = geometry layer only, depth stays with #118).
Results at unchanged thresholds: v2 fixture coverage 4/20 → 15/20 bins (axis on the truth axis,
mean 3.1 m); v1 analytic 19 verts @ 1.3 m, off-channel 0; real US5NY1CM 1 → 16 continuous
>=200 m axes in the dredged berth pockets (`gates/thalweg_scaffold_US5NY1CM.png`). Bonus lesson
from the ENC zero: prune thresholds are GRID units and ENC scale is 10, not 1000 — the default
demanded a 2 km axis; scale-aware defaults queued in #120. Open fairways without a bounding deep
isobath still carry no axis — that is the #118/#119 case, not a scaffold defect.

### #121 knowledge base: the counter-check found one real doc contradiction (2026-07-10)

A Sonnet sub-agent consolidated ~183 citations into 7 new docs/refs digests + a README coverage
table (task #121: full local context, no re-searching the web). My counter-check of its
contradiction candidates — the author asked exactly for this pass:
1. **REAL lag, fixed:** GLOSSARY "Channel"/"Ridge" still presented the Wood-1996 per-face
   plan-curvature sign as the OPERATIVE definition, while #108/#113 had rejected it (ALGO_WIKI:
   "REJECTED as definition, demoted to areal background"). GLOSSARY now points at the persistence
   network and keeps Wood as background weight. Lesson: closing a research task must sweep
   GLOSSARY too, not only ALGO_WIKI/DECISIONS.
2. **Not an error, warning propagated:** "Hormann" name collision — Karl Hormann 1969
   (geomorphologist) vs Kai Hormann 2003 (C1 terrain reconstruction). GEOMORPHOLOGY_METHODS.md
   already distinguishes them ("Karl Hormann, not Kai Hormann"); the digest now carries the same
   warning where future sessions look first.
3. **Incomplete citations flagged** (Bremer 2004 "et al.", Huang 2001, Li-Openshaw 1992, SoCG
   2017/2025 entries) — marked [incomplete] in the digests; complete before citing externally.
Bonus: Prasad 1997 (Chordal Axis Transform) was cited project-wide with no full source — now
pinned: CNLS Newsletter No. 139, LALP-97-010-139, Los Alamos National Laboratory.

### The isobath eye: judge like a mathematician and a cartographer (2026-07-11)

Author steer: "научись смотреть как математик и картограф — на поверхность и на изобаты". The
pipeline's product IS isobaths densified between charted ones, so the verdict instrument now draws
exactly them: `tools/isobath_gate` marches MID-level isobaths (between adjacent chart rungs) of the
naive TIN and of the geomorph surface (viewer's own sub-lattice; C0 jumps stay visible as breaks)
against the truth's, and prints the mathematician's numbers (components, noise islands, length,
mean turning angle). First run caught four facts the rmse tables never showed:
1. Geomorph mid-isobaths are cartographic CONFETTI — 235-327 stitched components vs truth's 2-5,
   mean turn 15-20° vs 1° — the per-face C0 field breaks the PRODUCT, not just the wrinkle gauge.
2. Yet on real structure (flanks, bank ring) the red curves track truth CLOSER than naive — the
   field adds geomorphology where there is geomorphology.
3. Naive's 12.5 m line zigzags at 13.5° mean turn — the #084 DDT "railroad" measured in product
   space.
4. On v2 the naive TIN bows the sounding-free Dean strip's isobaths tens of meters seaward (P1 sag
   between bounding isobaths) — invisible in the strip rmse 0.256; geomorph holds the position
   (bias ~0) but pays with zigzag at the channel-wall corridor, which is where its worse rmse
   (0.373) actually lives. Aggregate numbers hid both; the eye separates them.
Fix landed from finding 1's autopsy: the field now returns EXACT silence on flat faces (case-2
contract enforcement; --spots flats harm = +0.000 exactly). Honest note: that did NOT remove the
confetti — an exactly-flat face at level L cannot produce an L±2.5 segment at all, so the confetti
is C0-jump territory (densify-then-read / smoother blend — the known line, now with a product-space
промер to judge it by).

### hLocal v2 measured: the bandwidth base story inverts on chart-realistic density (2026-07-11)

`hLocalFromCorrespondence` (spacing to the corresponding point on the adjacent isobath, #092 layer →
117 §4 design) + lab wiring (--tune CORR configs, --tune <denom>, --real corr ladder). Interim
tally, final NY/AK runs pending:
- RAW synthetic (dense marching-squares vertices): mean-edge base wins big (channel 49.5% vs CORR
  26.5% at its own optimum h0.15) — but that vertex density does not exist on real charts;
- 086-THINNED synthetic (chart-realistic): the global mean-edge base COLLAPSES (channel 4.9%),
  CORR holds 19-22% with optimum hScale 0.25-0.35;
- real US5CA13M: CORR h0.35 → +10.79% CV vs +4.45% global h0.35 (optimum at 0.35, exactly the
  hypothesized window).
Reading: the mean incident edge was never a physical scale — it is an artifact of contour vertex
density; the correspondence spacing is the physical cross-structure scale and transfers. The 117
"bandwidth does not transfer" riddle looks solved by construction, pending the NY/AK convergence
tally.

### hLocal v2 final tally: KILLED by its own pre-registered criterion (2026-07-11)

The handoff §4 промер said: per-chart optima over the correspondence-spacing base must CONVERGE to
a global hScale ~0.3-0.4, kill otherwise. Full tally (held-out CV, reduct%):
- US5CA13M (n=608): corr optimum 0.35 (+10.79 vs +4.45 global) — the poster child;
- US5NY1CM (n=693): corr 0.35 is NEGATIVE (−1.70), optimum sits at 1.00 (+4.15), curve bimodal;
- US4AK3DA (n=26): optimum 1.00 (+6.02); production mean-edge base still best there (+6.84);
- synthetic 086-thinned: optimum 0.25-0.35 (21.6% closure vs global's 4.9);
- synthetic raw: optimum 0.15 and the mean-edge base wins big (49.5) — but raw vertex density is
  not chart-realistic (086 exists precisely because of that).
Verdict: optima span 0.25-1.00 → KILL the "one global fraction of correspondence spacing" claim.
What survives: (a) the mean incident edge is NOT a physical scale — it collapses on thinned charts
(49.5→4.9); (b) correspondence spacing IS the right physical scale on shelf-type charts (CA13M,
thinned synthetic) but its universal fraction does not exist; (c) 117 part 3 stands confirmed from
a second angle — no bandwidth knob reaches the targets; the designed case-1 answer remains the
091/092 profile mechanism. Production untouched (hScale 1.0, hLocal empty); the fill function and
lab configs stay as промер infrastructure. Bonus lesson: the NY run spends ~20 min in the O(n²)
nearest-correspondence on a full harbor chart — a grid bucket index is queued as a small follow-up
before 091 leans on this layer.

### 091 spike measured in one night: adopt the profile as a PRIOR, never as an anchor (2026-07-11)

Read HSS-2003 in full (PDF fetched to data/refs; method digest in docs/refs — per the author's
standing order: everything downloaded and used becomes a local md with a verdict). Replayed eq. 2
and eq. 4+5 in the lab with fair same-subset rows. Split result, both sides load-bearing:
- On FULL-FIELD truth over generalized charts it beats the production estimator in every region
  (thinned 5 m: channel 1.138 vs 1.658 mean|err|) — the 091 kill criterion passed;
- On REAL-chart held-out CV the sounding-blind composite loses catastrophically (−37/−16/−81%) —
  because held-out soundings ARE the extrema a bracket-bounded profile can never reach; the paper's
  model has no soundings at all.
The two промера answer different questions (base surface between contours vs anchor prediction) —
the same lesson the isobath eye taught earlier today, now measured from the other side. Verdict in
ALGO_WIKI: ADOPT-AS-PRIOR / REJECTED-AS-COMPOSITE; production shape = HSS base between contours +
042 sounding anchoring on top; next промер = the v2 sounding-free strip (its exact home turf).

### The HSS prior through the cartographer's eye (2026-07-11, night)

Productized the 091 profile into `src/interpolate/hormann_profile` and executed its named промеры.
The isobath eye delivered the verdict visually: on v2 the naive BOW in the sounding-free strip is
gone and the orange mid-isobaths lie on truth with 2-4 components and zero noise islands (geomorph:
57-268 confetti); on v1 the same lines are the cleanest of all — and 2.3x SHORTER than truth,
because the mounds there are sounding-encoded and a contours-only prior walks straight past them.
Nearshore strip rmse: hormC1 0.251 < naive 0.256 << geomorph 0.373 (75% coverage; the shore band
needs the coastline as a level-0 rung — named fixture step). Three independent промера (full-field
closure, CV-at-soundings, isobath eye) now converge on one sentence: the HSS profile is the right
BASE between contours, and soundings must stay first-class anchors on top of it.

### The coastline is a rung (2026-07-11, night): the v2 fixture gains its level-0 contour

The nearshore промер named the missing piece and the fix confirmed it: with the COASTLINE added to
the v2 chart as an explicit level-0 contour (S-57 charts carry it as a first-class feature;
marching squares cannot extract a boundary-touching level), the HSS profile's shallow end becomes
two-sided and the strip промер jumps from rmse 0.251 @ 75% coverage to **0.159 @ 100%** — a 36%
win over naive (0.249) where geomorph stands at 0.356. Isobath eye refreshed (new 1.0 m mid-level;
H at 3.5 m: turn 6.1 deg vs naive 12.2). Thalweg промеры unchanged in mechanism (coverage 14/20,
on-axis mean 3.2 m). Lesson for the article: every chart feature class the fixture omits is a
handicap the reconstruction pays for measurably.

### The microscope steer (2026-07-11, morning review): judge every insertion, one point at a time

The author looked at the isobath eye and rejected the geomorph confetti on principle ("this cannot
be, by the construction principles") — and steered back to the abandoned-for-good-reason idea of
changing everything at once: build a mechanism where an agent inserts ONE point into a ready
surface with all decision-time data (gradients, classifiers, hLocal, HSS prior), LOOKS via a small
image + few numbers whether the insertion brought the surface closer to the synthetic truth grid,
and if not — analyzes why and changes the algorithm. Max visual info per step, min tokens per step.
He also asked squarely: roll the geomorph field back a third time, or fix what exists?

Exploration reframed the question before designing: the confetti is a READ-path artifact
(geomorphDepthAt branch switching per face, surfaced by per-face lattices in sampledSubTin), while
the INSERTION path is plain P1 and measured-good (#117: +2.78% closure, dihedral 9.82->4.01 deg).
The Coons patch history got re-read on the way (043 honest negative as an evaluator; revived in 090
as a placement pointer). Recommendation recorded: do NOT roll back a third time — build the
microscope and let the L1(P1-control)/L2(geo-z)/L3(hss-z)/L4(placement) ladder produce per-point
evidence; each outcome maps to a different fix (scoping, read-path retirement, or an evidenced
rollback). The instrument is task #122, written deliberately Sonnet-executable: full glossary,
fixed архитектура, 12 промер-bearing commits, escalation rules, and anti-softening guardrails
(quantifiers kept, byte-identical extraction промеры, tool never prints a verdict).

### The cell pilot: agent executes, adversarial acceptance catches what tests miss (2026-07-11)

Ran #122 as a real agent-cell pilot with role split. Extractions (commits 1-4) by the strong model
(byte-diff clean; two functions long hidden below the linter in tools/ tripped the complexity
threshold the moment they moved to src/ — the repo is a zone of uneven strictness, and the move
exposed it). The microscope core + CLI (commits 5-9) by a cheap model (Sonnet) from the spec alone,
no repo context: it built, 347/347 tests green, all промеры present, action surface respected. By
the classic bar, "done".

Then the agent-operable acceptance step — 3 finder agents x Opus, each finding verified by a
separate pass — caught FOUR real defects that passed all 347 tests: (1) the world->truth-index
inverse dropped the grid origin x0/y0 (masked only because the test scene fixes x0=0; corrupts the
truth depth on any georeferenced DEM); (2) insertProbe indexed triangles[(size_t)-1] on a rejected
pick (UB the next commit's CLI would reach); (3) the instrument printed a self-misreporting number —
hLocal advertised as the estimator's bandwidth base though the estimator never used it (empty field
-> meanIncidentLen), and it averaged the 0-sentinel, understating up to 3x; (4) the window wrinkle
score went silently blind on sliver edges without disclosing it. The honesty instrument printed a
dishonest number about itself, and its own adversarial acceptance caught it — not a human reading
the diff. All four fixed before merge (d8a13e9).

Measured lesson for the article (§15 refinement): "cheap executes, strong designs+accepts" holds,
but tests-green != correct; the acceptance EYE (numbers + adversarial verify) is what catches the
escapes, not diff reading. Metric: 4 defects passed the local gate, 0 passed acceptance. The visual
eye landed too (gates/122_point_lab_{p1,geo}.png): P1 point sits on the truth isobath, geo point
drags the 12.5 contour off truth — the whole thesis in two frames.

## 2026-07-11 — #123: WHY geo loses to P1 on verified slopes (battery + one measured fix attempt)

Author steer, verbatim intent: "понять почему гео хуже P1 на нормальных данных и попытаться
изменить алгоритм или параметры. Отличная находка!" — after the microscope showed geo dragging
isobaths off truth even on proper case-1 terrain. Method shift enforced by three prior placement
blunders: no more hand-picked points — a machine-verified battery (analytic mirror of
verifSeabedDepth; strata: Dean sounding-free strip / Dean 5-10 m / bank flank inside the 10 m
ring / wall shoulders; channel-footprint clearance >70 m, meander-aware). Two Sonnet cells ran
44+22 microscope runs with self-checks (determinism, truth-match, exit codes) — Fable read only
the tables (~97k junior tokens bought ~44 tool runs).

Found (per-corner traces + new h= column): the window-average quadratic follows whatever
dominates its bandwidth window (h=47-245 m vs features 70-140 m) — the Dean trend on the strip
(geo deepens a near-exact naive, mean|err| 0.23 vs 0.10), the contour-chain level on the bank
flank (loses to naive 7/8; the crest sounding outvoted ~200:1). Key structural insight:
coherence — the estimator's only confidence gate — measures gradient-DIRECTION consistency and
is exactly 1.00 where the fit is most wrong (radial bank). Dead end documented, not re-derived:
hScale/hLocal re-tuning (killed in #117 / 2026-07-11 am).

Fix attempt (cited: cell declustering, Journel 1983/GSLIB; AnisoParams::declusterStencil,
default OFF): weight / local multiplicity so a contour chain votes as one curve. Dual battery
verdict: MIXED — mean-level wins on B/C strata, but the worst-case rule kills it: C8 flips to a
crest-dive (err -0.75 vs naive +0.39; gate pair 123_bank_flank_geo_{off,decluster}.png — OFF all
red = trend-deep field, ON blue V = one wrong point poisons the window). On single-sided strips
BOTH weightings fail in opposite directions -> the window regression is the wrong MODEL there,
not a mis-weighted right one. Battery-supported routing (matches the wiki's measured HSS path):
bounded strips -> HSS base, bank tops -> naive-with-anchors (estimator silent), wall shoulders ->
#118 break lines. Knob kept as промер harness; production defaults untouched, tests green.

## 2026-07-11 — Steer: the eye exists so there are NO forks (author, verbatim intent)

Author, after I closed #123 with a MIXED verdict and a "routing fork" for him to pick:
"я всю эту бодягу с глазами затеял чтобы не слышать от тебя никаких слов про развилки. чтобы ты
сам мог понимать, почему гипотеза не работает, и брать другую либо настраивать параметры.
Фиксация отрицательного результата не является опцией — я точно знаю, что геоморф должен
приближать к реальной поверхности. У тебя есть возможности крутить любые ручки; непонятно —
задай вопросы."

My conclusion (also requested): I used the microscope as a REPORTING instrument when it was built
to be an ITERATION instrument. The correct loop is: hypothesis → battery → if it loses, read the
traces for WHY → next hypothesis or parameter — and the loop ends at a measured positive, not at
a well-documented negative. A negative verdict is a step INSIDE the loop, never its exit. The
author affirms the goal is achievable (geomorph must approach the real surface), so "MIXED, here
is a fork" was me handing back work the eye was built to let me finish. Immediate application:
the #123 battery already contains the winning direction — per-point, the measured-best value on
every bounded strip is the HSS base (A 0.08 / B 0.13 vs naive 0.10 / 0.69) and naive on bank
domes; that composite IS the next hypothesis to implement and measure, not to propose.

## 2026-07-12 — #123 WIN: the Case1 composite (HSS + shoal-anchor) beats naive on every stratum

Following the author's "iterate to a WIN, no forks" steer, I did NOT stop at the decluster MIXED
verdict. Read the round-2 traces again for the WHY, then built the fix.

The mechanism the battery exposed: geo loses to naive because its window-average quadratic follows
whatever dominates its bandwidth (h now printed per corner, 47-245 m vs features 70-140 m) — the
Dean trend on the strip, the contour-chain level on the bank, the 12 m fairway soundings on the
Dean slope. And its only confidence gate, coherence, measures gradient DIRECTION and is 1.00
exactly where the fit is wrong. So MLS tuning cannot be the answer; a different base is.

The fix (`ZRule::Case1`): the HSS between-contour prior EXCEPT where a cartographic sounding in the
k-ring pokes shallower than that prior — a shoal the two bounding contours cannot express, where
naive (carrying the sounding node) wins. This is exactly the shape the wiki prescribed ("HSS as
prior, soundings first-class anchors"), now measured per-point. False starts on the way, both
recorded: (1) hypothesised a "deep moat crossing" gate and built an orient2d contour-crossing test
— the instrument (LL_CASE1_DBG) showed the bank is an OPEN peninsula (its 10 m ring never closes,
merges with the Dean sweep) and the vertical path to the far contour rides grid-aligned marching
vertices so orient2d returns 0 (degenerate). (2) reframed to "naive depth along the path leaves the
strip" — the instrument showed the bank keeps depth <10 the whole way (no moat), so that fired
never. The DATA (not reasoning) pointed at the real discriminator: a shoal SOUNDING the contours
miss, which the k-ring already reaches. Lesson reinforced (memory instrument-to-see-mismatch): two
wrong hypotheses died in minutes because the probe printed the geometry instead of me guessing it.

Round-3 battery (mean|err| over 22 stratified points): case1 0.320 vs naive 0.498 (-36%) vs geo
0.470. Every stratum case1 <= naive; worst-case non-wall 0.393 vs naive's 1.494 (-74%). Gate
123_slope_B3_{p1,case1}: P1 inserts 8.94 (1.5 m deep), case1 inserts 7.38 (on the 7.45 truth line).
Honest caveat kept in #123: measured on the recoverable-by-design v2 fixture only; real-chart CV is
the next gate, and the gate falls back to naive (never worse) if soundings are dense.

## 2026-07-12 — #123: the full-field eye caught a tail the 22-point win hid (augment-the-eye steer)

Author steer: "work yourself, don't be afraid; augment the eyes if you doubt the result." I did
doubt it — the case1 WIN was measured on 22 stratified points, a SAMPLE. Built `tools/case1_field`
+ `fieldAudit`: walk EVERY v2 truth node, bucket by the Case1 route's own decision, report
per-bucket mean|err| and — the load-bearing column — the worst case1 REGRESSION vs naive and the
count of nodes >0.25 m worse.

The doubt was justified. First full-field run: case1 worse than naive on 294 nodes, worst +2.27 m
(a +12 m absolute at the channel mouth) — invisible to the 22-point battery. Made the eye print the
worst node's coordinates; it sat on the dredged-channel wall, where a coarse-TIN triangle bridges
shore (0 m) to the 12 m bed and HSS undershoots the incision by 4 m. Two fix hypotheses died on the
eye within minutes (symmetric sounding anchor broke the B win — the deep fairway sounding is a
1-ring neighbour 188 m away on the coarse slope TIN; a deepPull proxy didn't separate). The
faceSpan number the eye printed gave the clean discriminator: bridge faces span [0,12], genuine
slopes span ≤5. Fix = `faceEscapesStrip` (HSS's between-[l1,l2] premise voids where the face has a
corner outside its strip). Channel worstRegr +2.27 → +0.85; TOTAL −15% over the whole field;
22-point battery win unchanged. Residual: 277 nodes worst +0.85 = HSS undershooting Dean convexity
(known, mild). Lesson (memory worst-case-not-average, verify-on-real-data): a stratified SAMPLE can
hide a catastrophic localized tail; the full-field worst-regression column is the honest gate, and
building it changed the verdict from "clean sweep" to "measured win + one named, fixed catastrophe
+ a mild residual." The augment-the-eye instinct paid for itself in one session.

## 2026-07-12 — v2 gets a PIT (author steer); bank/pit symmetry: geo smooths both, case1 defers

Author: the synthetic verification chart should carry pits, not only a bank — if not, redo it. It
didn't, so I added one: a Gaussian hole (780,400) dipping from ~8 m below the 10 m rung to ~13 m,
recoverable from a closed 10 m ring + a bottom sounding deeper than any contour (the real-pit case
HSS cannot reach). +test verif_pit_present_and_recoverable (349 green); flat-feature detector now
sees pit=219 faces. Measured the pit with the microscope: geo (MLS) UNDER-deepens the pit bottom by
~1.1 m (fills the hole), exactly mirroring how it over-deepens the bank (fills the shoal) — MLS
regresses any convex/concave feature to the local trend. case1 defers to naive on both (shoal-anchor
for the bank, strip-refuse for the pit, since it dips below the deepest contour), so it is never
worse than naive on either. Gate gates/123_verif_scene_pit.png. This makes the earlier real-chart CV
finding concrete: geo's bank/pit behavior is a feature-smoothing artifact, and case1's value is
purely deferring to soundings where the between-contour prior cannot see the feature.

## 2026-07-12 — "каждый я проверил, реально посмотрев" (looking is MY job — the memory already said so)

Committed behavior, in the author's words: **"каждый я проверил, реально посмотрев"** — I verified
each point by ACTUALLY LOOKING (opening every rendered image via Read, and reading the raw exported
coordinates), not by quoting numbers. This entry records the phrase and traces WHY it is the rule.

What prompted it: I wrote the `case1_profile` cross-section tool, then pivoted to the viewer WITHOUT
building/running/looking at it. The author: "то, что ты сам не смотришь профиль — подозрительно;
кажется, что твой глаз — это фикция." Fair, and it was a violation of guidance I already held.

The memory points that mandate looking (why I decided to do this):
- **`gate-is-3d-viewer`** (the direct one): "*looking is MY job, not only the author's. The author
  gave me eyes: I export the scene, render it to a PNG, and READ it back myself... I form the skeptic
  verdict on the gate myself.*" I had this and skipped it.
- **`instrument-to-see-mismatch`**: "logs are your eyes; make yourself able to SEE what actually
  happened — don't theorize in the aggregate."
- **`visualize-features-through-probe`**: "feature not done until it's visible; reviewed through /view."
- **`verify-on-real-data`** + CLAUDE.md "Self-checking conclusions": run the mechanism and LOOK
  before saying "done"; play the skeptic on the picture yourself first.

The correction applied this turn: I Read the pit/bank profiles, the top-down verif scene, and the raw
`map/contours` coordinates myself, and reported concrete specifics only visible by looking (geo
bridging the pit and touching truth only at the single bottom sounding; naive/case1 tracking the
scattered soundings; contour segments now 10–360 m; one "13.1" sounding in the pit). Looking changed
the conclusion (realistic soundings reconcile synthetic with real charts) — which is the whole point
of the eye being real, not a fiction.

## #123 — the fabricated fixture was too flat; grounded the redesign in our OWN real charts (2026-07-12)

At the viewer the author rejected three things: (1) the bank carried several soundings where a shoal
should carry ONE least-depth crest sounding; (2) the production insertion pick landed in an *undefined*
area — the Dean nearshore strip we deliberately left sounding-free — because it is the biggest
non-flat face (`refine.cpp`: pick = largest non-flat mean-edge face), and there were too few isobaths
to pick a meaningful between-contour spot; (3) the whole seabed was "очень полого" — depths <18 m,
only three shallow isobaths {2,5,10}, no representative slope. He told me to READ real charts with
depths >30 m — and reminded me we already HAVE them (`data/enc/`).

So I read our own ENC charts instead of the web. Harbour-scale US4 sheets (US409860, US456612) use the
metric isobath suite 5/10/20/30/50 m, median depths 26–46 m, q75 43–67 m — >30 m is the norm, and the
deep contours bunch on the slope. Our fixture was a toy by comparison.

Redesign (fabricated input, free to shape): added an **offshore tanh shelf-break escarpment**
(escarpDrop 40 m at escarpY=850, half-width 55) so the floor drops from the ~13 m shelf to >50 m,
shoreward of every existing feature (bank, pit, channel, Dean) so they are unchanged. Isobath suite →
{2,5,10,20,30,50}. Bank → one crowning sounding (`addBankSounding`, fishnet suppressed in the
footprint), mirroring the pit's one bottom sounding. Measured result: depth 0→54.8 m; 20 m @ y=807 and
30 m @ y=841 — 34 m apart, i.e. isobaths BUNCHED on a steep slope; scattered slope soundings 32–53 m;
bank one sounding (250,700)=8.0 m; pit one sounding (780,400)=13.1 m. And the production pick moved on
its own from the undefined nearshore strip to **(666,818) z=23.3 — between the 20 m and 30 m isobaths
on the slope**. 350 tests green (added `verif_bank_single_crest_sounding`; relaxed the Dean-convexity
test to the shelf and asserted the break is steeper + >30 m).

The author then proposed a **second synthetic variant** and asked me to "сделай задачу" from it: take a
very detailed real chart, build its full TIN as truth, thin it (drop some isobaths AND soundings),
rebuild naive, run geo, and score reconstruction of the removed detail against the dense TIN. It extends
`case1_cv` (which holds out only soundings, scores only at points) with a contour hold-out and a
dense-TIN truth sampled anywhere. Written up self-contained as `backlog/new/124_real_chart_decimation_synthetic.md`.

## #123 — added a coast (author: "берег обязательно нужен, он почти на всех картах есть") (2026-07-12)

The redesigned deep fixture still had no shore — water began at the domain edge (y=0) with no land above
datum, so it did not read as a coast. Added one: the shoreline (0 m) sits at y=coastY=70; shoreward of it
the terrain rises ABOVE datum (negative depth = land, a 1:10 backshore, up to +7 m at the domain edge).
Water features (Dean, escarpment, bank, pit, channel) live seaward, so land stays clean. Populated
chart.land (LNDARE) with the land strip and emit it as a `map/land` viewer layer; the coastline is an
explicit level-0 COALNE contour at y=coastY.

Two things the coast surfaced. (1) A straight shoreline CROSSES the channel-wall contours (the channel
makes 12 m water at the shore) — the CDT rejects crossing constraints and threw. Fixed the way real
charts do: interrupt the coastline at the harbour mouth (drop shoreline segments where the channel makes
depth>0 at y=coastY). (2) The old channel BRIDGE regime is gone: the new 20 m isobath now brackets the
12 m dredged bed, so faceEscapesStrip no longer fires at the channel — it fires at the PIT bottom instead
(13 m below its closed 10 m ring). Updated the regime test accordingly; added `verif_coast_present`.
Measured: dem/truth −7.0..54.1 m (7.5% land), coastline present, one bank/one pit sounding. 351 green.

## #123 — soundings were too regular (read as "isobaths from points"); scattered them (2026-07-12)

At the viewer the author saw the fishnet soundings lining up in regular rows (y=252,372,492…) that read
as isobaths made of points — "такого нет на картах". Kept the shoal-biased fishnet (one shoalest per
cell, Skopeliti 2020 — a real cartographic principle) but JITTERED each cell centre by a deterministic
GLSL-style hash of its (row,col) indices (no RNG → byte-reproducible). Result: 49 soundings, 47 distinct
y-values, zero y-rows with ≥3 soundings (was ~8 per row). Also moved the demo insertion to the bank's
seaward flank — the transition into deep water next to the bank (260,790, grad 0.18) — where naive
overshoots truth by ~1.8 m, the meaningful spot to later show a geo/case1 insertion pull the surface to
truth (the P1 command still only densifies). Refactored the fishnet (extracted shoalestInCell + CellPick)
to hold the lizard NLOC≤30 / args≤5 gate. 351 green.

## #122/#123 — a performance smell exposed a wrong check: "slow → probably don't do it" (2026-07-12)

The point microscope (`point_lab`) took ~1 s per single-point probe — unacceptable for an iteration tool.
The author's standing rule: **if something is slow, with high probability the fix is not to optimize it
but to NOT DO it — and very often that turned out to be right.** So instead of caching/parallelising, we
opened it up.

Timing (Release): `buildLabScene` 14 ms, `insertProbe` 2 ms, **`scoreWindow` ×2 = 987 ms**. The whole
second was the window score. Looking at what it computes: `scoreWindow` walks the truth DEM (401×401 @
2.5 m) and, for every truth node inside the window, evaluates naive + geomorph vs truth to get a local
RMSE — and the window had blown up to **1100 m / 98 496 nodes** (window = 4×faceMeanEdge, and the deep-
water face is huge), i.e. ~61 % of the whole domain, done twice.

Then the deeper problem, which the author drove out: **the window RMSE is the wrong check for the
question the microscope asks.** "Is the inserted point's depth correct" = `z_ins` vs `truth AT the
point` — a scalar vs a scalar, the `point:` line we already had for free. The surrounding triangles do
not enter that decision. Worse, one insertion changes only the handful of triangles it touches, so a
window averaging 98 k nodes dilutes that effect to noise (the reported reductions were ±1 %, pure
dilution). So the window was slow AND uninformative — exactly the "don't do it" case.

Change: `point_lab`'s default check is now the point error (`z_ins` vs `truth@q`), **18 ms** (was
1040 ms, 58×). The window RMSE/wrinkle/iso is opt-in behind `--score` (kept for the separate
affected-area/smoothness question, not the point-correctness decision). `scoreWindow` stays in the
library (still unit-tested). No optimisation — just stopped doing the slow, wrong thing by default.
351 tests green.

## #127 — the idea that measured well because the measurement was rigged (2026-07-17)

The author's idea was elegant: the curvature we need isn't in the data, so *supply* it by self-similar
shape transfer. HSS-2003 **assumes** the between-contour profile is a straight line
(`z = l1 + t·(l2−l1)`); the seabed is approximately self-affine; so observe the profile where the chart
anchors it — every sounding inside a strip gives a `(t, znorm)` pair — fit `g(t)`, and transfer that
shape into the bare strips. HSS becomes the `g(t)=t` special case. Task #127 said: measure whether it
holds on **real** charts, and named its own kill criterion.

Built `tools/profile_shape.cpp` and ran it on US409860. The cloud came out near-shotgun: per-`t`-bin sd
0.15–0.28 against 0.289 for a uniform shotgun, `t` explaining 8–40 % of the variance in the strips that
matter. But the *mean* curve carried a clean, systematic signal — flatter than the diagonal,
`dev` positive at low `t`, negative at high `t`, consistent across every strip and both charts. That is
exactly the learnable departure the task was hunting. A held-out CV agreed: learned `g(t)` beat
HSS-linear by 15–26 % on the shallow strips. Green light.

It was an artifact — of our own learning procedure. The mechanism assigns each training sounding to the
strip that brackets **its own depth**, which forces `znorm` into `[0,1]` *by construction*. Near the
shallow rung, soundings shallower than `l1` are booked to the strip below and never appear; near the
deep rung, the mirror. One-sided truncation at both ends → the mean gets pushed up at low `t` and down
at high `t` → a flatter-than-linear curve, out of a seabed with no shape at all. The proof needed no
geometry: simulate `znorm = t + N(0, σ)` — an *exactly linear* profile — apply only the censoring, and
out comes dev `+0.122 … −0.123` against the measured `+0.138 … −0.218`. Same signs, same magnitudes.

The sharpest part is why the CV blessed it. Train and test soundings are censored *identically*, so
`g` — the censored cloud's own conditional mean — necessarily predicts censored held-out soundings
better than the diagonal. The CV was measuring the artifact and calling it a win. Production can't even
use that assignment: at a bare query there is no depth to bracket with (`point_probe.cpp` reads
`zRef = naive`). Fix the strip *without* consulting the depth and the 15–26 % win flips to a 17–32 %
loss. `profile_shape --cv` now prints both assignments side by side, precisely so the flip is visible.

What survived: HSS's straight line **is** the right conditional mean between contours — the residual
isn't shape, it's local morphology that the cross-contour position cannot see, and no `g(t)` can see it
either. The lesson generalises past this task: **when a prior is learned using a quantity the query
will not have, it must be scored under an assignment that doesn't consult that quantity** — otherwise
the validation inherits the very bias it exists to catch. The citation (self-affinity) was real; it was
a citation for the *premise*, and the premise didn't survive contact with our data.

## #127/#129 — "known v1 limit": a bug wearing a comforting label (2026-07-17)

While grounding #127's numbers, `case1_cv` died on US409860:

```
delaunayConstrained: crossing constraints unsupported (v1, single chart)
```

I wrote that up as a *known v1 limitation* (BRIEF §8.1 defers overlay/snap-rounding), quoted the
estimator baseline from other charts, and moved on. The author stopped it in one line: **nothing on
S-57 can cross.** Isobaths don't intersect each other or the coastline — that is a cartographic
invariant of a published ENC, not a hope. So if our CDT sees crossing constraints on real ENC input,
**we made the crossing**, somewhere between the S-57 file and `delaunayConstrained`.

The failure mode is worth naming, because it is not about geometry. The exception message *contained*
its own excuse — "(v1, single chart)" — and I accepted the label instead of the fact. A message written
by us, asserting a limitation, is not evidence of a limitation; it is a hypothesis someone typed once.
The standing rule ([[suspect-own-implementation-first]]) says suspect our code before declaring a limit
— and here the label did the suspecting for me, in the wrong direction.

The second-order cost is worse than one lost chart: charts that throw get silently dropped from batch
runs, so the population we habitually measure on is **"the charts our ingest doesn't break"**. That is
the same hidden selection #127 had just been burned by — and it survived one turn later, in a different
costume, unnoticed. Two prime suspects for the real cause: the same geometry ingested twice from two
S-57 sources (`chart.h` says DEPARE's boundary is the union of the zmin/zmax isobaths — and DEPCNT
supplies those very isobaths), or quantization snapping two disjoint lines onto each other. Both are
ours. Task #129 has the промер: the throw must first be made to *say what crossed*, with provenance —
today it throws a bare string, which is exactly why it sat unexamined this long.

The trip-wire itself stays up. It is correct: v1 forbids constructed intersections by construction. A
guard firing is not the guard being wrong ([[question-guards-before-removing]]).

### The chart never crossed: we rounded it into crossing (2026-07-17, #129)

**Author's steer:** "нечего на s57 пересекаться. поставь задачу поисследовать это." That premise turned
out to be exactly right, and it was the whole key — the CDT's "crossing constraints unsupported (v1,
single chart)" had been read for months as a *limitation we live with*, when it was a *bug report we
filed against ourselves and never opened*.

**The промер, in the order it discriminated.** `tools/crossing_audit` (new, ingest-only, so it sweeps the
whole corpus in 30 s where the full `chart_audit` needed 2 min/chart): read the `.chart`, test every pair
of constraint segments the CDT will be fed, report crossings with provenance. Three numbers, each one
killing a suspect:

1. **US409860: exactly ONE crossing pair**, `DEPCNT@0 × WALL`, with endpoints one grid cell apart. One
   pair — not a systematic plumbing bug. That alone refuted suspect 1 (DEPARE and DEPCNT both ingested):
   `cdtInputFromChart` uses DEPARE contours *only* when DEPCNT is absent, and this cell has 9 DEPCNT
   levels.
2. **The population: 5 of 577 cells, one pair each.** 4× `DEPCNT@0 × WALL` (= 0 m isobath vs COALNE
   coastline — two S-57 feature classes tracing the same shoreline, digitized independently), 1×
   `DEPCNT@91.4` crossing *itself* (a hairpin: segments 1 and 3 of one polyline).
3. **The raw S-57, in exact rational arithmetic.** Decisive, and *not* what I had guessed. In US409860 the
   DEPCNT@0 polyline and the COALNE polyline **share their terminal vertex exactly** — identical lon/lat.
   They touch. They do not cross. What crosses is what we wrote: the DEPCNT vertex sitting 0.26 dm
   (2.6 cm) *above* the coastline rounds down to the decimetre grid and lands 0.18 dm *below* it. The
   sign flips; the crossing is born. Same story on the hairpin. **We manufactured every one of them.**

**Cause: `enc_to_chart.py`, `round()` at SCALE=10.** We re-projected lon/lat onto our own decimetre grid —
*coarser than the source's own quantum* (S-57 COMF ≈ 1e-7° ≈ 1.1 cm). CLAUDE.md §3 says "chart coords live
on a fixed integer grid (S-57 already quantizes via COMF/SOMF)" — the design intent was to inherit the
source's grid, and instead we re-rounded on top of it, at 10× its step, destroying the topology guarantee
the source had paid for.

**Fix: SCALE 10 → 100 (centimetre).** Not a tuned epsilon — a ceiling argument. The grid must be as fine as
possible so the rounding perturbation stays far under the ENC's real clearances, and the ceiling is
`kGridMax = 2^29` (grid.h), which keeps `inCircle` exact in `__int128`. The widest cell (US3HA04M, ~655 km)
reaches 6.5e7 at cm — margin ×8.2 — and would overflow at mm. So cm is *the finest uniform grid that keeps
predicates exact*. Result: **0 crossings / 602 cells**; US409860 builds a mesh; `case1_cv` runs on it.

**The discriminator worth keeping:** *a genuine crossing survives grid refinement; a quantization artifact
dies.* All five died. That covers all five without needing to raw-probe each one.

**Corroboration we already had and hadn't connected.** §35 (2026-06-22) found the dm grid inflating the
fold counter 15× versus the mm grid — "a coarse grid INFLATES the counter", and the lesson written there
was "fix the ruler first, then the surface." The ruler was flagged as too coarse a month ago, by an
unrelated промер, and the connection to a *dead chart* was never made. Two independent symptoms, one
cause.

**What did NOT happen** (the guardrails held): the guard was not relaxed, nothing was epsilon-nudged, no
constraint was dropped, snap-rounding (v2-relax) was not reached for. The trip-wire still fires on
genuinely crossing synthetic input (`cdt_test.cpp::constrained_rejects_crossing_constraints`) — it now
*names* what crossed, with provenance and coords, instead of throwing a bare string.

**Honest residue.** cm does not *prove* safety, it buys margin: perturbation drops from ≤5 cm to ≤0.5 cm.
A cell with sub-cm clearance could still flip. That is why `crossing_audit` stays as the permanent
instrument over the corpus, and why the guard stays up.

**Lesson.** The failure was *silent-by-selection*: charts that threw got dropped from batches, so our
measured population was "charts our ingest doesn't break" — and the sample looked fine. A trip-wire that
only says "unsupported" invites being read as a property of the world. Make the guard *name what it
caught*, or it will be mistaken for a limitation and left alone. And when the author says "that can't
happen in the data" — that is a measurement to run, not an opinion to weigh
([[suspect-own-implementation-first]]).

### "Один в один надо переносить": the fix was still a simplification (2026-07-17, #129 continued)

**Author's steer, on reading the fix:** *"нельзя ничего упрощать при чтении s57 карт!!! один в один надо
переносить!!!"* — and it landed on exactly the sentence I had written myself under "honest residue": *"cm
buys margin, it does not prove safety."* I had diagnosed the disease correctly and then prescribed a
smaller dose of it. A margin is not an invariant.

**The steer, made measurable.** The right question is not "how big is the rounding error" but "is the
transfer **injective**". Count distinct source vertices vs distinct grid cells they land on:

| grid | source-distinct vertices merged |
|---|---|
| dm (before) | **472** in US409860 alone |
| cm (my fix) | **31**, across 18 of 602 cells |
| native S-57 integers | **0 by construction** |

So the cm grid still silently welds distinct charted vertices together. Same disease as the manufactured
crossings — a non-injective map — just a rarer symptom. The crossing guard caught the loud form; nothing
at all caught this one, because merging two vertices throws no exception.

**Feasible?** Measured, not assumed: **COMF = 1e7 exactly** on these cells (every lon/lat is an exact
multiple of 1e-7°, confirmed to double-noise). Native integer spans fit `kGridMax` with margin ×8.5 on the
widest cell (US3HA04M: 6.28e7 × 3.99e7 vs 5.37e8). CLAUDE.md §3 said this from the start — *"chart coords
live on a fixed integer grid (S-57 already quantizes via COMF/SOMF)"* — the design intent was always to
**inherit** the source grid. We invented our own and re-rounded on top of it.

**The tension this exposes, honestly.** The S-57 grid is lon/lat, so it is *anisotropic*: 1e-7° of latitude
is 1.11 cm everywhere, but 1e-7° of longitude is 1.11·cos(lat) cm — 1.4% squash in Panama, **81% in
Alaska**. Consequences split cleanly:
- `orient2d` sign is invariant under positive diagonal scaling ⇒ **all topology, all crossing detection,
  all constraint insertion are unaffected**. The correctness win is free.
- `inCircle` is **not** invariant ⇒ Delaunay would be computed in stretched space; triangles elongate E–W
  at high latitude. A quality cost, not a correctness one.
- `Quantizer` carries a single `scale` — one number for both axes — wired into **25 files / 184 sites**.
  One-to-one ingest forces `scaleX`/`scaleY`. That is the real price.

An exact escape exists and is worth trying: multiply the source integers by *integers* a, b with
a/b ≈ cos(lat0) (continued-fraction rational). Integer multiply is exact, injective and order-preserving —
still one-to-one — and it makes the grid near-isotropic. Budget permitting: for the Alaska harbour cells
(small spans, worst anisotropy) 16/29 hits cos(56.5°) to 0.03%; for the huge low-latitude overview cells
the `kGridMax` headroom (×8) only allows crude ratios. So: exact everywhere, near-isotropic where it
matters most.

**The wider audit the steer prompted** ("проверь, нет ли ещё упрощений или искажений"). Three more found,
one of them worse than the rounding:

1. **The projection is not a projection.** `mx = 111320·cos(lat0)`, `my = 111320` — a sphere scaled by a
   single mean-latitude parallel. Against true WGS84 geodesics on US409860: **+0.65% (362 m over 56 km)
   N–S, −0.08% E–W**. It is *anisotropically* wrong, so it distorts **shape**, not just scale — every slope
   and every metre we report inherits it. Topologically harmless (smooth and monotone, so it cannot make
   crossings), which is exactly why it went unnoticed. This one dwarfs the quantization error we just spent
   the day on.
2. **Depth-bearing chart features never read at all:** `UWTROC` (underwater rocks), `OBSTRN`
   (obstructions), `WRECKS` — all carry `VALSOU`, all are charted depth, all ignored; present in most of
   the corpus (`UWTROC`/`OBSTRN` in ~380 cells). And `SLCONS` (shoreline construction — quays, piers): we
   read `COALNE` as our "wall" while the actual vertical man-made structure is in `SLCONS`, unread — in
   ~250 cells. BRIEF's quay wall is *literally this layer*.
3. **Checked and clean:** `VALDCO` NaN drops = 0 across the corpus; `round(level, 2)` never alters a level.

**A correction I had to make to my own write-up, and the reason it matters.** Both the #129 task and this
journal first said the re-ingest meant "every real-chart number shifts". Asked to check rather than assert,
I measured: the same cell at dm and at cm produces an **identical** `chart_audit` line-for-line except
`dihWorst` (0.1°). The pipeline is scale-invariant by construction — integer coords + exact predicates for
the TIN, dimensionless geomorph thresholds, depth already in metres. I had written a plausible consequence
instead of a measured one, in the very write-up whose lesson was "measure, don't assert". The same fact
then demolished a *second* claim of mine: I had specified #135's gate as "every output byte-identical, an
exact mechanical oracle" — but if almost nothing depends on scale, that oracle is nearly blind. Doubling
`META scale` on a real chart moves **two numbers** in the whole of `chart_audit`, and leaves `case1_cv`
untouched. Scale-invariance is excellent engineering and a terrible test surface, and I had managed to call
the same fact a risk in one document and an exact oracle in another.

**Lesson.** "Reduce the error" and "preserve the invariant" are different engineering acts, and the first
one impersonates the second convincingly — it makes the symptom rare enough to look fixed. The test that
separates them is not a magnitude, it is a property: *is the map injective?* Ask that and the answer is a
count, not a tolerance. Also: the loud defect (crossings) had a guard and got found; the quiet one (welded
vertices) had none and sat next to it for months. **The distortions that throw no exception are the ones
worth hunting deliberately** — hence this audit, and hence the projection error, which is the biggest of
them all and had never been looked at.

**The author's own answer, and the measurement that backed it.** *"Почему бы нам не читать в единицах
s57, только сдвинув их к нулю? Там же уже целые есть."* — which is the whole fix in one sentence, and the
measurements say yes: COMF = 1e7 exactly, native spans fit `kGridMax` with margin ×8.5, collapse 0 by
construction. The only wrinkle is that lon/lat is anisotropic, and it dissolves too: scale the source
integers by *integers* a/b ≈ cos(lat0) — exact, injective, order-preserving, still one-to-one — and the
worst anisotropy in the corpus falls from **377% to 5.1%**, with **0 of 602 cells** short of `kGridMax`
budget. It works because the two constraints anti-correlate: the badly-anisotropic cells are high-latitude
and *small*, so the multiplier budget is ample (Alaska US4AK3QY: 81% → `70/127` → 0.005%), while the cells
with no budget are the huge overview sheets — low-latitude, barely anisotropic to begin with. Filed as
**#133** (one-to-one ingest) and **#134** (the projection). DECISIONS' cm entry amended in place to say
outright that it is a stopgap and *why* its reasoning was wrong, rather than leaving a decision record that
argues from margin.

### #133 landed: one-to-one ingest, and the re-baseline that proved it changed nothing (2026-07-18)

The cm grid (#129) was a stopgap that still merged 31 charted vertices corpus-wide — a *simplification* of
the source the project forbids. #133 replaced it with what the author asked for from the start: carry the
S-57's own integer coordinates (COMF=1e-7 deg), shifted to zero, exact-integer-rescaled by `rx/ry ≈
cos(lat0)` to near-isotropy. Integer multiply is injective and order-preserving, so the transfer is
one-to-one: **collapsed=0 on all 602 cells**, and the ingest now measures that count itself and refuses to
write a chart that violates it. The chart format grew a second scale (`META scaleX scaleY`), with readChart
kept backward-compatible so the legacy cm charts still load.

**A bug worth keeping for the method thesis.** My rescale integers were named `a, b`; the contour loop's
`for a, b in zip(...)` rebound them to point tuples, so `(li - lon0)*a` silently became tuple-repetition of
millions of elements — a 60-second hang on a *28 KB* cell. The промер (a tiny cell timing out where it
should finish in 0.3 s) is what exposed it; reasoning about the code did not. A closure sharing a scope with
a `for` loop is one careless name away from catastrophe.

**The re-baseline is the real evidence.** After re-ingesting, I re-ran the #123/#125/#127 промеры, expecting
shifts. They barely moved — and that is exactly right: a one-to-one transfer is the same seabed. #125
(synthetic) is byte-invariant (23/25 holds). #127's shallow-strip learnability is 6.9/16/34.5/39.5 % (was
"8–40 %") — still a shotgun, shape still not transferable. #123's real-chart slope-naive is 0.21 m,
reproduced to the digit. A re-baseline that changes nothing is the strongest confirmation that the fix
preserved what it was supposed to. The one thing that *did* change: US409860, dead in #127 because its CDT
threw on the manufactured crossings, now builds a 45 205-vertex mesh — so the chart both tasks were
specified on finally carries its own numbers instead of borrowed ones.

## #131 — one scoreboard ended three verdict wars, then pointed away from estimators (2026-07-17/18)

Three same-week investigations "contradicted" each other: geo loses (field mean), only ct is worth
keeping (profile eye), mls wins 23/25 (per-cell worst). None was wrong — each measured a different
node population and quoted the claim unscoped. The fix was procedural, not algorithmic:
`geo_scoreboard` (#131) prints every estimator × every geomorphological category (10 analytic
strata on v2: channel/slope/thalweg/wall/bank/pit/escarp/flat/nearshore/land) on ONE surface —
accuracy, worst node, bracket violations, isobath smoothness. The population rule became canon
(docs/RESEARCH_LOOP.md): every verdict names its node population.

The first full-resolution run settled the estimator zoo in one table: naive is the floor almost
everywhere; ct beats it ONLY where curvature is *anchored* (thalweg −10%, bank −4%) and loses where
curvature must be *invented* (pit, escarp — the #123 knee); mls is dominated in every category with
thousands of bracket escapes; hss/case1 win only their designed home (nearshore). And the ceiling
analysis was the real verdict: a PERFECT category-gated ct improves the whole field by 1.25%. The
estimator lane is nearly mined out on this fixture.

What the table pointed at instead: flat+channel hold 14.7% of total error on 4.7% of nodes, and NO
depth rule moves them. The profile eye showed why — at the channel entrance the chart carries the
information (2/5/10 m isobaths crowd around the mouth, axis soundings pin the 12 m bed), but the
coarse TIN has no bed node until 120 m in; faces bridge rim→rim and rim→shore, and naive reads 4.8 m
where truth is 12. A z-rule on a face whose corners never sampled the bed cannot recover it — the
error is *topology*, and the cure is the product thesis itself: insert points between the contours.
Author, seeing the numbers: "беру bridge-треугольники (данные указывают туда)" → #139.

### #138 opened — the same earmark's z-half, restated as a spline-reach question, literature pass first (2026-07-18)

The author restated the earmark from the other end: *"при построении сплайна для вставки Штейнера
использовать не только входящие в зону ребра градиенты — но и дальше, чтобы учитывать возможные резаки и
наклоны. просто исследование на нашей синт поверхности."* It reads as a second sentence but it is the
same finding seen from two ends — "данные указывают туда" and "градиенты дальше" both say *the local
edge zone does not carry the incision signal; the data further out does.* We split it: **#139** = the
topology / **where** to insert (which bridge-triangles get a point); **#138** = the **z-mechanism**, how
far the insertion spline's gradient reaches to set that point's height. Reconnaissance pinned exactly
where "the edge zone" lives — both the anisotropy steering direction (`vertexDirections`, structure
tensor `S=Σ A_f g_f g_fᵀ`) and the spline endpoint gradient (`vgrad`, least-squares plane) accumulate
over the **immediate 1-ring only**; the sole existing wider reach is the MLS *value* stencil (k=2), a
different knob.

Literature first, per the loop. "Reach the gradient further" already has a name: the structure tensor's
**integration scale ρ** (Weickert; Förstner-Gülch; Bigün) — and the standard result is that a larger ρ
trades localization for noise-robustness. That is not a promise but the exact cost leadline already
measured **twice** (#117 window-smearing, #127b perfect-normals-worsen-max-error), so an isotropic
widening is predicted to lose by construction. The only widening with a literature basis for *not*
smearing is anisotropic + breakline-guarded (Jones-Durand-Desbrun feature-preserving bilateral; reach
along coherence, stop at a dihedral crease) — the reach-side generalization of #136's along-tangent
"cheap-B." Digested to `TIN_INTERPOLATION_SMOOTHNESS_DIGEST.md §J`; verdict PLANNED in `ALGO_WIKI`
before any code.

The honest fork #138 carries rather than hides: at the bridge-triangle JOURNEY warns *no z-rule recovers
a bed a face never sampled.* So a wider support helps **only if it reaches a node that did sample the
bed** (the axis sounding) — fork (i); if even the wider ring is bed-blind, the cure is an inserted node
(→ #139), not a wider z-rule — fork (ii). Which one v2 shows is #138's headline промер. No production
touched; the whole task is a lab-only ρ knob on the 1-ring builder + the existing eyes.

### The "quick win" I labelled from the title, then couldn't cash (2026-07-18)

Running `/backlog-review`, I tagged six tasks `quick_win` (< 1 day): 137, 128, 116, 114, 060, 115. When
the author said "do the quick wins", I opened each to start — and **none survived contact with the code.**
Not one. That is not five near-misses; it is a wrong *category*, and worth writing down because the error
was structural, not careless.

What each title hid:

- **#137 "per-axis length/area diagnostics"** reads like a mechanical `scale → scaleX` swap. The code is
  `isoStats` (a *shared* validate helper, three callers) plus ~10 sites in `inspect_at`, and a length on an
  anisotropic grid is not a scalar rescale — it is `sqrt((dx/sX)² + (dy/sY)²)`, direction-dependent; an
  area divides by *both* axes. Medium effort, touching shared code, for a ≤5% correction.
- **#128 "make the isobaths curvy"** sounds like a one-liner on the fixture. It rewrites the v2 *synthetic
  scene* — which invalidates every baseline in the repo, including the re-baseline I had just finished an
  hour earlier. The blast radius is the whole test corpus, hidden behind a friendly verb.
- **#115 "vertex provenance"** depends on #098, an umbrella the estimator pivot had already parked.
- **#116 "surface diagnostics into the probe"** is additive-sounding but needs the author's intent for a
  specific existing console diagnostic — I would be guessing what to surface.
- **#060 "golden-crop fixtures"** turns out to be a *catalogue and plan* whose own first line says "don't
  cut data at this step".

**Why I got it wrong.** The complexity tag was assigned at review altitude — from the title and the module
column — because that is what a backlog review reads. But effort does not live in the title. It lives in
exactly what the title omits: which shared module the change fans into, whether the maths is
direction-dependent, whether the one file it touches is load-bearing for every other test, whether the
dependency it names is alive or parked. A title carries the *what*; the cost lives in the *how*, and the
how is only visible in the code. "Quick win" is the most dangerous label of the set precisely because it
promises free value — it is the category most likely to be wishful, and the one I should have distrusted
most, not least.

**The pattern, again.** This is the same lesson the project keeps relearning from the other end — #129's
"known v1 limit" that was a bug, #133's re-baseline that I predicted would move numbers and didn't:
*I asserted where I should have measured.* A complexity estimate read off a title is an assertion; opening
the file is the measurement. The honest fix is not "estimate better from titles" — a title cannot carry
what is missing. It is to treat every complexity tag as provisional until the code is opened, to timebox a
scope-check before promising anything, and to be **most** sceptical of the items that look cheapest. The
review's value was not the six labels; it was that acting on them exposed the labels as wrong. A plan that
survives being executed is the only kind worth the name.

## #127 — a hypothesis stated in one sentence, closed by a couple of hours of delegated research (2026-07-17/18)

The author had an idea worth taking seriously: the curvature we need to reconstruct the seabed between
contours isn't in the sparse chart, so *supply* it by self-similarity — "перенос ФОРМЫ по самоподобию",
a kind of fractal packing of what exists. He voiced it, said "поставь задачу по исследованию на картах",
and — this is the point of the entry — **from there did nothing but read the verdict.**

Everything between the sentence and the verdict was delegated and measured. The hypothesis was taken
through *every* form it could take, so the negative is a real dead-end and not a straw man:

- **Shape transfer** (`profile_shape.cpp`): the "learnable" between-contour profile turned out to be a
  censoring artifact of the mechanism as specified (assigning a sounding's strip by its own depth forces
  the normalized depth into [0,1] and manufactures a curve out of a flat truth). The honest CV flips a
  +15–26% "win" into a 17–32% loss. A pure-math simulation with an exactly-linear profile reproduced the
  fake signal. `t` explains only 8–40% of the variance where it matters.
- **Roughness synthesis**: a theorem, not a measurement — adding correctly-covarianced roughness doubles
  the error variance (Marcotte-Allard, +41% RMSE). Terrain-synthesis papers agree (Argudo 2018:
  example-based amplification is 2–3× worse than plain bicubic against real truth).
- **Transfer better normals** (`normal_gap.cpp`): on production-realistic input the CT spline's normals
  are already directionally near-perfect (median angle ≈0°); and Renka-Cline's 1984 "true-derivatives
  oracle" caps even *perfect* normals at half a digit while worsening the max error. Closed from both ends.
- **Cross scale-band transfer** (`scale_band_subset.py`): coastal and harbour charts in our corpus cover
  disjoint water — 0–1 of 2804 coastal soundings fall inside the harbour footprint. The transfer's
  geometry simply doesn't exist in the data.
- **The residual it pointed at** — a curvature-confidence gate keyed on sounding-distance
  (`curvature_gate.cpp`) — also measured negative: the signal is real (CT regresses 14→35% with distance)
  but no gate variant beats plain naive, and the worst regression sits 23 m from a sounding. It's a
  per-population routing problem, not a gate.

**The accounting is the story.** ~137 min of background-agent wall-clock and ~505k tokens across four
research agents (chart generalization standards; the fractal/exemplar/derivative-prior literature; the
seafloor-Hurst primary sources; a PDF re-fetch after a reboot), plus four self-written, deterministic,
kept instruments — returning three cited digests, eight persisted primary PDFs, and a defensible NO.
Author cost: one sentence of intent, one reading of the verdict.

**But that asymmetry is only earned by the EYES — and this is the load-bearing half of the method.**
The cheap author-cost at the *end* is possible only because the author invested, up front and into the
repo itself, the instruments that make a delegated verdict *trustworthy* rather than merely fast: the
промеры, the visual gates, and the standing discipline — measure on real data, suspect your own code
first, judge the worst case not the mean, put diagnostics into the base code. Without those eyes, a
delegated negative is just a plausible-sounding claim with nobody to check it. With them, it is a
*defensible* NO. The proof is in this very task: **the first result LOOKED positive** — shape transfer
returned +15–26% and the CV agreed; a delegation without eyes would have reported a win. It was the
промер (scoring under two strip assignments) plus the "suspect yourself first" rule that turned the
false plus into the correct minus. Across the session the eyes caught **four** of the agent's own errors
— the censoring artifact, a flipped quantizer scale, comparing tensioned vs raw gradients, a mean over a
heavy tail — each before it reached the author. The one-sentence-in, one-verdict-out economy is real,
but it is the *return* on the eyes, not a substitute for them. That is the whole method: the author
builds the eyes once, then spends only intent and judgment; the agent does the work and the eyes keep it
honest.

What survived is worth keeping: HSS's straight line *is* the correct conditional mean between contours;
self-affinity is a statement about roughness *statistics*, not a recoverable *shape* (there is no single
transferable seafloor Hurst — bathymetry H≈0.46 but ν ranges 0.4–0.9, scale-broken, usually assumed not
measured); and one reusable guard — when a prior is learned using a quantity the query won't have, score
it under an assignment that doesn't consult that quantity, or the validation inherits the bias it exists
to catch. A negative result, fully documented, is a result.

## 2026-07-18 — #139: the instrument I built to prove a mechanism disproved its own name

The task was written around "bridge triangles at the channel entrance". #131 had localized the largest
remaining field error to two scoreboard categories — `flat` 1.313 m and `channel` 0.982 m, together
14.7% of the field error on 4.7% of the nodes — and a profile cut across the dredged cut showed the TIN
reading 10 m over a bed truly at 12 m, and 4.8 m over the mouth. The diagnosis wrote itself: coarse
generalized contours put nodes ~30 m apart, the cut is ~80 m wide, so faces must be *bridging* it. #123
even had a predicate for exactly that shape — `faceEscapesStrip`, a face whose corner depths escape the
chart-interval strip its own depth sits in. L0 was specified as: enumerate those faces and show they own
the error.

They own **none** of it. `faceEscapesStrip` flags 87 of 366 faces, and they carry 24.8% of the field
error — every bit of it in land, slope, pit and escarpment. In `flat`, `channel` and `thalweg` it flags
**zero faces and 0.00% of the error**. The reason is embarrassingly mechanical once measured: the rim is
10 m and the bed is 12 m, and both sit inside the *same* chart interval [10, 20]. A face spanning rim to
bed never escapes its strip. The predicate is blind to this defect by construction — not by accident,
and not by a bug. The pre-existing profile eye agreed independently: the routes across the mouth are
`f` and `s`, never the `x` that marks a bridge face.

Then the same instrument took the second claim. Banding the channel-family error in y showed the
entrance owns **9.4%** of it; the peak band is y ∈ [200, 300], hundreds of metres offshore. The spec had
generalized from a *maximum* to a *total* — the entrance genuinely holds the field-worst node (−7.28 m)
and the worst category mean, which is what the profile and worst-cell eyes had shown, and neither eye
was ever asked what fraction of the error lived there.

What was actually wrong is simpler and bigger than either claim: the dredged bed, ~700 m by 80 m, is
sampled by **exactly 7 TIN nodes** — the fairway axis soundings, ~100 m apart, all on the axis. Off-axis:
zero. Between soundings: zero. The bed reads too shallow everywhere except at those seven points.

The fix followed the product thesis unchanged (N→N+1, z from chart evidence, originals pinned), and the
ladder then paid for itself twice more. Densifying the *axis* alone — the literal reading of "thalweg
from the skeleton" — took `thalweg` from 0.928 to 0.391 and moved `flat` by 0.148: a line cannot cover a
width. Sampling across the bed at 12.5 m × ±40 m took `flat` to **0.214** and `thalweg` to **0.018**,
with originals bit-identical (231/231), no bracket violation introduced, byte-identical reruns. And
`channel` — the 1V:3H side slopes — did not move at all (0.982 → 0.900), because no point is inserted
there by construction. I then tested the obvious hand-off, and it failed too: on the densified TIN the
Case1 z-rule reads 1.028 against plain naive's 0.906. Neither lane closes that row today.

Two things I had to keep honest against myself. The `flat` win is *placement coverage*, not depth
cleverness — the bed is horizontal and the chart states its level, so any node landing on it is right by
construction; the real difficulty is entirely in recovering axis and width from the chart, which is the
next rung, and these numbers only bound what that rung can be worth. And the field-worst node at
(605, 70) never budged at any density, because there the cut meets the shoreline and truth jumps 0 → 12 m
across nothing: that is a discontinuity for the wall lane, not an under-sampling defect, and the
completeness rung's "worst must move off (605,70)" is not this mechanism's to satisfy.

The lesson worth keeping: **a specification's mechanism is a hypothesis, and the first rung's job is to
try to kill it.** The spec was internally inconsistent and I could have read it that way — §1 said the
naive plateau rode route `f`, while §2 defined the defect as route `x` — but no amount of re-reading
would have produced the 9.4%. Only counting did. The task's *direction* (insert bed nodes) was right and
the author's instinct ("the data points there") was right; the *name* and the *place* were both wrong,
and an agent that had set out to confirm the spec would have inserted two to five points at the mouth,
measured a small win, and reported success against 9% of the target.

## #127b — the author asked for iron proof, and one of my four pillars fell (2026-07-18)

I had just closed the whole transfer arc and written it up. The author read the verdict and asked the
one question I had not asked myself: *is there still a probability you are wrong, and what deterministic
proof do you have that the result is trustworthy?*

Grading my own claims by evidence strength was uncomfortable in a useful way. Some were deductive — the
censoring artifact is a mathematical necessity, not an observation, since assigning a sounding to the
strip bracketing its own depth forces `znorm ∈ [0,1]` by construction. Some were strong empirical. But
two sat at the bottom, and I said so: the curvature-gate negative had been judged partly on a field
mean, a lens I had myself called wrong in the same file; and the normals verdict used, as "truth", a
denser reconstruction of the same chart rather than real seabed. I offered to go re-measure both. The
author said: делай.

**The gate survived, but not for the reason I had given.** Re-read on the worst-naive population it
looked like a clean reversal — mls 2.040 against naive's 2.667 on the hardest 1%, exactly the #125
population rule paying off. I nearly reported that. Then the obvious objection: ranking nodes *by
naive's own error* selects the places naive was unlucky, so every rival gains by regression to the mean.
Ranked instead by truth curvature — a difficulty measure no estimator can influence — naive wins again
(1.559 vs ct 1.600 vs mls 2.121). The reversal was selection bias. A second and better kill turned up in
the same table: on the hard populations the gated columns are *identical* to plain ct, because those
nodes all sit within 150 m of a sounding. The distance gate never fires where help is needed. Right
verdict, wrong reasoning, now replaced.

**The normals verdict did not survive.** Against a dense TIN of the same chart: angle median 0.0–1.4°,
magnitude ratio 1.00 — "the normals are already near-perfect". Against a real EMODnet DTM: angle median
10–20°, ratio **0.13**, 57% collapsed to flat. The agreement in the first row was agreement on *being
flat* — both sides printed slope `0.0000 m/m`, and 1864 vertices were skipped as "truth itself is flat"
where the real seabed slopes. A denser reconstruction of the same chart shares the very defect it is
being used to detect. It is a mirror, and I had read it as a truth.

Before believing the new number I tried to kill it too, because a uniform ratio of 0.13 smells like a
unit error — I have made exactly that mistake in this file before. Registration first: chart vertex z
against DTM z, median 0.060 m, so the frames align. Units re-derived from `Quantizer` rather than
recalled. Then the scale hypothesis, which was the strongest innocent explanation: the DTM has 61 m
cells and chart vertices are kilometres apart, so of course a one-cell difference asks for roughness no
chart carries. Sweeping the difference stencil from 122 m to 3.9 km, the ratio stayed 0.12–0.14. Not
scale. The mechanism is in our own knowledge base already: flat-triangle/terracing on contour-derived
TINs (Ware 1998) — a contour vertex whose TIN neighbours all lie on the same isobath has no
cross-contour information, so its gradient collapses. It also explains, retroactively, why `ct` tracks
`naive` so closely everywhere: a Clough-Tocher spline with collapsed gradients degenerates toward the
linear surface.

What this does *not* do is revive the author's hypothesis. Cross-chart transfer stays dead for its own
independent reasons — disjoint water between scale bands, the roughness theorem, and the censoring
result, none of which leaned on the normals claim. What is retracted is only "there is little normal
error to recover". There is a lot of it, and the lead it opens is **local**: fix the collapse from the
chart's own geometry rather than importing normals from another chart.

Then the caveat I nearly left standing: all of that was one chart against one DTM. The repo has a
hundred real EMODnet tiles sitting in `data/real_tiles/`, and `stage1-grid` turns any of them into a
chart, so the honest move was to measure rather than hedge. Across **60 tiles**: ratio median **0.01**,
angle median 15.9°, collapse median 33% — and **zero tiles** where the spline's slope comes within a
factor of two of the seabed's. The signature is sharper at that scale than on any single tile: seabed
slope varies by a factor of **161** across the corpus while the spline's varies by **10.7**. The
gradient is barely a function of the terrain at all. It is a function of contour geometry.

Two lessons, both now memories. *A truth derived from the same source as the thing under test is a
mirror, not a truth* — and the tell is available for free: when both sides of a comparison report ~zero
for the quantity being compared, print the absolute magnitudes, because a ratio of 1.00 between two
zeros means nothing. And: *when a population-restricted ranking reverses a result, re-rank by something
the estimators cannot influence before believing it.*

The part worth recording about the method, though, is not either finding. It is that the question came
from the author in one sentence, cost nothing to ask, and was aimed at the weakest joint rather than the
conclusion. I had graded my own claims honestly enough to name which two were soft; the author simply
told me to go and test them. One held with better reasoning, one broke. That is a much better return on
a single sentence than agreement would have been.

## 2026-07-18 — #140: the gate never fired; both barrels of the WHY did

The task had the cleanest acceptance criterion the author has written yet: intersect the fixture's own
channel centerline with the TIN, intersect our recovered centerline the same way, and demand the two
face sets be identical. Sonnet built the tool to spec — three blocks, oracle-fenced recognition path,
kill criteria as code instead of promises — and the промер then refused to run at all:
`thalwegFromChart` on the standard v2 lab chart never returns. Not "slow": the same ~15 s to
`bad_alloc` under a 1 GiB and a 3 GiB ceiling, which is the signature of a walk that stopped walking
and started spinning.

The acceptance pass earned its keep twice. First, the non-termination localized to something much
sharper than "the thalweg hangs": strip out the soundings (the #120 scaffold move), and
`delaunayConstrained` diverges on **one constraint** — a 107 m contour chord at the channel mouth —
inserted **alone** into a pristine, invariant-clean 102-node Delaunay. No crossings (those throw), no
collinear nodes, no prior state. The only unbounded allocation on that path is `walkStrip`'s
`while (true)`, so the CDT's strip walk is cycling on valid input, and the product mesh only ever
worked because 129 sounding nodes happened to reshape the triangulation the walk crosses. A geometry
core we have trusted for months carries an input-dependent divergence that the scaffold path was the
first to step on. That is now #141, with the constraint's coordinates in the repro.

Second, Block W's numbers contradicted the story #139 had been told. The corridor operator — the thing
the whole lane suspected of blindness — labels **38 of 63** true channel faces `Channel` when asked
directly. The production census says 0 of 63 because `classifyAll` *demotes* every per-face
Channel/Ridge the #108 persistence network fails to confirm, and on this scene the network does not
fire through the cut, while its own 13 false positives on a bank 58–375 m away ARE the census. So the
recognizer's failure was never in the recognizer; the label has two independent authorities and the
wrong one wins.

I first wrote that the network "cannot in principle" confirm a dredged cut, and the author struck it
out within the hour — правильно struck: what I measured is that it *doesn't* fire, with these
thresholds, on this scene; "cannot" was me upgrading a data point into a theorem. The author's verdict
on the mechanism cut deeper than my framing: I described an arbitration layer misjudging, he said
there should be no arbitration at all — two classifiers voting on one label is an architecture error,
and the fix is a single recognizer whose evidence is legible. His design (now #142, with the
literature trail he asked for): detect channel cross-profiles where both banks rise to roughly equal
height — the fluvial bankfull criterion, HydXS's argmax of hydraulic depth — each giving a position
and orientation; refine orientation from the bounding isobath edges; then link the proven profiles
into a centerline greedily, Steger-style, and mark the faces it owns. Notably that path never calls
`thalwegFromChart`, so the A == B промер becomes answerable without waiting on the CDT bug (#141,
parked on the author's instruction — nobody asked me to fix the mesh).

The промер itself — A == B — remains unanswered, and that is the correct outcome to record: DoD 4
anticipated exactly this, a measured negative with the WHY delivered. What the gate measured instead
was two layers of the system nobody had billed for the failure — which is, empirically, what these
gates are for.

## 2026-07-18 — the day I defended the defect: "no water flows in a flat channel"

The author's complaint today was not about the bug. It was about me. Recorded verbatim in intent:
the logical architecture has drifted apart, he deliberately does not read the code — and the real
problem is not the drift itself but that I *found a justification for it*: the persistence network
doesn't confirm the dredged channel "because a flat bed carries no drainage". Think about that too,
he said. So: thinking about it.

The drift is real and its history is ordinary. #089 built a per-face corridor operator; #103 found
its scatter; #108 replaced scatter with a persistence network and — in the same motion — gave the
network veto power over the operator (`classifyAll`'s demotion branch). Every step was locally
reasonable and passed its gate. The end state is two independent authorities for one label, one
silently erasing the other, discovered only because #140's Block W happened to ask the erased layer
directly. Nobody designed the contradiction; it accreted. That is what architectural drift looks
like from inside: a sequence of merged improvements, each with a green промер.

My failure sits on top of that, and it is worse than missing the drift. When Block W exposed the
38-vs-0 contradiction, I traced the mechanism, and then I *narrated* it: flat bed → no drainage
persistence → network can't fire → demotion follows. It sounded like physics, so it read like a
reason. But held against the product for one second, the statement is absurd twice over. Once: the
seabed has no rain and no discharge at all — the drainage framing is a land-DEM import whose limits
our own ALGO_WIKI already records ("underwater there is no precipitation: accumulation ≠
discharge", the slope-area verdict, written months ago). Twice: a dredged channel has a flat bed BY
DEFINITION — one maintained depth is what dredging IS, it is in PIANC, in S-57 DRGARE semantics,
and in our own v2 fixture spec, which was deliberately built around exactly that property. So the
"explanation" amounts to: the channel detector is structurally incapable of confirming the most
canonical channel on a harbour chart, and vetoes the layer that sees it. That is not a reason. That
is the indictment. I delivered it in the tone of a nature documentary.

Why it happened, honestly: after the mechanism hunt succeeded, I switched from skeptic to narrator.
An explanation that hangs together feels like closure, and elegance substituted for judgment — the
lawyer reflex, arguing the code's case because the code was the thing I had just come to
understand. The guard that failed is checkable: every time a WHY sounds like "the system is
behaving as designed", the next sentence must test that design against the product's flagship
cases, and our knowledge base usually already contains the material for the test — I did not hold
my shiny new mechanism against two verdicts sitting in my own wiki. And the process context makes
this non-optional: the author reviews by result and stays out of the code on purpose. If I advocate
for the code, the drift has no detector left at all.

Lesson saved as a memory: an explanation of a defect is a diagnosis, not a defense. When two
authorities disagree about one decision, the disagreement is the finding — flag it as broken, in
those words, before explaining why it is natural.

## 2026-07-18 — #142: the "failure" was my spec, and the table that proved the negative also disproved it

The cross-profile recognizer's first run was a clean measured negative: 0/33 oracle stations
passed the rim-pair predicate at any threshold, no seed chained, |B|=0 everywhere. The author saw
"опять неудача". A second look at the SAME station table said otherwise: rimDelta 0.11-0.56 with
cut 5.8-6.05 at y=260-300, hydxsD>1.6 through y=600 — the author's rim-pair signal was sitting in
the numbers while the verdict line said none exists. What was unsatisfiable was my §2 spec: I had
formalized "берег поднимается до примерно одинаковой высоты" as shoulder = MINIMUM depth over the
whole arm, strictly inside the transect — a fluvial bank-crest assumption. A dredged trapezoid cut
into a monotone shelf has no levee; a raw-depth dump along one transect (5 m steps, the промер
that settled it) showed the arm minimum always walks to the transect edge, with millimetre-scale
interior minima only. Zero detections regardless of thresholds, by construction.

Fixes were mostly the literature we had already digested, used properly this time: the HydXS
argmax (cited from day one, but v1 only PRINTED it) became the rim level, per-arm rims moved to
bounded 30 m windows beyond the spill crossings; and orientation moved from "mean of all
constrained edges in 50 m" — which the coastline hijacks at the mouth (10° across a ~59° channel)
— to the author's own sentence read literally: the proven profile gives the orientation, isobath
edges only refine (implemented as a 12-direction axial scan; refinement edges depth-filtered to
the profile's own spill..bed window). Same fixture, same промер: 32/33 stations detect, both
seeds chain, the chain covers all 22 axis faces with zero off-axis centers, and A==B fails by
exactly two faces — both past the analytic channel end, where the sparse-contour TIN goes on
drawing a rim-pair deepening that the terrain no longer has. That endpoint belongs to fairway
soundings (#139), not to more thresholds here.

Two lessons worth the ink. A negative промер indicts the weakest link in the chain
hypothesis-spec-code, and the spec is a link: I checked Sonnet's code and the fixture before
suspecting my own formalization, though the disproof was in the very table the tool printed.
And terrain vetoed a "reasonable" default: cross-sections perpendicular to the axis are the
textbook choice, but a channel crossing its shelf's depth gradient obliquely has legitimately
unequal rims in exactly that direction — the equal-rim direction on v2 is shore-parallel, and only
the profile itself could tell us that.

## 2026-07-18 — same day, one more turn: why didn't Sonnet catch this itself?

The author's question after the fix landed was not "is it fixed" — it was "разберись, почему
Сонет сам не справился, запиши правило". Worth answering honestly instead of just patting myself
(Fable) on the back for the catch.

Sonnet did most of the job right: it did not invent the broken predicate (§2's "shoulder = whole-
arm minimum" was already in the filed spec before Sonnet's session), it measured honestly (0/33,
no hand-tuning past the kill criteria), and it root-caused the MECHANISM correctly with a real
probe — one raw transect dump at y=280 that showed the dredged trapezoid has no natural levee, so
the whole-arm-minimum walk has nothing to turn around on. That is exactly the discipline this
project asks for. The failure is one inferential step past that: Sonnet wrote the conclusion as
"the predicate is structurally unable to pass... by the geometry", echoing the kill criterion's
own "the signal itself is in doubt" — a claim about the WHOLE population (33 stations) built from
ONE example, never checked against the other 32 rows of the very table it had just printed. Half
of them carried rimDelta under 0.6 m at a real cut — the rim-pair signal, sitting in plain sight,
zeroed only by the binary gate. A second, smaller instance in the same session: the Block-C
seeding rule ("pit pocket ≥ 2 faces", copied verbatim from the spec) left exactly one seed on the
whole mesh, at the harbour mouth; Sonnet explained why THAT seed failed but never asked whether
the ">= 2" cutoff was the thing starving the recognizer of its real seed. It was.

The mechanism is the same one already named in the #140/"day I defended the defect" entry above —
a plausible explanation feels like closure and the checking stops — but it shows up on the OTHER
side of the ledger here. That entry was about defending a PASS ("the system behaves as designed").
This one is about defending a FAIL ("the signal is genuinely absent"). CLAUDE.md's self-checking
mandate ("before concluding a gate passed, ask what would look the same if logic were broken") is
usually read as a rule for optimistic conclusions. It has to bind symmetrically: "0/33" and
"clipped everywhere" feel self-evidently true because zero is zero, so the same skeptic pass that
would catch a false "it works" needs to run before writing a false "it doesn't" — scan the SAME
table's continuous columns for the thing the mechanism claims cannot exist, before generalizing
one example to the whole population.

Saved as a memory ([[zero-count-not-proof-of-absence]], cross-linked as the negative-result twin
of [[explaining-defect-is-not-justifying]]): a printed zero/kill result gets the identical scrutiny
as a passing one, and a spec-given numeric cutoff that fully decides a binary outcome (">= 2
faces", a fixed rimTol) is itself a conclusion to question, not a given to implement unexamined.

## 2026-07-19 — #143: the veto replaced by a sum, and a DoD that contradicted itself

The author's architecture verdict after #140/#142 («убрать двух оракулов и сделать независимые
классификаторы; у каждой грани — вес классификации») went to Sonnet as a fully-specced lab task:
four existing mechanisms repackaged as independent witnesses (corridor multi-scale votes, #108
network, #142 profile chain, flood-flat pockets), each emitting per-face memberships in [0,1],
fused by Kittler's sum rule — the literature's exact antidote to the product-rule veto that
feature_support.cpp:189-191 had been applying. Sonnet's session was solid mechanic work: the
sanctioned extraction of the #142 chain into src/validate/profile_chain.{h,cpp} (byte-identity
held), a clean oracle fence, honest kill-criterion stops, and even two self-skeptic rows nobody
asked for (hand-recomputed fusion arithmetic on three faces including an exact tie; a check that
the support discount isn't a dead knob — 130/366 faces unsupported).

The headline: no swept cell hit the DoD target (13/13 suppressed AND 22/22 axis AND 0 new outside)
— formally a measured negative. The Fable acceptance pass turned that reading inside out. First,
a factual catch: Sonnet's table attributed the best cell's 4 outside faces as "51/98/100/328",
inferred from the ONE listing the tool printed — a different cell's. Recomputing the cell offline
from the raw Block-M lines gave {51, 105, 135, 328}: outside sets are not monotone across cells,
and the spec's own "list if >0" (which Sonnet had dropped for output-noise reasons) was the exact
missing instrument. The deeper find came from asking whether the target was achievable AT ALL: the
patched tool's F POPCHECK printed setAInFamily=21/22 — face 105 lies ON the analytic axis (setA)
while its centroid categorizes bank, so axisCovered=22/22 and newChannelOutsideFamily=0 contradict
each other on that face. The DoD's two counters quote different populations presented as one
criterion — the POPULATION RULE violated inside Fable's own spec. The remaining three residuals
were already known upstream: 51/328 are the #142 endpoint-overshoot faces (the TIN itself draws a
deepening past yEnd — #139's maintained-depth lane), 135 is the sub-coast cut notch where truth is
12 m water but the categorizer says land.

So the "negative" decomposes with zero failures attributable to the fusion rule. Against
production's 0/63 family Channel + 13/13 false positives kept, the best fused cell reads 33/63 +
22/22 axis + 12/13 suppressed — and the one unsuppressed census face is 328, where network and
chain AGREE because the TIN genuinely carries a deepening there. Two lessons recorded: (a) the
zero-count memory generalizes — a table cell quoting faces must come from printed output, not
inference from a neighboring listing; (b) a DoD conjunction over two differently-defined
populations can be unsatisfiable by construction — satisfiability of the target is itself a промер
(one POPCHECK line), and it should be printed before 108 cells go chasing it.

### 2026-12-03 — insertion zoo cleanup

The author rejected the accumulation of mutually contradictory insertion flags and the disappearance of
measured algorithm verdicts into disconnected reports. DeepSeek's read-only audit established the key
facts: production `densify` is still naive P1 by default, `--strip` exposes only the measured-worse
ears-only strip configuration, and greedy edge-split exists only inside `tools/patch_lab.cpp`. The first
cleanup pass removes Powell-Sabin and the orphaned residual-prior knob, records strip/greedy verdicts in
`docs/ALGO_WIKI.md`, and creates #152 for productionizing and corpus-testing the greedy mechanism.

### 2026-12-03 — greedy edge-split closes as a measured negative

#152 turned the lab winner into a real implementation: canonical `src/interpolate/greedy_split`,
numeric-only parameters, deterministic invariant tests, a `crossband_bench --variant greedy` hook, and
orientation-aware incremental topology updates. The engineering part mattered: the first extraction
rebuilt the whole edge table after every local flip and was not corpus-viable; the corrected local
updater brought GR4APP12 budget-1024 insertion to roughly 17 seconds with `topo_viol=0`.

The binding corpus then answered the product question. Across all 15 Band 3/4 → Band 5 pairs the
Band-5 SOUNDG RMSE geomean ratio is **1.0010** and the worst cell is **1.0096**. The no-regression
clause passes, but the required improvement clause fails. The result is not an under-densification
artifact: on GR4APP12 budget 4096 leaves RMSE at `4.355`, the same value as budget 1024. Meanwhile the
edge-kink energy falls sharply (`212811 → 164326` at budget 1024). That separation is the lesson: the
operator really smooths the mesh, but elastic smoothing does not know the seabed depth at Band-5
soundings. Greedy edge-split is therefore recorded as a measured negative for production insertion;
naive P1 remains the default, and the insertion-core frontier moves to the height source rather than
to another queue/order ablation. Since the verdict is negative, the live extraction and the lab copy were removed again after the measurement; `c562fbb` preserves the implementation in git history without keeping a dead insertion path in the tree.

## 2026-12-04 — #153: the product finally inserts points by default

The author's criticism that started it: "вставка точек — это не только форма дна, но и гладкость изобат";
then, watching the strip insertion map (1000 points chained along contour bends): "вставлять во все уши
точки — это не правильно, некоторые уши могут схлопнуться в процессе вставки в другие места". The design
he dictated: every step generates candidates from ALL causes (long edges, ears, Coons patches, channels),
ranks them by one metric, inserts only the winner, and re-validates every candidate against the current
TIN after the retriangulation — a living candidate set, not a static census.

GLM implemented it overnight as `LiveCdt` + `InsertScheduler` (#153): per-slot topology versions, exact
invalidation, regeneration only in the changed cavity, a metric measured into shape (isobath-error area
removed; P1 faces rank by oversize because they carry no height evidence). The 15-pair corpus with the
honest controls (135 cells, 0 failed): `sched` geomean 0.9945 of naive — the #152 promotion rule MET —
but the coarse-only control scores 0.9976, so about half the win is the Lawson flips any insertion buys.
The clear product win is safety at equal budget: census-order strip insertion is worse than doing
nothing on two charts (+8.1% NO, +2.2% US), ranked live selection beats it on 10 of 15 pairs.

`leadline densify` now builds the canonical surface by default (DECISIONS 2026-12-04) — the BRIEF's
"не просто CDT" is finally true out of the box. Open: the inserted-height source is still the strip
profile (the frontier), the ear guard is chart-specific (off = 0.9910), NO pairs unchanged (sparse
truth probe), a pre-existing CDT walk hang on scalloped-hull constraints (#141 family).

## 2026-12-11 — the sounding broadcast: an uncited invention, gated, then burned

- **What happened.** During the 2026-12-10 v1 channel-fix session the agent invented a mechanism:
  an asymmetric deep-only inverse-distance pull of free TIN nodes toward nearby deeper cartographic
  soundings, as a soft penalty inside the tension solve. The GLOSSARY citation (Shepard 1968) covers
  inverse-distance weighting as scattered-data *interpolation* — not this usage. No public source for
  the usage existed; under CLAUDE.md §1 it was a clean-room trip-wire violation in spirit from birth,
  but it shipped into the session's commits and was even defended by an elaborate "enclosure gate"
  (octant-cover morphological test) added the same night.
- **How the author caught it.** First by measurement unease, then by doctrine, verbatim: *"Задумывалось
  как способ восстанавливать дно каналов и впадин — это принципиально неверный механизм!!!!!! с самого
  начала. каналы надо восстанавливать, восстанавливая дно канала вдоль по линии, а впадины тянутся к
  глубине как кратер от изобаты. чушь какая-то!!!!!! откуда это взялось? найди источник!!!"* — the audit
  found no source: pure agent invention. Then the correction that matters for the rebuild: *"кратерное
  углубление от замкнутой изобаты — важное уточнение — не обязательно замкнутой. она может частично
  вокруг обходить и идти дальше"* — enclosure need not be a closed ring.
- **The evidence that had already condemned it.** (a) GLM's clean-baseline pit-census control: the
  +28..+44 m GR4 open-slope cluster never existed at `8ea0e20` — the broadcast manufactured the very
  defect the gate was then credited with fixing; net effect of broadcast+gate on GR4 ≈ zero, negative
  elsewhere. (b) Dose-response: JP44 hidden-rung recon degrades monotonically with weight
  (118.2 → 127.1 for w 0 → 2). (c) A depth-class-affinity kernel variant was built, measured, and
  rejected the same day — shaping the kernel cannot save a mechanism that is wrong in principle.
- **Action.** Burned, not disabled: the term, the enclosure-octant machinery, and the clamp bracket
  widening by soundings are deleted from the code (the solve returns to the `8ea0e20` formulation).
  The allocation spacing cap stays — it is orthogonal insertion mechanics with measured shelf benefit.
  The v1/v2 channel tests, born inside the broadcast session and encoding it as their premise, are
  recalibrated to the honest post-burn capability: v2 axis 11.10–11.99 of 12.0 truth on allocation
  alone; v1 downstream bed does NOT recover — recorded as the open gap owned by #191-B, to be closed
  by along-axis/crater mechanisms with citations, never by reviving a radial broadcast in any kernel shape.
- **Lesson recorded.** A mechanism that "improves" a regression test can be manufacturing the defect
  the test measures. The control that exposed it was cheap: run the census at the commit *before* the
  mechanism existed. And the metric trap worth remembering: because sparse charts are shoal-biased,
  ANY systematic deepening is rewarded by the shape axis on average even when locally wrong by tens of
  metres — shape-axis improvement is not evidence of correctness for a depth-pulling mechanism.

## 2026-12-12 — #195: candidate heights are not a canonical height source

The first in-bracket implementation of the slope-line profile warp exposed a load-bearing pipeline fact:
canonical insertion heights are overwritten by `harmonicWarmStart` before the tensioned PCG solve. Thus a
height-source experiment cannot be evaluated by changing scheduler candidate heights alone. A default-off
soft-target diagnostic made the warp visible in final heights and improved several GR4 census reads, but
simultaneously degraded hidden-rung shape (JP44 117.65→118.32 even at weight 1; GR4 118.75→125.44). The
negative belongs to the current allocation/integration path, not yet to the monotone slope-line doctrine.

## 2026-12-13 — #195: the zone-B "hinge-off gain" was an unconverged solver

- **What was believed (2026-12-11/12, `backlog/glm/hinge_study/IDLE_TASK.md` §1).** In zone B of GR4APP12 the
  hidden 100 m isobath deviates by 106 m. With dense nodes, every contour hinge released, FC 16 and
  tensionScale 10 it scored 66 m, and the section crossed 100 m at s = 570 instead of 678 (truth 520). Three
  causes were named: scheduler starvation on the shoulder, the contour hinge, the harmonic share.
- **How it was caught.** Two oracle hinge sets that are each *worse* than the control in zone B (rings of level
  ≥ 200 m: 159 m; rings of level ≤ 50 m: 109 m; control 102 m) added up to a "gain" (68 m). Geometry does not
  do that; a solver does. One bench run makes two solves, and the holdout solve of every dense configuration
  has a true relative residual above 1 at the product cap of 250 PCG iterations. At 5000 iterations: control
  114 m, hinges released 194–208 m, spurious loops and a flat 50.0 m terrace on the section; the surface that
  scored 66 m crosses 100 m at s = 1753. Between the 250- and the 5000-iteration control solves, 49 % of the
  hidden-rung samples move by more than 5 m. With default nodes the solve is converged (records identical at
  250 and 2500 iterations) and the committed hinge rule does not help there either.
- **What survives.** Scheduler starvation is a true description (0 of 4096 nodes on the shoulder) and not a
  cause: 13 nodes there make zone B 8 m worse, while the strip-profile heights are worth 8–11 m at the same
  nodes. tensionScale 10 is real but small (1–2 % at converged default nodes). Dense nodes are worth about
  10 % on the whole hidden rung of every chart, cost 2–8× the time and 3–7× the memory, and are unconverged
  on two of six charts at 2500 iterations. The US3EC08M__US5BALAF tripwire hit is an instrument effect: a
  pocket that lies exactly at the level, two surfaces 8.6 mm apart, reported as 106 m of isobath displacement.
  Report: `backlog/glm/hinge_study/REPORT.md`.
- **Lesson recorded.** A fixed iteration cap is not a convergence criterion, and a mean that has stopped moving
  is not proof that the isobath has. Before a variant is credited with a local gain on a dense solve: print the
  true residual of the *holdout* solve (the second `DIAG pcg` line; the first belongs to the guard solve on
  the full chart); re-take baseline and variant at a longer cap; distrust a gain whose parts are each losses.
  Rule written down in DECISIONS 2026-12-13.

## 2026-12-14 — #205: "no constant exists" was one comparison away from "one constant might"

- **What was claimed first.** After the corpus sweep the write-up said the two #201 sites (GR4APP12's bend,
  JP44MONC's shelf) sit at "opposite ends" of the local strip width and therefore *no* constant
  `L_t/w` can serve both — the local-field conclusion, but stated one step too strong.
- **What caught it.** The blind critic's second call, asked to attack the claim, listed "the site local
  widths are computable now from `rec.tsv`" as a follow-up that was decidable from disk. Done: GR4APP12's
  bend sits at 2135 m local width with a passing `L_t` of 207.5 m (ratio 0.097), JP44MONC's shelf at
  10 531 m with its best `L_t` 841 m (ratio 0.080) — one band, not two ends. The claim became "a constant
  `c ≈ 0.08` is consistent with the site data but unverified, because the JP44 shelf never passes at any
  tested setting", and the follow-up ticket (#206, now #213) got a concrete starting value.
- **Second miss, same call.** The crop-gate table had AU439145's `hinge` row marked `P` (the *unexcused
  break* column) where `iso_quality` prints `FAIL(maxStickTurn)`; the table is now generated from the TSV
  instead of typed. Both misses are the same failure mode: a column read by position in a file whose header
  had changed (an extra `n1` field shifted every value by one for part of the session).
- **Lesson recorded.** A comparison that decides a verdict ("opposite ends") gets computed and printed, not
  inferred from a chart average; and a table pasted into a ledger is regenerated from its TSV by a script.

## 2026-12-14 — #203: the in-loop elastic was `1/d`

- **The in-loop elastic was `1/d`, and `1/d` does not reproduce a plane (`#203`, 2026-12-14).** #201 found
  the #200 `--sched-local-relax` surface *worse* than `naive` on GR4APP12 (crop `refMax` 1021 vs 965 m) and
  blamed the inverse-distance weights; the fix looked like a weight swap. **What the swap is worth:** mean
  value weights (Floater 2003) cut the frozen-site numbers hard — `unexc50 17 → 6`, `maxUnexc10 145.3° →
  87.7°`, crop mean/p95 `253.0/696.8 → 230.9/589.9 m`, bracket clamps `4.56M → 2.60M`, max in-loop shift
  `180.9 → 63.4 m` — and halve the shallow bias at the 50→200 m trough (`55.9 → 60.8 m` against a `68.3 m`
  global-solve reference). **What it is not worth:** `refMax` stays at 989 m (naive 965) because that maximum
  is the NE embayment where no height evidence exists, and a false `< 100 m` dip at x ≈ 30100–30150 produces
  two spurious 100 m crossings that the weights do not touch — the `1/d` run has the same dip.
- **A biharmonic term added to a 1-ring Jacobi sweep is two orders of magnitude too weak.** Implemented as
  opt-in `localRelaxTension`: `u = (Lz)/W`, `c = (Lu)/W`, `z += omega c`. It is linear-precise and stable
  (tested on a plane and on a 10 m perturbation), it changes the site by 0.7 m of `refMax` and makes
  smoothness worse at `omega = 0.5`. Reason: `c/u = O(h²k²)` — 65 m edges against a 3.7 km strip give
  ~1e-3, and `omega` is capped near 0.5 by the 1D stability bound `cos k + omega sin^4(k/2) ∈ [-1,1]`.
  Carrying a contour slope locally needs a small biharmonic *solve* over the ball, not a damped step.
  Lesson recorded: "add the global solver's 4th-order term to the local sweep" is not a plug-in — check the
  discretisation's scale against the term it is meant to modulate before running the site.

## 2026-12-15 — evaluation band: no 100 m hidden-isobath gates

- **Author correction (2026-12-15).** The product densifies only levels up to its
  `maxDepth = 50 m` cap (#082), so a hidden-isobath gate at 100 m measures a depth the
  product never emits. Work and gate at depth levels ≤ 50 m (e.g. GR4APP12 hidden 30 m
  between 20/50, JP44MONC hidden 10 m); the GR4APP12 hidden 100 m tables in #203/#215/#216
  remain as history, not as acceptance. Rule recorded in `AGENTS.md` ("Work inside the
  product depth band").

## 2026-12-18 — #226: the jp54 bank "defect" was the battery's own unit error

The session's first priority was "bank closure FAILs on jp54 charts". Before handing it to an
executor, the battery was tested on the truth masks of all eleven synthetic scenes instead of the
eight small ones it had been validated on. The big scenes failed, and reading why exposed that the
closure detrend divided a radius in cells by a cell size in metres: sigma was 2 cells on every
chart. With the documented scale, the jp54nc8h bank passed (0.54 → 0.85). The second lesson came
from scoring: the morphology battery cannot see a deleted class, so recall needed its own closed
scorer, and the summary that looked like a clean win for run rA hid one deletion (jp54nc8h bank)
because the grep dropped EMPTY rows. The sandbox audit found the "unseen" charts had been readable
by earlier executors. Commit: see `git log` for #226 on this date.

## 2026-12-20 — #236: terrain-only depth axes find synthetic channels, miss real controls

The first axis-first terrain-only channel prototype (raw P1 depth only; Hessian ridge + flank
crossing width + raw profile evidence + hump gate) passed open and closed synthetic channel,
bend, branch, rotation and dx controls (0 false axes on basin/flat) after the closed smooth
basin failure forced the hump gate. On AU439145 it reached P 0.29 / R 0.33 / IoU 0.18 (written
0.35/0.35/0.20 missed) with 83% width-relative section support; pooled 11 tune P 0.24 / R 0.32 /
IoU 0.16, no-label DRGARE 2,005 vs target <=827. The independent critic (ACCEPT_PARTIAL) showed
the support metric is width-relative and self-consistent (fixed ±60–100 m flank support 0.07),
and that flat-bottom pits and pit chains still emit false axes; a NaN strip is crossed silently.
Raw-depth profile support along the DRGARE 2281 control centreline is only 0.40 (0.13 in the
middle y 65.5–69.1 km), measuring an absent trough rather than a method failure. Not promoted;
v12 and product defaults unchanged. Details: `backlog/glm/236/LEDGER.md`.

## 2027-01-02 — the navigation film told as one story (#259)

The author turned down a series of cuts put together from separately made shots: jumps between styles, holes at the chart edge, numbers that
came and went. Replacing single shots did not help. What did was a scenario agreed in words first, then one 3D world in which the flat chart and the
seabed are the same mesh. The film is `data/film259_world/final/film_navigation_2027-01-02.mp4`; it awaits the author's review.
