# 113 — Flooding classifier: channels/banks/pits from merge-tree + persistence (replace per-face curvature voting)

- Stage: 4 (geomorphology)
- Module: `src/geomorph/` (new `merge_tree`, rework of `feature_support`/`feature_coherence` wiring)
- Complexity: high (core classifier rebuild; staged, each stage gated)
- Status: new (authored 2026-07-02 from measured evidence + literature survey)
- Related: #108 (Morse–Smale — target architecture; this task builds its substrate), #089 (label facade),
  #064 (bank overdetection), #103 (coherence stopgap this replaces), #083 (thalweg reconstruction — consumer,
  not competitor), #114 (why-overlay — diagnostics for this task's gate)

## Problem (measured 2026-07-02, `label_components_dump` with `--chart`)

The per-face classifier (`classifyCorridor` signed plan-curvature + `bankMembershipAt`, then
`coherentFeatureLabels` demotion for Channel/Ridge only) produces systematic label noise. Numbers across
four inputs (synthetic scene / `enc_us5ny1cm_sub` fixture / full `US5NY1CM` / `US4AK3DA`):

| metric | synth | fixture | NY1CM | AK3DA |
|---|---|---|---|---|
| faces | 3504 | 239 | 48570 | 7900 |
| raw-vs-coherent label mismatch | 8.4% | 10.0% | 9.5% | 8.2% |
| raw Channel/Ridge components demoted by coherence | 90% | 87.5% | 91.4% | 92.0% |
| Bank singleton components | 16/33 | 2/4 | 275/496 (55%) | 63/119 (53%) |
| Pit singleton components | 1/1 | — | 29/34 (85%) | — |
| sandwich faces, top pair | Flat←Slope 114 | Flat←Slope 9 | Flat←Slope 2475 (5.1%) | Flat←Slope 438 |

Diagnosis, per failure mode:
1. **1–2-face "channels"** — do NOT survive `coherentFeatureLabels` (verified 0 on all four inputs). The
   author saw them because `/view` used the raw `classifyFace` path (parity fixed 2026-07-02). But the raw
   signal itself is unstable: the coherence pass throws away ~9/10 of it — the clean output is a
   coherence-selected remainder, not evidence of a healthy detector.
