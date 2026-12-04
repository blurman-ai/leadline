# 153 — Canonical adaptive insertion scheduler: living candidates on the current TIN

- Audience: the executor agent who will implement the insertion core.
- Stage: 4 (geomorphology/advisory surface)
- Module: INTERPOLATE / CDT / VALIDATE
- Complexity: large
- Depends on: #078 incremental insertion scaffold, #145–#150 strip measurements, #152 greedy negative
- Blocks: any production insertion default; later channel/bed insertion work including #139
- Status: completed — implemented 2026-12-03, corpus-measured and promoted to the `densify` default
  2026-12-04 (`sched` geomean 0.9945 of naive, worst 1.0060, promotion rule MET; DECISIONS 2026-12-04);
  gates and session log at the end of this file. Open follow-ups: the `delaunayConstrained` scalloped-hull
  hang (own ticket), initial census cost on the largest charts, the ear-guard default question.

## Goal

Replace the current batch-oriented insertion logic with one canonical adaptive scheduler. On every
step the scheduler inspects the **current TIN**, generates insertion candidates from all relevant
chart/surface evidence, scores them by one comparable priority rule, inserts only the winner (or an
explicitly atomic small group), updates the triangulation, invalidates stale candidates, regenerates
candidates in the changed region, and repeats.

This is the architecture task. It is not a request to tune `flatEarsOnly`, `flatEarsShallowOnly`,
spacing, or any other ear-specific switch.

## Why

The current strip path treats flat ears as static insertion targets. `strip_refine::collectPass`
collects candidates from all current faces, accepts many of them into the input, and only then rebuilds
the TIN. That ordering is wrong for two independent reasons:

1. an ear may collapse after a nearby insertion because CDT legalization flips diagonals;
2. an ear may be only a temporary triangulation artifact, not primary seabed morphology.

The GR4APP12 insertion map (`gates/strip_insert_1000_map_gr4.png` and
`gates/strip_insert_1000_zoom_gr4.png`) shows the consequence: with exactly 1000 insertions, points form
chains along contour bends instead of covering the slope according to independent surface need.

#152 also closed greedy edge-split as a measured negative: elastic edge-kink smoothing reduced energy
but did not improve Band-5 RMSE (15-pair geomean ratio 1.0010). Do not revive that z-rule. The open
problem is not “another queue variant”; it is a correct living-candidate architecture plus independently
grounded `(x, y, z)` evidence.

## Canonical loop

```text
state = current TIN
repeat:
  candidates = generate(state) from all active evidence sources
  candidates = validate against the exact current topology
  winner = highest-priority candidate by the common metric, deterministic tie-break
  if no winner: stop
  insert winner point, or winner group only if group atomicity is explicit and justified
  locally update CDT/topology
  invalidate every candidate whose owner face/edge/patch version disappeared or changed
  regenerate candidates in and around the changed cavity
  revalidate surviving candidates before they can win again
```

Important: “insert one winner” is the default because every insertion can change the meaning of every
nearby candidate. A group insertion is allowed only when the group is the actual unit of the evidence
(for example a surface patch whose control samples are designed together) and its internal points are
non-conflicting under exact geometry. Otherwise the first point is inserted and the rest of the group is
regenerated on the new TIN.

## Candidate model

A candidate must carry more than `(x, y, z)`:

- **reason/kind** — long edge, coarse face, flat ear, contour-correspondence need, Coons/surface patch,
  channel-axis/bed evidence, or another registered evidence source;
- **owner topology** — face, edge, rung pair, patch, axis segment, or another explicit owner;
- **owner version/generation** — enough to prove the owner is still the same topological object;
- **proposed geometry** — one point or an explicit group, integer-grid coordinates;
- **height evidence** — the source of z and its hard bracket/clamp;
- **priority payload** — the measured current-state quantities used by the common metric;
- **spatial identity** — deterministic key used for dedup and loop prevention.

A stale candidate must never insert. If its owner disappears but the same physical need remains, a new
candidate may be generated at the same or nearby location; that is a new candidate, not execution of a
stale one.

## Metric requirements

The metric is a core design deliverable, not an implementation detail.

- Local defect magnitudes must be recomputed on the live TIN: edge length, face coarseness, ear
  flatness, surface/isobath error proxy, or patch mismatch are meaningless after topology changes.
- Global normalisation and tie-break scales must be stable for a chart/run; they must not oscillate
  merely because one diagonal flipped.
- Heterogeneous reasons cannot be compared by raw unlike units (“metres of edge” vs “flat-face count”
  vs “Coons residual”). The task must define either:
  1. one marginal-benefit currency, preferably expected reduction of chart-visible surface/isobath
     defect per inserted point; or
  2. an explicit ordered priority lattice with deterministic intra-class scoring.
- The chosen rule must be documented with a small worked example before implementation.
- Tie-breaks must be deterministic and must not depend on hash iteration or wall-clock order.

## Evidence generators

Generators are not separate production algorithms. They are candidate producers feeding the one
scheduler. Initial generators to consider, in no priority order:

- long/free-edge or coarse-face under-resolution;
- flat contour-bend ears, only as one evidence source among others;
- contour-correspondence/strip morphology;
- surface-patch needs such as Coons/Clough-Tocher samples where those methods are valid;
- channel/bed-axis evidence when #139/#140 supply it.

The existence of several generators must not recreate the old mechanism-flag zoo. There is one insertion
operator and one queue. Runtime controls are numeric parameters or data-derived thresholds, not booleans
that select contradictory insertion architectures.

## Topology and invalidation requirements

1. Use exact integer geometry and keep originals immutable.
2. Insert strictly inside valid water faces; no constructed intersections.
3. CDT constraints/walls remain fixed.
4. The implementation must know exactly which faces/edges vanished and which were created by each
   insertion/flip. Full-mesh candidate regeneration after every point is acceptable only as a correctness
   baseline, not as the final performance design.
5. Candidates outside the affected cavity may survive only after validation that their owner and metric
   inputs are unchanged.
6. Journal inserted and rejected spatial identities so the scheduler cannot oscillate
   insert → flip → insert nearby → reverse-flip forever.
7. Runtime must be corpus-viable: a full rebuild per insertion on a 20k–50k-node chart is not acceptable
   as the final implementation.

## Required falsification tests

Add focused tests before any corpus claim:

1. **Ear-collapse test:** construct a small mesh where an independent long-edge/coarse-face insertion
   causes CDT legalization that removes a flat ear. The scheduler must not also insert the pre-existing
   ear candidate.
2. **Stale-owner test:** a candidate whose owner face/edge is removed by insertion cannot fire even if
   its `(x, y)` remains inside some new face.
3. **Regeneration test:** if the same physical need remains after retriangulation, a fresh candidate is
   generated and explicitly versioned as new.
4. **Determinism test:** identical input gives byte-identical insertion order, coordinates, heights, and
   final TIN.
5. **Invariant tests:** originals exact, brackets unviolated, no inverted triangles, constraints/walls
   unchanged.
6. **Group semantics test:** a multi-point surface-patch candidate either inserts atomically under the
   documented rule or is regenerated after the first insertion; it must not silently execute stale group
   members.

## Measurement and gate

Implementation is not enough. The task needs visual and quantitative proof:

1. a map image in `gates/` showing input contours, soundings, and inserted points for a real chart at a
   controlled numeric budget (use the new insertion-map diagnostics rather than ad hoc scratch);
2. a zoomed map where the reviewer can see whether points lie on morphology/scales that make sense;
3. a candidate-audit diagnostic showing, for a small run, which candidates were generated, invalidated,
   regenerated, rejected, or inserted;
4. runtime on at least one large real chart;
5. only after the scheduler exists, a separate corpus measurement decides whether any height model using
   it improves Band-5 RMSE. This task does **not** by itself authorize changing the production default.

## Explicit non-goals

- no revival of greedy edge-split elastic z relaxation as a production mechanism;
- no new permanent zoo of insertion variants;
- no promotion of the scheduler itself as a depth-quality result — it is infrastructure;
- no Stage-5 navigation/passability work;
- no chart-specific constants;
- no change to the production `leadline densify` default.

## Likely implementation order

1. Write the candidate/metric model and the worked example in the task or `DECISIONS.md` before coding.
2. Build a small scheduler core around explicit topology versions and a deterministic priority queue.
3. Implement local invalidation/regeneration first on synthetic fixtures.
4. Port one or two simple generators (coarse/long-face need and flat ears) to prove the architecture.
5. Add the ear-collapse falsification test.
6. Add map/audit diagnostics and measure on `GR4APP12` or another large real chart.
7. Only then discuss integrating richer morphology/surface-patch height sources.

## Done definition

#153 is done only when the canonical loop exists outside `patch_lab`, the falsification tests pass, the
visual gate shows insertion positions driven by current-state evidence rather than a static ear census,
full `ctest` and scoped lint are green, and the documentation records the exact candidate lifetime,
group-insertion, and metric rules. If the common metric cannot be made commensurable and stable, stop and
record that as the blocker instead of papering over it with another flag.

## Design — recorded before coding (2026-12-03, session 1)

