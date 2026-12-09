# 113 — Flooding classifier: channels/banks/pits from merge-tree + persistence (replace per-face curvature voting)

- Stage: 4 (geomorphology)
- Module: `src/geomorph/` (new `merge_tree`, rework of `feature_support`/`feature_coherence` wiring)
- Complexity: high (core classifier rebuild; staged, each stage gated)
- Status: completed (measured negative; backlog hygiene close 2026-12-09)
- Start Date: 2026-07-02
- Decisions (author, 2026-07-02): persistence threshold unit = **0.5 × local contour interval** (OQ1);
  high-persistence round deep stays a legitimate Pit, only sub-threshold die (OQ2 confirmed);
  walls/coastline = domain boundary in the sweep, DECISIONS note (OQ4 confirmed); Flat↔Slope dithering
  out of scope (OQ3).
- Authored 2026-07-02 from measured evidence + literature survey.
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

## Named acceptance case — the pit-becomes-channel failure (observed in /view, 2026-07-02)

Concrete worst-case caught in the viewer on the synthetic scene: a closed elliptical isobath (a pit basin)
renders almost entirely as Channel, with only its single deepest face as Pit. `label_components_dump`
(synthetic) shows it exactly — one Pit face at the bottom, a Channel ring on the walls:

```
16 Pit      1 face  round(1.07)  [250,303]×[250,300]   <- the basin floor
17 Channel  20 f    elong 1.00   [250,304]×[270,324]   <- wall faces, same basin
13 Channel  22 f                 [203,250]×[225,300]
14 Channel  14 f                 [250,303]×[227,270]
```

`inspect_at --at-world` explains WHY (the per-face corridor closure probe is the culprit, not a threshold):
- floor (277,275): `Pit  closedPairs=4/4 aniso=0.30 drops[+0.42 +0.42 +0.42 +1.37 +1.10 +0.74 +1.20 +0.42]`
  — enclosed in every direction, so it passes the all-pairs-closed test.
- wall (277,300): `Channel  closedPairs=2/4 aniso=-1.29 drops[+0.31 +0.31 +0.31 +0.38 +0.22 -0.49 -0.17 +0.31]`
  — two directions drain toward the floor (negative drops), so the local test reads "not closed" → Channel.

Root cause: closure is judged per-face by an 8-ray local probe, so ONLY the exact local minimum sees
"closed in all directions". Every wall face of a genuine closed basin drains toward the minimum and reads
as non-closed → Channel. This is unfixable by tuning `roundness`/`minPairsClosed` (loosen it and channels
falsely close into pits). The flooding/merge-tree method solves it by construction: the closed isobath IS
the sublevel-set boundary; flood from the floor and the whole basin (floor + walls up to the enclosing
saddle) is one component → one round Pit; membership is by connectivity to the basin, not a local ray test.

**Acceptance test (add to the DoD):** on the synthetic scene, the pit basin at bbox ≈ [250,304]×[227,324]
must classify as exactly ONE Pit component covering the whole closed isobath — not 1 Pit face + a Channel
ring. `label_components_dump` prints 0 Channel faces inside any closed depression contour; `inspect_at` on
a wall face of that basin returns Pit, not Channel.

### Companion diagnostic defect (fold a note into #114, not this task)
Viewer colors `Pit = #2e6bff` and `Channel = #1f78ff` are two near-identical blues — even a correctly
labelled Pit is visually indistinguishable from Channel, which actively hid this bug at the gate. Give Pit a
distinct hue (e.g. magenta/cyan) in `src/export/classifier_scene.cpp`. Trivial; tracked under #114.

## Observability requirement (2026-07-02)
Every stage of this task must be verifiable by AGENT tools, not only the author's viewer: stage gates
include `label_components_dump` numbers, `inspect_at` probes/sections and a top-down `render_probe.py`
image alongside the /view eyeball. For the (later) insertion stage, the step observability contract in
#103 applies (counters + snapshot diff + before/after sections + phase PNG); #115 provenance is its
prerequisite.

## Progress — Stage A DONE (2026-07-02): merge-tree substrate