2. **Two "banks" that are one ridge** — `feature_coherence.h` exempts Bank/Pit from any merging ("point
   features"), and the `bankMu >= 0.7` branch (`feature_label.cpp:100`) flips individual Ridge faces to Bank,
   chopping crests. NY1CM: 1772 Bank near-pairs among 496 components (bbox proxy) — massive fragmentation
   with nothing in the pipeline to heal it. Same story for pits.
3. **Misclassified faces sandwiched between bank and channel** — each face classifies independently; there
   is no spatial context. Bank←Slope 447, Channel←Slope 150 faces on NY1CM *after* coherence.
4. Per-face plan curvature is the wrong primitive for regional features — already stated by #108;
   `feature_coherence` (#103) treats the symptom downstream of the noise source.

## Method — formalized "flooding" (public sources; clean-room)

The author's intuition — *flood the seabed; a channel shows up as a closed, elongated, narrow region* — is
exactly the **merge tree of level-set components + topological persistence**, computed natively on the TIN:

- Sweep TIN vertices by depth (deep→shallow for deeps; shallow→deep for shallows), union-find over DCEL
  adjacency. Components of `{depth ≥ t}` are the flooded deeps at level `t`; their birth/merge events form
  the **merge tree**. Carr, Snoeyink, Axen, *Computing contour trees in all dimensions*, Comput. Geom. 24(2),
  2003 — defined on simplicial complexes, TIN-native, O(n log n) + union-find.
- **Noise = low persistence.** A deep that merges into a bigger deep almost immediately after appearing is
  noise; prune by persistence threshold. Edelsbrunner, Letscher, Zomorodian, *Topological Persistence and
  Simplification*, DCG 28, 2002. Stability of the diagram under perturbation: Cohen-Steiner, Edelsbrunner,
  Harer, DCG 37, 2007 — makes the threshold a principled knob, not epsilon-tuning.
- **Deeps run** (on depth) → persistent basins = channels/pits; **shallows run** (on negated depth) →
  persistent crests = banks/ridges. Two adjacent maxima whose saddle has persistence below threshold merge
  into ONE crest — this is the exact cure for failure mode 2 (and symmetrically for pits/mode "ямы").
- **Shape split stays ours:** feature extent = flooded region just before its merge (death) event; feed that
  component to the existing PCA elongation (`feature_coherence.cpp` eigensolve): elongated → Channel/Ridge,
  round → Pit/Bank. The PCA code is reused, only its input changes from raw same-label BFS components to
  persistence-filtered basins/crests.
- **Ties on the quantized integer grid** (many equal depths): consistent symbolic tie-break — Simulation of
  Simplicity (Edelsbrunner, Mücke, ACM ToG 9(1), 1990) or the tie rule documented in Carr–Snoeyink–Axen.
  Comparisons are integer-exact; fits the predicates ethos, no floats needed in the sweep.
- Graph-flooding pedigree (the "watershed by immersion" family, explicitly graph-generalizable):
  Vincent, Soille, IEEE TPAMI 13(6), 1991; hierarchical merging by saliency/dynamics: Najman, Schmitt, IEEE
  TPAMI 18(12), 1996. Domain-adjacent TIN precedents: Yu, van Kreveld, Snoeyink (drainage in TINs, SDH'97);
  Agarwal, Arge, Danner, Holland-Minkley (flooding triangulated terrain, SDH 2004); braided-channel networks
  via quasi-MS complex: Kleinhans et al., SoCG 2017; low-relief caveat: Ophelders et al., SoCG 2025.
- Prior implementation exists (TTK, BSD, arXiv:1805.09110) — cited as existence proof per clean-room policy;
  we implement from the papers.
- **Target architecture remains #108** (Morse–Smale separatrices for the channel/ridge *network* and thalweg
  polylines). The merge tree is a sub-structure of the MS hierarchy: Stage C below upgrades, nothing thrown away.

## Plan (each stage: gate image/viewer + invariant test, per house rule)

**A. `src/geomorph/merge_tree.{h,cpp}`** — vertex sweep + union-find over DCEL adjacency (respecting the
wall convention: `neighborFace` returns −1 across walls/hull → walls are domain boundaries, components never
leak across a quay). Output: per-extremum records (birth level, death level, persistence, member faces at
death). Unit tests on committed micro-fixtures: single pit; two pits + shallow saddle (merge below
threshold → one basin); elongated trench (survives, elongation > 2); plateau of equal depths (tie-break
deterministic). No geometry is created or moved — classification only.

**B. Rewire `classifyAll`** — labels from persistent basins/crests + PCA shape split; Slope/Flat fallback
unchanged; `corridor`/`bankMembership` retire from the label path (kept only if #083/#051 still consume
them — check, and record in DECISIONS either way). `feature_coherence` demotion pass retires (subsumed).
Facade (`feature_label.h`) unchanged for callers — Open/Closed holds, viewer/gallery emit untouched (they
already share one path since 2026-07-02). Gate: `/view` on all four inputs above, author flies to the three
recorded worst-offender bboxes per input (in the run report) and to the "bank + channel + garbage between"
scene from the complaint.

**C. (separate task, #108)** — MS separatrices on top of the same sweep machinery: saddle→pit arcs as
thalweg polylines for #083 anchoring.

## DoD — machine-anchored (a tool shows the number; prose relabeling doesn't close this)

On ALL FOUR inputs (synthetic, fixture, US5NY1CM, US4AK3DA), `label_components_dump` (extended with a true
≤2-face-hop near-pair counter — part of this task; the 2026-07-02 bbox proxy is not the metric) prints:
- linear features (Channel/Ridge) with `faces < minFaces` or `elong < minElongation`: **0**;
- same-label near-pairs within ≤2 hops for Bank and for Pit: **0** (merged by persistence or demoted —
  each surviving pair must be impossible to merge, i.e. saddle persistence ≥ threshold, and the tool prints
  that persistence);
- every surviving feature lists its persistence; minimum printed persistence ≥ threshold (no sub-threshold
  survivors, no "noise — left as is" fence);
- raw-vs-coherent mismatch metric: retired or **0** (single classification surface by construction).
Plus: sandwich counts for Bank←X / Channel←X reported before/after (expected to drop sharply; Flat↔Slope
background dithering is explicitly OUT of scope — see Open questions);
- determinism: byte-identical rerun (n=2) on synthetic + one real chart;
- monotonicity invariant test: raising the persistence threshold never increases feature count;
- consistency/bracket invariants untouched (classifier moves no geometry); full ctest green (baseline 299);
- DECISIONS.md entry with the citations above; `docs/GEOMORPHOLOGY_METHODS.md` gains the merge-tree/
  persistence section (today it documents only the per-face curvature primitive this task retires);
- author's visual gate: zero visible inadequacies at the worst-case spots (not average improvement).

## Open questions for the author

1. **Persistence threshold unit** — proposal: 0.5 × local contour interval (DEPARE band), so the knob is in
   chart units and scales with chart detail. OK?
2. **Point features** — a small round deep with HIGH persistence stays a legitimate Pit (S-57 point-feature
   semantics), it is only sub-threshold ones that die. Confirm.
3. **Flat↔Slope dithering** (5.1% of NY1CM faces) — background classes, don't reach z_geomorph; separate
   small task (hysteresis band on `isFlatFace`) or leave? Not folded here to keep this task one-responsibility.
4. Wall/coastline boundary handling gets its own DECISIONS note (domain boundary in the sweep) — flagging
   now, per the boundary-effects pitfall in the survey.
