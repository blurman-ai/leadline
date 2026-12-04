# 153 — Canonical adaptive insertion scheduler: living candidates on the current TIN

- Audience: the executor agent who will implement the insertion core.
- Stage: 4 (geomorphology/advisory surface)
- Module: INTERPOLATE / CDT / VALIDATE
- Complexity: large
- Depends on: #078 incremental insertion scaffold, #145–#150 strip measurements, #152 greedy negative
- Blocks: any production insertion default; later channel/bed insertion work including #139
- Status: wip (design recorded below before coding, 2026-12-03)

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
- **`CoarseFace`** is P1, hence surface-preserving: the plane through the inserted point is the owner's
  plane, no isobath moves, `benefitM = 0` exactly. It competes only in the zero class by `ratio`, and
  is a candidate iff `ratio > 1`. Its value is resolution, stated, not promised.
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
cartographic soundings) and refused all 16 `curvy` ears. DEPARE keeps one role: where a point falls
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

`insert_lab <chart> --budget N [--audit K] [--window ...]`: stderr summary (by-kind insertions,
generated / invalidated / regenerated / rejected by reason, invariant counters, wall time), stdout
`PLAN STEINER` rows plus the per-step candidate audit for the first K insertions.

## Session status — 2026-12-03 evening (resume from here)