**Built.** `src/geomorph/merge_tree.{h,cpp}` — `floodMergeTree(faceValue, dcel, polarity)` returns one
`FloodFeature{seedFace, birth, death, persistence, root, faces}` per merge-tree branch (extremum). Union-find
flood over the face graph in descending process value; on a merge saddle the younger branch (smaller birth
process value) dies with its territory frozen, the older survives; the surviving root's death = its
least-extreme reach. `+tests/merge_tree_test.cpp` (6 cases): single pit, two pits merge at saddle, wall
severs basins, elongated trench single basin, plateau determinism, single crest (Shallow). Full ctest green
(305, was 299).

**Design decision — surfaced to and APPROVED by the author 2026-07-02 (record in DECISIONS.md at Stage B).**
Two deviations from the task's prose, both explicitly consented (not silently absorbed — cf. #111):
1. **Sweep atom is the face**, not the vertex the prose said (scalar = mean of the face's 3 vertex depths).
   Reason: walls sever *face* adjacency (`neighborFace` → −1), so a face-graph flood never crosses a quay for
   free; a vertex flood would leak through the shared wall-endpoint vertices (each wall-endpoint vertex has
   non-wall edges into both sides), needing extra vertex-splitting machinery. Face-native also matches the
   per-face labels + PCA centroids and takes a per-face scalar (not a `TinField`) → unit-testable on a tiny
   hand-built graph and reusable by #108. Method is watershed-by-immersion on the region graph (Vincent–Soille
   1991, cited in-task as graph-generalizable) + persistence pruning (Najman–Schmitt 1996); Carr–Snoeyink–Axen
   2003 stays the merge-tree definition — no uncited method introduced.
2. **Comparisons are float + symbolic index tie-break, NOT the literal "integer-exact" the prose asked.**
   `tin.depth` is `double`, the mean is fractional; equal values tie-break by face index (Edelsbrunner–Mücke)
   → determinism is guaranteed and verified (byte-identical rerun on 48k faces), but the compare itself is
   float. This does not touch the exact-predicate constraint (that binds orient2d/incircle geometry, not a
   scalar sweep). Author chose float+tie-break over quantizing the scalar to integers.

**Real-data smoke (throwaway build-smoke; keepable pipeline metrics land in `label_components_dump` at
Stage B).** `floodMergeTree` on all four inputs, both polarities:

| input | faces | Deep feats | roots==faceComponents | partition Σ==n / dup | det | root persist. | maxNonRoot (Deep) |
|---|---|---|---|---|---|---|---|
| synthetic | 3504 | 124 | 1==1 | OK / no | OK | 21.319 | 2.000 |
| ny1cm_sub fixture | 239 | 17 | 1==1 | OK / no | OK | 15.267 | 6.667 |
| US5NY1CM | 48570 | 1434 | 1==1 | OK / no | OK | 29.700 | 4.100 |
| US4AK3DA | 7900 | 437 | **15==15** | OK / no | OK | 748.567 | 189.600 |

AK3DA's 15 wall/coastline-separated domains produced exactly 15 root branches (independent BFS agrees) —
OQ4 (wall = domain boundary) validated on real data, not just the fixture. Partition holds on 48k faces
(every face in exactly one branch); rerun byte-identical. Raw feature counts are high because this is the
UNPRUNED tree — persistence is the knob Stage B thresholds at 0.5 × contour interval; `min persistence = 0`
(1-face noise) confirms there is sub-threshold noise to prune, `maxNonRoot > 0` confirms real secondary
basins survive.

**Not yet done (Stage B).** Rewire `classifyAll` to label from persistence-pruned basins/crests + PCA shape
split; retire `coherentFeatureLabels`/`corridor`/`bankMembership` from the label path (check #083/#051
consumers first); extend `label_components_dump` with the ≤2-hop near-pair counter + per-feature persistence
print; DECISIONS.md + `GEOMORPHOLOGY_METHODS.md` sections; `/view` gate on all four inputs. The DoD's
machine-anchored numbers are Stage B's bar; Stage A closes only the substrate + its invariant test.

## Stage B — findings (2026-07-02): merge-tree territories are catchments, not thalwegs (WALL HIT)