Branch `ds/153-canonical-insertion-scheduler`, cut from the `ds/greedy-edge-split` tip (the #152
cleanup is this task's base). Nothing here touches the `leadline densify` default.

### Where it lives

| Piece | File | Note |
|---|---|---|
| The current TIN | `src/cdt.{h,cpp}` — `LiveCdt` | #078 closed only the *unconstrained* case (JOURNEY §45: "constrained — follow-up"); this is that follow-up. |
| Scheduler | `src/interpolate/insert_scheduler.{h,cpp}` | candidate model, common metric, the one loop, journal. |
| Evidence sources | `src/interpolate/insert_generators.{h,cpp}` | coarse face + flat ear, ported out of `refine()` / `strip_refine()`. |
| Audit + map rows | `tools/insert_lab.cpp` | `PLAN STEINER` rows feed the existing `tools/plot_insertion_map.py`. |
| Falsification tests | `tests/insert_scheduler_test.cpp` | |

### The current TIN — `LiveCdt`

- Built once from `CdtInput` (`delaunayConstrained` + wall-depth resolve). Face slot `k` is triangle
  `k` of that build — the same index `TinField` / `Dcel` use — and every slot carries a **version**.
- One insertion = split the owner face into three (the point is strictly inside it, exact `orient2d`)
  followed by **Lawson legalization** on a local stack: an edge flips only if it is free (not
  constrained, not a wall), interior, and the opposite apex lies strictly inside the circumcircle
  (exact `inCircle`). A flipped pair rewrites its two slots in place, version + 1 each. No rebuild.
- The insertion reports exactly what changed: `vanished` (slots rewritten), `created` (newborn live
  faces), `ring` (surviving faces adjacent to a changed one). Outside `created ∪ ring` every face
  keeps its triangle, its three neighbours and its version — so a candidate there is provably unaffected.
- Public sources: Lawson 1977 (edge flips); Sloan 1993 (insertion + Lawson flips for CDTs — the
  variant DECISIONS 2026-06-20 called "equivalent in result"); Lee & Lin 1986 / Anglada 1997 (a
  triangulation is a CDT iff every non-constrained edge is locally Delaunay); de Berg et al. (a
  non-convex quadrilateral's diagonal is always legal, hence `inCircle > 0` implies a valid flip).

### Candidate model (`InsertCandidate`)

| Field | Meaning |
|---|---|
| `kind` | registered evidence source (`CoarseFace`, `FlatEar`, …) |
| `owner`, `ownerVersion` | live face slot and the version it had when the candidate was proposed. The candidate is valid **only** while `LiveCdt::version(owner) == ownerVersion`. |
| `point` | the one `(x, y)` integer-grid member plus its height `z` — the only member the scheduler inserts |
| `group` | further members of an explicit group; never executed stale (see group rule) |
| `bracketLo`, `bracketHi` | hard bracket of the height evidence |
| `benefitM` | the common metric: isobath-error area the insertion removes (below) |
| `priority` | resolution score (oversize ratio), the zero-benefit class's ranking |
| `meanEdgeM`, `targetM` | priority payload, measured on the live owner face |
| `spacingM` | minimum distance to any other node required for this point |
| `serial` | creation order: the deterministic identity used by the journal and the tie-break |

### Common metric — isobath defect removed, recomputed on the live TIN (session-2 revision)

Session 1 scored both sources by one size ratio (mean edge / local target). Measurement killed it before
any test was written: on the `curvy` scene (66 faces, median link 153 m) it produced **zero** candidates
of either kind, and on `GR4APP12` 998 of 1000 insertions were P1 coarse faces and 1–4 were ears. The
size ratio cannot see the one defect the product shows: a flat ear displaces isobaths, a P1 insertion
moves none. The strip path never applied a size gate to ears for that reason, and #150 measured the
ear source at 5/6 Band-5 wins over naive — evidence a metric must not bury. The task text asks for
"expected reduction of chart-visible surface/isobath defect per inserted point"; that is what this is.

```
benefitM = |z − z_P1(p)| × (W / G) × meanEdgeM          # m²: isobath-error area the insertion removes
            W, G    = width and depth gap of the rung pair bracketing the height evidence at p
            z_P1(p) = height of the live owner face at p (flat ear: its rung level)
ratio    = meanEdgeM / max(kLink × median link, kW × W) # resolution score, dimensionless
order    = benefitM ↓  →  ratio ↓  →  serial ↑           # lexicographic; no hash, no clock
```

- `|z − z_P1| × W/G` is the horizontal distance an isobath is pushed by the face's own surface error at
  `p` (depth error over the strip's mean slope `G/W`); times the face's extent it is the chart-visible
  error area one point removes. Both terms are measured on the live owner face at proposal time.
- **`FlatEar`** carries `benefitM > 0` by construction (the prior differs from the rung level), so it
  needs no size gate — as in the strip path. An ear whose height collapses onto its own rung after the
  clamps (`|z − L| ≤ 2 × bracket eps × G`) is `Rejected(bracket)`: DEPARE contradicts its polarity.
- **`CoarseFace`** carries no height evidence: its z is read off the plane of the face it sits on, so
  `benefitM = 0`. It competes only in the zero class by `ratio`, and is a candidate iff `ratio > 1`.
  That is a statement about evidence, not about change. The split itself is coplanar, but each
  insertion restores the Delaunay property with Lawson flips that re-triangulate the ring around the
  new point — measured in the corpus bench (`tools/crossband_bench --variant sched
  --sched-coarse-only`, budget 1024): on `JP34NC8G→JP54NC8H` the sampled depth changes at **937 of
  3862** Band-5 soundings (up to 17.46 m; RMSE 8.5075 → 8.4636), on `GR4APP12→GR5V6K02` at 2 of 294
  (up to 0.95 m; 4.3408 → 4.3416). A corpus on this scheduler therefore needs a coarse-only control.
  The same probe showed that a full rebuild from the scheduler's `CdtInput` samples identically when
  fed the scheduler's depths (0 differences) — and that `buildMeshFromCdtInput` re-resolves wall-node
  depths against the densified mesh (JP34NC8G: 26 750 wall nodes, 206 of 3862 samples change, up to
  9.1 m). The bench evaluates the scheduler's own TIN; naive resolves wall depths on the base mesh, as
  the scheduler does.
- `kLink = 1.0`, `kW = 0.10`. Session 1 inherited the strip path's `kSpanLinkFactor = 0.25`; on a real
  chart (median link 31.7 m) that floor is 7.9 m, a quarter of the chart's own sampling: 225 m slivers
  in narrow coastal strips scored 28 and one lineage absorbed up to five consecutive insertions. With
  `kLink = 1.0` the scheduler never targets finer than the chart samples. Recorded as a measured
  default of this scheduler only; `strip_refine` keeps its constants.
- Why commensurable: every source states the same quantity — square metres of isobath error removed —
  and a source with no surface error says so (0) instead of borrowing a size proxy. Why stable: the
  chart-derived denominators (`link`, `W`, `G`) are fixed for a run; a diagonal flip changes only the
  faces rewritten, which are invalidated and re-scored anyway.
- Spacing: `0.15 × W`, `0.4 × link` without a width.

### Ported evidence sources

- **`CoarseFace`** — non-flat face with `ratio > 1` whose centroid P1 depth falls between two charted
  rungs (`rungPairAt ≥ 0`) with a measurable width there. Deeper than the last contour or shallower
  than the first there is no charted local scale and no measurable need. Height: barycentric P1 of the
  live owner face; bracket `[min, max]` of its corner depths.
- **`FlatEar`** — flat face whose depth is a ladder rung, with deeper-or-shallower evidence across its
  free edges and a measurable polarity width (`Rejected(no_scale)` otherwise). Height: Hormann strip
  profile of the polarity pair, clamped strictly inside it; DEPARE only tightens. The #150
  contradiction guard applies with the measured width (numeric `soundingGuardTheta`): a charted
  sounding within `max(0.5 × width, median sounding spacing)` disagreeing with the prior by more than
  θ × bracket refuses the candidate.
- Two honest differences from the strip path's ear rule, both consequences of the ear now carrying a
  measured width: there the guard was inert (`widthM <= 0` short-circuits it) and spacing fell back to
  `0.4 × link`. The scheduler measures the width, so the guard is live and spacing is `0.15 × W`.
  Which ear regime scores better is a corpus question for the later measurement, not for this task.
- No `flatEarsOnly` / `flatEarsShallowOnly` / `spanning` mechanism switches exist here: one metric,
  two producers, numeric parameters only.

### Candidate lifetime

```
generate(face)     on the initial mesh for every face; later only on created ∪ ring
validate at pop    owner version equal → point strictly inside owner → not a duplicate
                   → charted water → spacing → bracket
insert             the one operator: LiveCdt::insert(point, z, owner)
invalidate         every candidate owned by a vanished or ring face
regenerate         created ∪ ring faces: new serial, current owner version
```

- A stale candidate never enters `insert`: the version test runs inside `insert` as well as at pop.
- Regeneration is observable: a new proposal whose spatial identity equals a previously invalidated
  one is journaled `Regenerated(link = old serial)`; it is a new candidate, never the old one revived.
- A face holds at most one live candidate: the first registered source that proposes on it owns it.

### Group rule

`group` is non-empty only when a source proposes several points as one unit of evidence. No ported
source does. The scheduler's contract is the non-atomic branch of the task text: **only `point` is
inserted; every remaining member is journaled `GroupDropped` and must be re-proposed by its source
on the new TIN as a fresh candidate.** An atomic path is deliberately absent: it would need an exact
non-conflict proof for all members, and no current source supplies one (YAGNI, CLAUDE.md).

### Water validity

A candidate point must lie outside charted LNDARE land — the production rule of the strip path
(`landFaceMask`). Session 1 also refused every point outside a DEPARE area as `uncharted`, on the
premise that DEPARE is the chart's water coverage. Measurement removed the rule: on `GR4APP12` the
holes of the DEPARE cover are the islands, so it refused exactly the same 4387 proposals LNDARE
refuses (4263 coarse + 124 ear) and added nothing; on the synthetic scenes it was vacuously true (no
cartographic soundings) and refused all 16 candidates `curvy` has, leaving it without a single
insertion. DEPARE keeps one role: where a point falls
inside an area, its `[DRVAL1, DRVAL2]` may tighten the ear bracket, never widen it.

### Journal

Every event carries `step`, `serial`, kind, owner, owner version, identity, height, priority:
`Generated`, `Inserted`, `Invalidated`, `Regenerated`, `GroupDropped`, `Rejected(reason)`. Identities
rejected for a reason no later topology change can repair (duplicate, uncharted, land, spacing,
no honest height, sounding guard, no local scale) are banned: a source may re-propose them, the scheduler never
re-validates them. Insert-only scheduling cannot oscillate by construction — nothing is ever removed,
so no `insert → flip → reverse-flip` cycle exists; the journal and the ban list make that auditable.

### Worked example

Median contour link 200 m → link term 200 m. Strip 10 → 20 m (`G = 10 m`), width 400 m → `W/G = 40 m`
per metre of depth, `h* = max(200, 40) = 200 m`.

| face | kind | mean edge | height | benefit | ratio | outcome |
|---|---|---|---|---|---|---|
| E | flat ear on the 10 m rung, pocket opens toward 20 m | 120 m | prior 12.5 m | 2.5 × 40 × 120 = 12 000 m² | — | wins first |
| N | coarse chord 10–10–20 | 900 m | P1 | 0 | 4.5 | waits behind every ear |
| N′ | coarse chord, 500 m in a 1000 m strip 50–100 | 500 m | P1 | 0 | 2.5 | behind N |

E's slot is rewritten when it is split (version + 1): its candidate is consumed, the newborn faces are
scored on the new TIN — they are no longer flat, so `CoarseFace` judges them (80 m → ratio 0.4 → no
candidate). Inserting N splits it into three children of ~630 m mean edge (ratio 3.2, regenerated with
new serials); a child whose centroid lies within the 60 m spacing of the new node is
`Rejected(spacing)` and banned. Should N's insertion flip one of E's free chords first, E's candidate is
`Invalidated` and never fires; if the same flat pocket survives on a rewritten slot, the new proposal at
the same identity is journaled `Regenerated(link)`.

### Diagnostics

`build_rel/insert_lab <chart> --budget N [--audit K] [--link F] [--width F] [--spacing-w F] [--guard T]`,
or `--curvy` for the #146 working set. stderr: `SCHED` (by-kind insertions, generated / regenerated /
invalidated / pending), `REJECT` by reason, `EVIDENCE`, `INV` (originals, inverted, incidence,
Delaunay, constraints), `INVISO` (#151 on the densified product), `SCALE` (median link, chart rungs),
`OWNED` (what each source owned before the first insertion), `TIME` (build / run / check, faces).
stdout: `PLAN STEINER x y z` rows for `tools/plot_insertion_map.py` and the `AUDIT` rows of the first
K steps — `step serial event kind owner@version x y z bracket benefit ratio edge target reason link`.

Every run of this tool on a real chart is made under a cap: `( ulimit -v 7000000; timeout 600 … )`.
Measured peak RSS: GR4APP12 94 MB, AU439145 422 MB. The caps are not for this tool — see the OOM note
in the session log — but they stay.

---

## Session log — 2026-12-03

Branch `ds/153-canonical-insertion-scheduler`, cut from the `ds/greedy-edge-split` tip `257f106`
(the task file existed only there). **Nothing is committed. `master` is untouched.**

### What was measured, and what it changed

| Observation (real data) | Consequence in the design |
|---|---|
| Size-only metric (session 1): 0 candidates of either kind on `curvy`; GR4APP12 998 coarse vs 1–4 ears | Metric became "isobath-error area removed"; P1 coarse faces are exactly 0 and rank by the oversize ratio |
| First benefit-free version sent all 1000 points into a basin deeper than the last contour (no rung pair → width 0 → link floor only) | A coarse face needs a charted rung pair and a measurable width at its centroid |
| `kLink = 0.25` on GR4APP12 (median link 31.7 m → floor 7.9 m): 225 m slivers scored 28, one lineage took 5 consecutive insertions; 16 of 1000 insertions within 50 m of the previous one | `kLink = 1.0`: 2 of 1000; never target finer than the chart samples |
| DEPARE-coverage water rule refused exactly the same 4 387 proposals as LNDARE (the DEPARE holes are the islands); on `curvy` it was vacuously true (no cartographic soundings) and refused all 16 of its candidates | Water validity is LNDARE only; DEPARE just tightens ear brackets |
| "A P1 insertion changes nothing" is false in the bench: 1024 coarse-only points move 937 of 3862 samples on a JP pair (flips), and a rebuild re-resolves wall depths (206 samples) | Benefit 0 means "no height evidence", not "no change"; the corpus carries a coarse-only control; the bench evaluates the scheduler's own TIN |
| `resolveWallNodeDepth` = O(wall nodes × half-edges): 1.46 s of a 3.4 s build on GR4APP12, 65.9 s of `LiveCdt` construction on AU439145 | Fixed in `src/cdt_input.cpp`: one vertex → half-edge index; bit-identical depths (13 796 wall nodes, 0 differences), 0.002 s |

### Gates (final code)

| Run | Result |
|---|---|
| GR4APP12, budget 1000 (92 890 faces, 46 470 nodes) | inserted 1000 = 876 coarse + 124 ears; generated 45 896, regenerated 4 815, invalidated 11 071 (17 ears), pending 33 825; refused: spacing 11 229, sounding guard 7 391, land 4 387, bracket 102, no_scale 1; owned at step 0: 31 917 coarse, 110 ears; `INV` all 0; `INVISO` 43 levels, 359 981 segments, dangling 0, on land 0; build 2.55 s, run 0.75 s, check 16.2 s; peak RSS 94 MB |
| AU439145, budget 1000 (559 123 faces, 279 593 nodes) | inserted 1000 = 641 coarse + 359 ears; generated 187 628, regenerated 8 737, invalidated 18 169; `INV` all 0; `INVISO` 531 834 segments, 0/0; build 49.5 s (was 103.9 s), run 5.51 s, check 227 s; peak RSS 422 MB |
| GR4APP12, budget 1000, `--guard 1` (guard off, diagnostic only) | inserted 1000 = 0 coarse + **1000 ears**; refused: spacing 16 127, land 5 793, bracket 106, no_scale 2; `INV`/`INVISO` all 0 — ears outrank every P1 face, so without the guard nothing else fires |
| real fixture `enc_us5ny1cm_sub`, budget 1000 | queue exhausted at 84 coarse (0 ears: 16 refused by the bracket rule); complete journal in the audit gate |

Artifacts: `gates/153_insert_1000_map_gr4.png`, `gates/153_insert_1000_zoom_gr4.png` (window
`14000 13000 23000 23000`, central basins; PNGs are git-ignored as all gates are),
`gates/153_insert_audit_gr4.txt` (lifecycle of the first 40 GR4APP12 insertions: 40 inserted, 228
invalidated, 97 regenerated, 245 generated, 326 refused) and `gates/153_insert_audit_fixture.txt`
(every event of the small fixture run: 84 / 319 / 147 / 256 / 438).

Reading the zoom: points sit on the slopes between charted contours where faces are coarse against the
local strip width, and at flat pockets where the strip profile disagrees with the flat level — not in
chains along every contour bend. The journal shows the live behaviour on real data: the first ear
insertion retires 11 coarse candidates at once (`Invalidated`), two are re-proposed at the same
identity with new serials (`Regenerated link=…`), and a flat face that has no journal row at step 0 becomes a
candidate once its neighbourhood changes (`generated flat_ear f49824@0` at step 1, inserted next).

### Verification

- Release `leadline_tests`: **413 / 413** (405 before + 8 new), under `ulimit -v 4000000`; Release
  `ctest` (`build_rel/`) **2 / 2**.
- Debug `ctest` (`build/`): **2 / 2** (`leadline_tests` 85.7 s, `gallery_profile_parity`), under a cap.
- The GR4APP12 gate run is byte-identical when repeated with the final binary (every `PLAN`/`AUDIT`
  row and the whole summary): the later refactors changed no behaviour, and the run is deterministic.
- `scripts/lint.sh` scoped to the changed files: clang-format-18 OK, cppcheck OK, lizard OK (four
  functions were split to get there: `legalizeEdge`, `InsertScheduler::insert`, `earHeight`, `proposeEar`).
  The full-tree run still fails, on debt outside this change: `tests/sliver_test.cpp:343–345`
  (format) and `src/validate/profile_chain.cpp` (lizard — ticket #144).
- `archcheck --duplication src`: 64 pairs (baseline 66), none in the new code (one new clone,
  `attachTri` vs `buildEdgeMap`, was removed by sharing the helper).
- `tests/insert_scheduler_test.cpp`: `insert_scheduler_stale_owner_never_fires`,
  `insert_scheduler_regenerates_a_fresh_candidate`, `insert_scheduler_group_is_not_executed_stale`,
  `insert_scheduler_ear_collapses_under_a_coarse_insertion`, `insert_scheduler_deterministic`,
  `insert_scheduler_invariants_hold_on_real_chart`, `live_cdt_stays_constrained_delaunay`,
  `live_cdt_matches_rebuild_in_the_interior`.

### The OOM, and the rule that came out of it

A first random fixture for the `LiveCdt` tests chained 30 constraints along the left edge of the point
set in x order. The unconstrained mesh has a scalloped boundary, so that chain runs outside the
triangulated region, and the existing constraint phase (`insertConstraintEdge`) never terminated: it
kept appending triangles until the kernel killed `leadline_tests` at 23.8 GB — and in the same memory
pressure the user's `zcode-cli` and `node`. Not a scheduler defect (the same input segfaults the plain
`delaunayConstrained` under a 2.5 GB cap), but two things follow:

1. **Every run of a test or a lab tool is capped:** `( ulimit -v 4000000; timeout 900 <cmd> )`, builds
   with `-j2`, one big chart at a time. Record the peak RSS of a new chart before scaling up.
2. **The hazard is real production code** and gets its own ticket: a constraint that leaves the
triangulated region hangs `delaunayConstrained` instead of failing. The tests now use an interior chain
(30 points nearest the centre, x-ordered).

### Open questions (for the reviewer, not decided here)

1. **The ear guard is live in the scheduler and inert in `strip_refine`** (there an ear carried width 0,
   which short-circuits the guard). On GR4APP12 it refuses 7 391 ear needs. With the guard off
   (`--guard 1`, final code) the whole budget goes to ears: **1000 ears, 0 coarse**, against 124 + 876
   with it on — on this chart the guard, not the metric, is what keeps coarse resolution in the budget.
   Which regime scores better is a corpus question (#150 measured the unguarded ears at 5/6 Band-5 wins).
2. **`kLink = 1.0`** is a measured default of this scheduler only, from one chart's cluster counts
   (16 → 2 of 1000 within 50 m). It is the one constant without a corpus behind it.
3. **Census cost:** the initial generation is O(faces) and pays ~130 µs per face in rung nearest-point
   queries on AU439145 (≈45 s). Parity with one `strip_refine` pass; optimising the rung R-tree query
   would pay off everywhere, but is not part of this task.
4. **Ears first:** because ears carry a positive benefit and P1 faces zero, any live ear outranks any
   coarse face. On charts where many ears pass the guard the budget goes to ears first — the opposite
   of the old complaint only because each ear is now revalidated on the live mesh and ranked by defect.

### Corpus measurement (idle run, 2026-12-04)

The full 15-pair × 9-variant crossband corpus (135 cells) finished with 0 failed: 64 cells were run
and checked in the warm session (phase 1 on all pairs, phases 2–4 on one NO/AU/US pair each), the
remaining 71 in the idle run (phases 2, 3, 4 launched 02:09–02:36 by `corpus_153.sh`, every cell under
an 8 GB cap and a 30-minute timeout). `naive` equals the #152 baseline on all 15 pairs to three
decimals. Full tables and the interpretation (Q1–Q7): `backlog/glm/insert_scheduler/REPORT.md`; logs
and `summary.tsv`: `backlog/glm/insert_scheduler/corpus153/`. Verdict lines verbatim:

```
# variant=sched cells=15/15 geomean_vs_naive=0.9945 worst=1.0060(AU439145__AU5HIN01) cells_above_+2pct=0 cells_below_-2pct=1 geomean_vs_coarseonly=0.9969 mean_ears=319 rule(<1.0, worst<=1.02)=MET
# variant=coarseonly cells=15/15 geomean_vs_naive=0.9976 worst=1.0053(AU439145__AU5CPT01) cells_above_+2pct=0 cells_below_-2pct=0 geomean_vs_coarseonly=1.0000 mean_ears=0 rule(<1.0, worst<=1.02)=MET
# variant=guardoff cells=15/15 geomean_vs_naive=0.9910 worst=1.0009(US3EC08M__US5BALAD) cells_above_+2pct=0 cells_below_-2pct=1 geomean_vs_coarseonly=0.9934 mean_ears=952 rule(<1.0, worst<=1.02)=MET
# variant=strip cells=15/15 geomean_vs_naive=1.0038 worst=1.0807(NO3B1208__NO5D1211) cells_above_+2pct=2 cells_below_-2pct=0 geomean_vs_coarseonly=1.0063 mean_ears=NA rule(<1.0, worst<=1.02)=NOT MET
# variant=earsonly cells=15/15 geomean_vs_naive=0.9959 worst=1.0000(GR4APP12__GR5V6K02) cells_above_+2pct=0 cells_below_-2pct=1 geomean_vs_coarseonly=0.9984 mean_ears=314 rule(<1.0, worst<=1.02)=MET
# variant=link025 cells=15/15 geomean_vs_naive=0.9968 worst=1.0097(NO3B1208__NO5D1311) cells_above_+2pct=0 cells_below_-2pct=1 geomean_vs_coarseonly=0.9993 mean_ears=315 rule(<1.0, worst<=1.02)=MET
# variant=sched4096 cells=15/15 geomean_vs_naive=0.9955 worst=1.0097(NO3B1208__NO5D1311) cells_above_+2pct=0 cells_below_-2pct=1 geomean_vs_coarseonly=0.9979 mean_ears=328 rule(<1.0, worst<=1.02)=MET
# variant=guardoff4096 cells=15/15 geomean_vs_naive=0.9901 worst=1.0041(GR4APP12__GR5V6K02) cells_above_+2pct=0 cells_below_-2pct=2 geomean_vs_coarseonly=0.9925 mean_ears=1768 rule(<1.0, worst<=1.02)=MET
# selection_at_equal_budget_1024: guardoff_over_strip geomean=0.9872 worst=1.0081(JP34NC8G__JP54NC8H) (below 1.0 = ranked live selection beat census order; neither has a guard)
# cells_not_ok=0 of 135
# cost: cells=135/135 wall_total_s=2773 peak_rss_mb=634(AU439145__AU5HIN01.guardoff4096) slowest_s=73.3(AU439145__AU5HIN01.sched4096)
```

Geomeans vs naive (from `REPORT.md`):

| variant | geomean | worst cell | cells > +2% | cells < −2% | cells run | vs coarseonly | rule (< 1.0, worst <= 1.02) |
|---|---|---|---|---|---|---|---|
| `sched` — scheduler defaults (guard on, link 1.0, both sources), budget 1024 | 0.9945 | 1.0060 `AU439145__AU5HIN01` | 0 | 1 | 15/15 | 0.9969 | MET |
| `coarseonly` — coarse-face source alone (P1): the flip-effect control | 0.9976 | 1.0053 `AU439145__AU5CPT01` | 0 | 0 | 15/15 | 1.0000 | MET |
| `guardoff` — scheduler, ear guard off, budget 1024 | 0.9910 | 1.0009 `US3EC08M__US5BALAD` | 0 | 1 | 15/15 | 0.9934 | MET |
| `strip` — strip_refine ears in census order, budget 1024 | 1.0038 | 1.0807 `NO3B1208__NO5D1211` | 2 | 0 | 15/15 | 1.0063 | NOT MET |
| `earsonly` — flat-ear source alone, budget 1024 | 0.9959 | 1.0000 `GR4APP12__GR5V6K02` | 0 | 1 | 15/15 | 0.9984 | MET |
| `link025` — scheduler with link factor 0.25, budget 1024 | 0.9968 | 1.0097 `NO3B1208__NO5D1311` | 0 | 1 | 15/15 | 0.9993 | MET |
| `sched4096` — scheduler defaults, budget 4096 | 0.9955 | 1.0097 `NO3B1208__NO5D1311` | 0 | 1 | 15/15 | 0.9979 | MET |
| `guardoff4096` — scheduler, ear guard off, budget 4096 | 0.9901 | 1.0041 `GR4APP12__GR5V6K02` | 0 | 2 | 15/15 | 0.9925 | MET |

Cells not finished: none (135/135). Q1–Q6 in one sentence each:

- **Q1** — `sched` vs naive 0.9945 (worst 1.0060, no cell above +2%, MET) and vs `coarseonly` 0.9969;
  the coarseonly comparison is the honest one for "the scheduler helps", because any 1024-point
  insertion already moves the surface through Lawson flips.
- **Q2** — the flip control `coarseonly` scores 0.9976 (cells −1.2% `GR5QQK08` to +0.5% `AU5CPT01`),
  so roughly half of `sched`'s win over naive is re-triangulation, not the scheduler.
- **Q3** — the ear effect (`earsonly`/`coarseonly`, overall 0.9984) is negative where it matters
  (GR3 0.9848) and ≈ neutral elsewhere, matching the sign of `sched`/`coarseonly` only on GR3; ears
  insert fewest points on GR4 (122 per pair).
- **Q4** — the guard is chart-specific: guard-off is better on 6 of the 7 pairs that differ by more
  than 0.5% (up to −2.0% on `AU5HIN01`), guard-on wins only on `JP54NC8H` (+0.52%); no `guardoff`
  cell above +2%.
- **Q5** — ranked live selection beat census order on 10 of 15 pairs (`guardoff`/`strip` geomean
  0.9872; −7.5% on `NO5D1211`, −5.4% on `GR5QQK08`), losing at most +0.8% (`JP54NC8H`); the two strip
  cells above +2% vs naive are exactly where the live ranking avoids the worst insertions.
- **Q6** — neither budget 4096 (`sched4096`/`sched` geomean 1.0010, `guardoff4096`/`guardoff` 0.9991)
  nor link 0.25 (`link025`/`sched` 1.0023) moves anything directionally beyond noise; individual
  cells reshuffle by up to ±1%.

### Suggested commit split (nothing committed yet; ≤ 2 new files and ≤ 1 new class each)

1. Shared helpers: `predicates`, `tin_field`, `sample`, `hormann_profile`, `strip_common` and
   `strip_refine` using them (no behaviour change) + the `resolveWallNodeDepth` fix. 0 new files.
2. `LiveCdt` in `cdt.{h,cpp}` + `cdtLegality` in `validate/geometry_check.*`. 1 new class.
3. `interpolate/insert_scheduler.{h,cpp}` + its CMake line. 2 new files, 1 new class.
4. `interpolate/insert_generators.{h,cpp}` + its CMake line. 2 new files, 1 new class.
5. `tools/insert_lab.cpp` + CMake target. 1 new file.
6. `tests/insert_scheduler_test.cpp` + its CMake line. 1 new file.
7. Corpus hook: `tools/crossband_bench.cpp` (`--variant sched`, `--sched-*`, `--strip-budget`) +
   `backlog/glm/insert_scheduler/{corpus_153.sh,summarize_corpus_153.py,REPORT.md,IDLE_TASK.md}` and,
   as #152 did, the `corpus153/*.txt` logs and `summary.tsv` (the `.out` stdout copies are not needed).
8. Docs: this file (the rename from `backlog/new/` is half staged: `git add -A backlog` completes it),
   `DECISIONS.md`, `GLOSSARY.md`, `docs/ALGO_WIKI.md`, `STATUS.md`, `docs/ROADMAP.md`, `TIMELOG.md`,
   `backlog/EXECUTION_QUEUE.md`; the two audit texts if wanted in git (PNGs are ignored).

### Reproduce

```
cmake --build build_rel --target insert_lab leadline_tests -j2
( ulimit -v 4000000; timeout 900 build_rel/leadline_tests | tail -2 )          # 413 test(s), 0 failed
( ulimit -v 7000000; timeout 600 build_rel/insert_lab data/enc/crossband/GR4APP12.chart     --budget 1000 --audit 40 > gr4.txt 2> gr4.err )
python3 tools/plot_insertion_map.py data/enc/crossband/GR4APP12.chart gr4.txt map.png "title"
python3 tools/plot_insertion_map.py data/enc/crossband/GR4APP12.chart gr4.txt zoom.png "title"     --win 14000 13000 23000 23000
PATH=/usr/bin:$PATH scripts/lint.sh <changed files>                               # clang-format-18
/home/localadm/projects/cpparch/build/release/src/archcheck --duplication src      # 64 pairs
```