Written after an OOM: a test run of an earlier fixture reached 23.8 GB and the kernel killed it (and,
in the same pressure, the user's `zcode-cli` and `node`). Branch `ds/153-canonical-insertion-scheduler`,
cut from `ds/greedy-edge-split` tip `257f106`. **Nothing is committed. `master` is untouched.**

### Safety rules for every further run (non-negotiable)

- Every test / lab run goes under a cap: `( ulimit -v 4000000; timeout 900 <cmd> )`. Never uncapped.
- No parallel heavy jobs, no `-j8` on the test target (use `-j2`). One big chart at a time.
- Do not run `AU439145` (559k faces) without measuring RSS first (`/usr/bin/time -v`).

### Done (working tree, all under `build_rel` = Release)

| Piece | State |
|---|---|
| `LiveCdt` (`src/cdt.{h,cpp}`) | done; split + Lawson legalization, per-slot versions, `TopologyChange`; interior identity vs rebuild + legality under 480 random insertions are unit-tested |
| `InsertScheduler` (`src/interpolate/insert_scheduler.{h,cpp}`) | done; benefit-first metric, LNDARE-only water rule (scheduler owns its land copy), journal with bracket/benefit, ban list, lazy heap |
| `ChartEvidence` sources (`src/interpolate/insert_generators.{h,cpp}`) | done; `CoarseFace` (P1, benefit 0, needs rung pair + width + ratio > 1) and `FlatEar` (profile height, benefit > 0, no size gate, guard live, rung-collapse → `bracket`) |
| `cdtLegality` (`src/validate/geometry_check.*`) | done |
| `tools/insert_lab.cpp` (+ `--curvy`) | done; `OWNED step0`, chart rungs in `SCALE` |
| `tests/insert_scheduler_test.cpp` (8 tests) | done; Release suite **413 / 413 green** under `ulimit -v 4000000` |
| Design + metric revision + water rule | recorded above in this file |

Measured, GR4APP12 (92 890 faces, 46 470 nodes), budget 1000, code before the last three no-behaviour
edits (land copy, bracket in audit, coarse early-out) — **re-measure before quoting**: inserted 1000
(876 coarse + 124 ears), generated 45 896, regenerated 4 815, invalidated 11 071 (17 of them ears),
pending 33 825; refusals: spacing 11 229, sounding guard 7 391, land 4 387, bracket 102, no_scale 1;
owned at step 0: 31 917 coarse, 110 ears; every invariant 0; run 0.53 s, build 3.4 s, check 18 s.
The 4 387 `land` refusals are exactly the 4 387 `uncharted` refusals of the DEPARE-coverage rule: the
holes of the DEPARE cover are the islands.

Gates `gates/153_insert_1000_map_gr4.png`, `gates/153_insert_1000_zoom_gr4.png` (PNG, git-ignored) and
`gates/153_insert_audit_gr4.txt` exist but were produced **before** the last edits (old audit format,
`uncharted` reasons): regenerate.

### Findings to carry into the report (not fixed here)

1. **`delaunayConstrained` hangs on a constraint that leaves the triangulated region.** The
   unconstrained mesh has a scalloped boundary (reflex vertices); my first random fixture chained the
   30 leftmost points in x order, i.e. along that boundary, and the constraint phase
   (`insertConstraintEdge`) looped appending triangles until the OOM killer came. Under a 2.5 GB cap it
   segfaults in `orient2d`. An interior chain (30 points nearest the centre, x-ordered) is fine — the
   test uses that. Pre-existing hazard in production CDT code; needs its own ticket.
2. **`resolveWallNodeDepth` is O(wallNodes × halfEdges).** `oneRingNearestNonWall` (`src/cdt_input.cpp`)
   scans every half-edge per wall node. GR4APP12 (13 796 wall nodes): 1.47 s of a 3.4 s build.
   `AU439145` (559 123 faces): `LiveCdt` construction 65.9 s against 3.3 s for the CDT itself; the
   scheduler ctor 108.9 s in total. Called from `main.cpp`, `densify.cpp`, `stage4.cpp`,
   `skeleton.cpp` too. Fix is local: one vertex → first half-edge index, walk each wall node's fan;
   same candidate order (ascending half-edge) keeps the tie rule bit-identical.
3. `stripWidthM` costs ~130 µs per call on `AU439145` (rung nearest-point queries): ~40 s of the
   initial generation there. Parity with `strip_refine`'s per-pass census, not a regression.
4. Scheduler run time is fine: GR4APP12 0.53 s / 1000 insertions; AU439145 4.7 s / 1000 (old binary).

### Remaining, in order

1. Fix finding 2 (small, local, in `src/cdt_input.cpp`); re-time GR4APP12 under a cap; keep
   `wall_depth_test` / `wall_zdouble_test` green; record in `DECISIONS.md`.
2. Regenerate the three gate artifacts with the final code (map, zoom window `14000 13000 23000 23000`,
   audit of the first 40 steps) and paste the final numbers into this file.
3. Runtime gate: quote GR4APP12; for AU439145 measure RSS first, then one capped run.
4. Debug: `cmake --build build -j2` (stale tree since Nov 30, full rebuild), `ctest` under a cap.
5. `scripts/lint.sh` (clang-format-18 on changed files, cppcheck, lizard) and
   `archcheck --duplication src` (baseline 66 pairs); fix what they report.
6. Docs: this file's final session log, `DECISIONS.md` (public sources: Lawson 1977, Sloan 1993,
   Lee & Lin 1986 / Anglada 1997, de Berg et al., Bowyer/Watson, Hormann et al. 2003, CLRS lazy heap),
   `GLOSSARY.md` (live candidate, owner version, benefit), `docs/ALGO_WIKI.md`, `STATUS.md`,
   `docs/ROADMAP.md`, `TIMELOG.md`, `backlog/EXECUTION_QUEUE.md`.
7. Final report: nothing committed; suggested commit split (helpers → `LiveCdt` + legality →
   scheduler + generators → tool → tests → docs); open questions (ear guard live vs strip path's inert
   guard, `kLink = 1.0` default, `resolveWallNodeDepth` fix).

### How to resume

```
cmake --build build_rel --target insert_lab leadline_tests -j2
( ulimit -v 4000000; timeout 900 build_rel/leadline_tests | tail -2 )      # expect: 413 test(s), 0 failed
( ulimit -v 6000000; timeout 300 build_rel/insert_lab data/enc/crossband/GR4APP12.chart --budget 1000 --audit 40 )
```