Built (uncommitted): `src/geomorph/flood_classify.{h,cpp}` (`floodClassify` = merge tree → persistence prune
→ PCA shape split → per-face labels; testable core `assignFloodLabels`); exposed `featureShape`
(length √λ1, **width √λ2**, elongation) and `backgroundLabel` for reuse; `label_components_dump` extended
with a flood-vs-coherent comparison (Bank/Pit singletons, linear noise, face-label coverage). 8 new unit
tests; ctest 315 green.

**What WORKED — the original #113 complaint (areal-feature fragmentation) is fixed.** Bank singleton
components US5NY1CM **275 → 26**, Pit **29 → 4**; AK3DA Bank 63→10. Round pit/bank domes suit merge-tree
basin/crest *territories*, and persistence merges the fragments (two banks split by a low saddle become one).

**What HIT A WALL — linear features (channels/ridges).** Two failures, both fundamental, not tuning:
1. **Shelf-as-Ridge.** Broad coastal-shelf crests classify as Ridge (US5NY1CM: 42% of faces at first cut).
   Tested FIVE discriminators on all four real inputs (measured, not guessed): PCA aspect ratio (fails — a
   shelf branch has aspect 6.4, above real ridges); birth-at-shore (fails — a shelf branch is born at 2.6 m,
   not the waterline); DCEL border-seeding (fails — the coast here is a depth-0 contour, not a DCEL wall, so
   3 large shelf branches touch no border); width-as-fraction-of-domain-span (fails — kills the synthetic
   scene's real channel/bank, which fill a small domain); feature relief-per-width steepness = persistence/
   width (best, chart-transferable, matches the author's "use slope" intuition, separates cleanly on NY1CM
   [shelf 0.009–0.038 vs banks 0.055+] but NOT on AK3DA [broad features at 0.065 sit above NY1CM's cut]). No
   single global threshold is clean on all four. This is exactly the cited low-relief caveat (Ophelders 2025).
2. **Root-is-the-feature / territory-is-a-catchment.** A merge-tree branch's *territory* is an areal CATCHMENT
   (watershed), not the thalweg line. On the synthetic scene the channel IS the deepest structure of its
   domain → it is the ROOT branch → its territory is the whole deep half (round, elong 1.25) → with root
   excluded it is missed entirely; with root included it becomes ONE giant Pit covering 66% of faces. So
   channel detection depends on the topological accident of whether the channel is the root or a secondary
   basin — inconsistent between synthetic (root) and NY1CM (secondary).

**Root cause (the real conclusion).** Merge-tree persistence segments the field into areal basins/crests
(catchments/domes). **Areal features (Pit, Bank) map onto these territories and work.** **Linear features
(Channel, Ridge) are thalwegs/crest-lines = Morse–Smale SEPARATRICES, not basin territories** — #113 tried to
recover them from territory *shape* (PCA), which only works when the channel happens to be a lone secondary
basin. This is precisely why #108 (Morse–Smale) is the stated target architecture: separatrices trace the
channel/ridge *network* directly. The merge-tree substrate (Stage A) is the correct base for that; the naive
territory→label map is not a substitute for it.

**Recommendation (author's call).** Do NOT wire `floodClassify` into production `classifyAll` as-is (its
Channel/Ridge is unreliable; it would fail the /view gate — 42% Ridge / 66% Pit are exactly the "one visible
inadequacy destroys trust" case). Options: (a) land Stage A substrate + `floodClassify` as an EXPERIMENTAL,
documented module (findings above), keep production on the old classifier, and let #108 build MS separatrices
on the merge tree; (b) a narrower real win — use flooding for **Bank/Pit only** (areal, demonstrably fixes the
fragmentation that started #113) while keeping the old Channel/Ridge until #108; (c) other. `corridor`/
`bankMembership`/`coherentFeatureLabels` stay as-is until this is decided (nothing retired).

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

NOTE 2026-07-06: no #117 interaction beyond feeding 108 (see 108's triage note).
CHECK SOUNDING: existing classifier fixtures + /view label layers; for any surface-affecting change add the
wrinkle gauge (surfaceDiagnostics, measuredEdges-aware) not-worse check.

## Backlog hygiene disposition (2026-12-09)

Closed in `completed/` under the agent-applied #168 triage delegated in DECISIONS 2026-12-09. Verdict: measured negative — the merge-tree/persistence substrate was built and areal features improved, but linear channel features proved to be the wrong primitive; later #108/#142/#143 work superseded it.
