# CDT engines — current fact and consolidation plan (#192 item 5)

Audience: the implementer of the post-#194 CDT consolidation ticket, and the author reviewing whether
that implementation is safe. This document is an architecture plan only: it changes no geometry,
crossing semantics, CMake ownership, defaults, or surface behavior. It does not implement arrangement
support and does not decide the open typed-wall crossing questions in
[#194](../backlog/wip/194_typed_wall_crossing_reconciliation.md).

Related records: [#192](../backlog/new/192_architecture_audit_drift_and_dead_ends.md) item 5,
[#141](../backlog/completed/141_cdt_strip_walk_divergence_scaffold.md) (bounded strip walk and the
super-triangle retry ladder), [PIPELINE](PIPELINE.md) stage 2,
[methods inventory](methods_inventory.md) rows M-GEO-03/04/05/06/07, and
[SURFACE_IDENTITY_AUDIT](SURFACE_IDENTITY_AUDIT.md) for surface/export identity outside this document's
scope.

## 1. Terminology correction

The phrase “three Delaunay engines in `src/cdt.cpp`” needs precision:

1. **Batch Delaunay construction** — the internal `Builder` behind `delaunay` and the first phase of
   `delaunayConstrained`.
2. **Batch constrained insertion** — the internal `LiveMesh` strip/pseudopolygon machinery behind the
   second phase of `delaunayConstrained`.
3. **Live constrained insertion** — `LiveCdt`, built once from a batch CDT and then updated one point
   at a time by split + Lawson legalization.

`IncrementalDelaunay` is a public persistent wrapper around the same batch `Builder`, not a fourth
algorithm; it is currently test-only. `tension` is not a separate triangulation algorithm either: it
repeatedly invokes batch `delaunayConstrained` while moving free vertices, then reuses the final mesh
for the height solve. `DDT` is a lab topology operator over an existing TIN, not a CDT construction
engine.

## 2. Shared input and output contract — current fact

`CdtInput` is assembled once by `cdtInputFromChart` (`src/cdt_input.cpp:76`):

- soundings become free nodes with their chart depths (`src/cdt_input.cpp:80-83`);
- DEPCNT contours become constrained edges at their level, with DEPARE-derived contours as fallback
  when the chart has no explicit contours (`src/cdt_input.cpp:84-97`);
- wall polylines become constrained edges marked `wall=true`; typed dry-side depth is written at input
  assembly time — coastline 0, quay `-drySideHeightM` — by `wallDryDepth` (`src/chart.h:26-46`,
  `src/cdt_input.cpp:48-72`);
- nodes are deduplicated by exact integer coordinate; if a wall shares a coordinate with a sounding or
  contour node, the wall flag is ORed in and the wall depth can replace the node depth
  (`src/cdt_input.cpp:18-35`, `src/cdt_input.cpp:58-71`).

Every mesh consumer relies on index alignment `nodes[i] ↔ depth[i] ↔ wallNode[i]`, deterministic node
order, and immutable original nodes. `ConstraintSegment` stores endpoint indices plus the wall bit;
`ConstrainedTriangulation::constrained` stores actual mesh edges after any collinear split, not the
original input segments (`src/cdt.h:34-56`). `buildDcel` copies those flags into half-edges, and
`neighborFace` returns `-1` across a wall or boundary half-edge (`src/dcel.cpp:79-99`).

Crossing constraints are currently rejected before insertion: `rejectIfCrossesLocked`
(`src/cdt.cpp:497`) throws with a diagnostic pointing to `tools/crossing_audit`
(`tools/crossing_audit.cpp:1-7`). This is a contract, not an oversight. Under the author #194 decision,
zero-width CATSLC 4 linear piers are filtered out of hard wall input upstream; every remaining hard-input
proper crossing still rejects here.

## 3. Engine inventory — current fact

| engine / component | location and entry points | current callers and role |
|---|---|---|
| Batch Bowyer–Watson `Builder` | `src/cdt.cpp:77`; point location `sampleStart`/`walkTo`/`locate` at `src/cdt.cpp:135-190`; BFS cavity at `src/cdt.cpp:195`; insertion at `src/cdt.cpp:264`; batch driver `buildDelaunay` at `src/cdt.cpp:901`; public unconstrained `delaunay` at `src/cdt.cpp:928` | Foundation of every triangulated path. Directly serves only the diagnostic `triangulate` CLI (`src/cli/triangulate.cpp:12`), tests, and writer tests. Indirectly serves every constrained build because `delaunayConstrained` starts with `buildDelaunay`. Exact `orient2d`/`inCircle`; deterministic Morton insertion order (`src/cdt.cpp:858-899`). |
| Batch constraint insertion over `LiveMesh` | dead-flagged triangle slots plus `EdgeMap`/vertex incident-face index at `src/cdt.cpp:378`; crossing rejection `src/cdt.cpp:497`; entry search `findEntry` `src/cdt.cpp:609`; strip walk `walkStrip` `src/cdt.cpp:677`; strip collection `src/cdt.cpp:702`; Anglada pseudopolygon retriangulation `src/cdt.cpp:726`; cavity rebuild `src/cdt.cpp:800`; explicit split frontier `insertConstraintEdge` `src/cdt.cpp:818`; public assembly `insertConstraints` `src/cdt.cpp:967` and `delaunayConstrained` `src/cdt.cpp:997` | The production constrained mesh builder. Used directly by all registry base/strip/tension construction, `stage4`, viewer/service preparation, many tests, and indirectly by `LiveCdt` initialization. Splits constraints at strictly-between collinear vertices, rejects proper crossings, and retries a failed strip walk with exact super-triangle scales `1 → 100 → 1024`. |
| Persistent unconstrained `IncrementalDelaunay` | implementation `src/cdt.cpp:1026`; public API `src/cdt.h:64-87` | Test-only today (`tests/cdt_test.cpp`); no product, service, viewer, or tool caller. It reuses `Builder` with a persistent super-triangle. Unlike batch construction it inserts seeds in input order, while batch `buildDelaunay` uses Morton order, so it is not a byte/order-compatible persistent form of the batch builder in degenerate cases. Treat as diagnostic scaffold, not product infrastructure. |
| Live constrained `LiveCdt` | state and slot/version table `src/cdt.cpp:1095`; flip legality `mayFlip` `src/cdt.cpp:1164`; Lawson step `legalizeEdge` `src/cdt.cpp:1186`; one-point insertion `insertLive` `src/cdt.cpp:1248`; batch initialization `initLive` `src/cdt.cpp:1275`; snapshot `src/cdt.cpp:1344`; public contract `src/cdt.h:90-144` | The canonical scheduler's live topology. Initial mesh is a full batch `delaunayConstrained`; subsequent insertion is a strictly-inside-face split plus Lawson legalization. Constrained/wall edges never flip. Face slots are stable identities whose versions increment on rewrite. Used by `InsertScheduler` (`src/interpolate/insert_scheduler.cpp:82`) and tests. |

`LiveCdt::initLive` contains an empty `if (std::any_of(...wallNode...))` block at `src/cdt.cpp:1279-1281`.
It is dead residue from the former wall-resolution protocol. It has no semantic effect, but it is exactly
the kind of drift the future cleanup should remove after behavior is pinned.

## 4. Which engine serves which path — current fact

### Product registry paths

| path | construction chain | engine and topology behavior |
|---|---|---|
| `naive` registry surface | `buildNaiveEntry` `src/densify.cpp:347` → `buildBaseTin` `src/densify.cpp:52` → `cdtInputFromChart` + `delaunayConstrained` | One batch constrained build. No Steiner insertion. The TIN itself is the P1 surface. |
| `canonical` frozen default | `buildCanonicalEntry` `src/densify.cpp:414` → `buildCanonicalSurface` `src/densify.cpp:308` → `InsertScheduler` `src/interpolate/insert_scheduler.cpp:82` → `LiveCdt` | Batch constrained base inside `LiveCdt`, then serialized one-point insertions. `solveCanonicalProductHeights` (`src/densify.cpp:492`) reuses the scheduler topology in a `TensionOdtCache`; it changes depths, not topology. A separate batch base TIN is also built as height/evidence context. With `--sched-local-relax` (#200) no solve runs at all: the scheduler relaxes each touched neighbourhood in-loop through `LocalRelaxer` (`src/interpolate/local_relax.cpp`), so its own heights are the surface. |
| `strip` opt-in surface | `buildStripEntry` `src/densify.cpp:358` → `densifyChartStrip`/`buildStripSurface` (`src/densify.cpp:228`) → `stripRefine` `src/interpolate/strip_refine.cpp:469` | Starts from the batch base. Each refinement pass collects a simultaneous batch of insertions against the current mesh and then rebuilds the whole mesh with `delaunayConstrained` (`src/interpolate/strip_refine.cpp:416-428`). `stripRelax` (`src/interpolate/strip_relax.cpp:321`) changes only depths; it does not move vertices or rebuild topology. |
| `tension` opt-in surface | `buildTensionEntry` `src/densify.cpp:457` → `prepareTensionMesh` `src/interpolate/tension_surface.cpp:1281` → repeated `odtRelaxStep` `src/interpolate/tension_surface.cpp:261` → final batch CDT; then `solveTensionSurface` `src/interpolate/tension_surface.cpp:1307` | Batch constrained base. Free water nodes are seeded once; each ODT relaxation step performs a full `delaunayConstrained` rebuild to measure the current star before moving vertices. The final mesh is built once more and then frozen. The PCG/biharmonic height solve does not alter topology. |
| service `/runs` | preparation `src/service/service_worker.cpp:243`; solve dispatch `src/service/service_worker.cpp:418` | Non-tension methods go through `buildSurface` and therefore the registry rows above. Tension uses the documented prepare/solve split of the same algorithm for cache reuse; it intentionally bypasses the registry wrapper, so metadata parity is a service-surface issue tracked in the surface identity audit, not a different triangulation engine. |

### Product-adjacent CLI/export paths

| path | engine use today | classification |
|---|---|---|
| `leadline cdt` | `cmdCdt` `src/cli/cdt.cpp:13` → `cdtInputFromChart` → batch `delaunayConstrained` | Constrained mesh export/debug artifact, not a registry depth surface. |
| `leadline triangulate` | `cmdTriangulate` `src/cli/triangulate.cpp:12` → sounding-only unconstrained `delaunay` | Legacy/diagnostic skeleton export. It ignores chart constraints by design. |
| stage4 / analytic viewer base | `buildMeshFromCdtInput` `src/stage4.cpp:22` / `buildMeshFromChart` `src/stage4.cpp:31` | Direct batch constrained rebuild followed by DCEL/anisotropic-field construction. This path is the main consumer of the two-sided wall sampler described below. |
| `viewer-export-chart` | `buildChartMesh` `src/cli/viewer_export_chart.cpp:28` → batch `delaunayConstrained` + DCEL + Clough–Tocher display field | Real-chart viewer diagnostic. It manually repeats the stage4 mesh assembly instead of calling `buildMeshFromCdtInput`, then swaps in the Clough–Tocher estimator; topology is still the batch constrained engine. |
| static viewer strip scene | `emitChartStripScene` `src/cli/strip_scene.cpp:12` → default-parameter `buildStripSurface` → batch rebuilds | Diagnostic strip visualization. It is not byte-identical to registry strip because it uses default strip parameters rather than the registry shallow-only/DEPARE settings and exports through a viewer-specific scene path; that mismatch is already documented in the surface identity audit. |
| static viewer “upscale/refine” overlay | `src/cli/viewer_export.cpp:31-35` → legacy `refine` | Diagnostic overlay. Legacy `refine` collects centroid insertions pass-by-pass and rebuilds the full mesh through `delaunayConstrained` (`src/interpolate/refine.cpp:132`, entry points at `src/interpolate/refine.cpp:150/159`). It is not the canonical insertion engine. |

### Lab/test paths

`DDT` (`ddtSwap`, `src/interpolate/ddt.cpp:320`) repeatedly flips free interior edges of an existing TIN
using an angle-between-normals/data-dependent objective and its own DCEL quad machinery. It is in
`leadline_lab` (`CMakeLists.txt:129-139`) and is consumed by DDT/channel gates and tests only. The
sliver iterators rebuild through batch `delaunayConstrained` on every pass (`src/geomorph/sliver.cpp:311`,
`src/geomorph/sliver.cpp:738`); `carveThalwegsSteiner` appends breach-around nodes and then performs one
batch rebuild (`src/geomorph/carve.cpp:317-345`); `point_probe` rebuilds through `buildMeshFromCdtInput`
(`src/validate/point_probe.cpp:349`). They are measurements of insertion/height hypotheses, not
alternative production CDT engines.

Other direct batch-CDT laboratory uses fall into three repeatable classes rather than new engines:
before/after mesh diagnostics (`insert_demo` `src/cli/insert_demo.cpp:80`, `steps_demo`
`src/cli/steps_demo.cpp:36`, and the flat/refine/carve/DDT gates), iterative experimental producers that
rebuild after each pass (sliver/carve above, strip benches), and soundings-free scaffold construction in
`thalwegFromChart` (`src/geomorph/skeleton.cpp:404-413`) — the input family that exposed the #141 hull-rim
walk failure. Audit/render tools such as `chart_audit`, `audit_grid`, `aniso_gate`, `thalweg_render`,
`wrinkle_diag` and `needle_slivers` build the same batch CDT directly for measurement; archived probes do
the same and remain history, not a consolidation target.

## 5. Caller invariants — current fact

Common mesh invariants are exact integer predicates, CCW non-degenerate faces, deterministic output for
the same input, immutable original chart vertices/depths, constraint presence as one or more mesh edges,
and no proper constraint crossings. Specific callers add these expectations:

| caller | extra invariants it relies on |
|---|---|
| batch `delaunayConstrained` consumers | vertices and depth arrays stay index-aligned; constraints may split at collinear vertices, but every produced constrained piece appears in `ct.constrained`; wall bits survive into DCEL; crossing input fails loudly; the retry ladder is deterministic and valid scale-1 outputs remain byte-stable (#141). |
| `naive` and contour slicing | `TinField` depths are the one-z node depths; wall edges are hard barriers because their wall bit reaches DCEL, but `densify` does not use the two-sided `wallBaryDepth` sampler. |
| canonical `InsertScheduler` | candidate owner face slot and version are still valid at execution (`src/interpolate/insert_scheduler.cpp:100`); point is strictly inside the owner triangle; coordinate is not a duplicate; land/spacing/bracket gates pass; insertion is append-only; constrained/wall edges never flip; `TopologyChange` precisely identifies created, vanished and adjacent ring faces so stale candidates can be invalidated (`src/interpolate/insert_scheduler.cpp:299-367`). |
| strip refine/relax | original prefix is pinned forever; inserted points are strictly inside a face, non-duplicate, spacing-gated, and bracket-clamped; simultaneous-pass semantics matter — candidates for one pass are generated against the same mesh before the batch rebuild; relax preserves chart brackets and wall/land barriers while changing only heights. Tests: `strip_refine_originals_exact`, `strip_refine_bracket`, `strip_relax_originals_pinned_exact`, `strip_relax_bracket_preserved`. |
| tension | original prefix never moves; free-node moves are non-duplicate and remain inside the star kernel; the final topology must already contain all free nodes before the height solve; original depths and brackets/DEPARE clamps survive the PDE solve. Tests: `tension_surface_originals_exact_invariants_and_determinism`, `tension_surface_odt_cache_matches_full_build`. |
| stage4/viewer sampling | DCEL wall flags are correct because `neighborFace` is the barrier primitive; wall-adjacent sampling may use geometric two-sided substitution instead of one-z TIN depth. |
| legacy `refine` / lab insertion tools | full rebuild after each pass is acceptable; hooks observe the same `CdtInput` mutation that the rebuilt mesh uses; diagnostic provenance is more important than insertion locality. |

## 6. Where the mechanisms live — current fact

### Constraint insertion and strip walking

- Crossing rejection: `rejectIfCrossesLocked` (`src/cdt.cpp:497`) before inserting a missing edge.
- Entry search: `findEntry` (`src/cdt.cpp:609`) first walks the incident-face fan with a 4096-face
  visited cap and falls back to a full scan for stale incident indices.
- Strip traversal: `walkStrip` (`src/cdt.cpp:677`) follows `neighborAcross` over the incremental
  `EdgeMap`; it throws `StripWalkError` if it crosses more triangle slots than the mesh contains, reaches
  the boundary before the endpoint, or sees a collinear apex outside the constraint span.
- Pseudopolygon retriangulation: `retriangulate` (`src/cdt.cpp:726`) implements the public Anglada CDT
  recipe; `rebuildCavity` (`src/cdt.cpp:800`) deadens the crossed strip and appends replacement triangles.
- Collinear splitting: `insertConstraintEdge` (`src/cdt.cpp:818`) uses an explicit LIFO frontier bounded
  by vertex count rather than native recursion.
- Hull-rim rescue: `delaunayConstrained` (`src/cdt.cpp:997`) restarts the entire batch construction after a `StripWalkError`
  with exact super-triangle scales 1, 100 and 1024. This is the #141 termination/robustness scaffold, not a proof
  that arbitrary hull-following constraints are semantically supported.

### Wall handling

- Typed semantic input: `WallType`/`wallDryDepth` (`src/chart.h:26-46`) and `addWalls`
  (`src/cdt_input.cpp:48-72`).
- Hard topology barrier: constraint wall bit → DCEL half-edge wall flag → `neighborFace == -1`
  (`src/dcel.cpp:79-99`).
- One-z product TIN: all registry surfaces use the typed depth stored in `CdtInput::depth`; there is no
  per-side node duplication in the triangulation.
- Two-z display/sampling overlay: `wallSideDepths` (`src/geomorph/wall_zdouble.cpp:148`), `buildWallField`
  (`src/geomorph/wall_zdouble.cpp:162`) and `wallBaryDepth` (`src/geomorph/wall_zdouble.cpp:212`) infer
  geometric sides from the DCEL one-ring. The typed dry depth is pinned at the wall node and the deeper
  nearest non-wall neighbour is chosen as wet side. This reaches stage4/viewer/analytic sampling, not the
  `.iso` registry slicing path. It is a sampling overlay, not arrangement or true duplicated-wall
  topology.

### Spatial queries

- Construction-time point location is `Builder` jump-and-walk (`src/cdt.cpp:135-190`).
- Post-construction face location is `locateFace` (`src/interpolate/sample.cpp:59`): exact orient2d
  visibility walk with an explicit `2 * faceCount + 8` iteration cap, then deterministic brute-force
  fallback.
- Constraint/mesh adjacency during batch insertion and live insertion is the undirected `EdgeMap` in
  `src/cdt.cpp`; DCEL adjacency is a separate downstream representation.
- Evidence and density queries are outside the CDT core: `SegmentIndex` STR R-tree nearest/crossing
  queries (`src/geomorph/segment_index.cpp:67`, nearest at `:323`, crossing at `:347`), strip sounding
  and spacing grids (`src/interpolate/strip_common.h:122` and `:268`), land masking (`src/land_mask.cpp:346`).
  Their metric distances/corridor queries use double world-space arithmetic for measurement; they do not
  replace exact mesh predicates.

### Termination guards and deterministic ordering

- The strip walk and constraint split frontier are bounded as described above; the fan entry walk is
  capped at 4096 visited faces.
- `locateFace` is capped and has a brute-force fallback.
- Scheduler termination is policy-level: finite insertion budget, stale-owner rejection, permanent
  refusal keys, and a bounded candidate queue (`src/interpolate/insert_scheduler.cpp:100-367`).
- Batch insertion order is deterministic Morton order (`src/cdt.cpp:858-899`). Tie-sensitive output order
  is therefore stable but not necessarily identical across different construction histories.
- `Builder::walkTo` itself has no explicit iteration cap. In a valid finite triangulation it terminates;
  unlike strip walking, corruption would not currently fail fast there.

## 7. Duplication and divergence — current fact

1. **Two adjacency representations for the same logical mesh.** `Builder` owns `nbr_` triangle adjacency
   during initial insertion; `LiveMesh` owns dead slot flags plus `EdgeMap`, while `LiveCdt` independently owns
   stable slots/versions plus `EdgeMap`. DCEL is then rebuilt downstream. This is deliberate historically, but it means topology
   invariants are implemented and checked in three different shapes.
2. **Two Lawson/legalization families.** `LiveCdt` legalizes only to restore local Delaunay after a
   split and never flips constrained edges. DDT flips free edges to optimize a surface-quality objective
   and lives in lab code. They share the words “flip” and “Lawson-style”, but their legality criteria and
   product roles differ; merging them blindly would change canonical semantics.
3. **Three insertion philosophies coexist.** Canonical inserts immediately and serially into a live
   mesh. Strip/refine collect a simultaneous pass and rebuild. Tension moves existing free vertices and
   rebuilds to remeasure the star. These are semantic differences, not merely inefficiencies.
4. **`IncrementalDelaunay` is divergent scaffold.** It is test-only, unconstrained, and seed insertion
   order differs from batch Morton ordering. Its tests prove useful local-insertion behavior, not that
   it is a drop-in persistent form of production batch construction.
5. **Tension repeats batch construction but does not duplicate the algorithm.** The duplication is cost
   and orchestration, not a second implementation of Bowyer–Watson or Anglada.
6. **Wall depth has two legitimate but different consumers.** Input assembly owns the one-z typed depth;
   `wall_zdouble` owns geometric two-sided sampling. Neither is a full arrangement/two-z topology.
7. **Mesh assembly wrappers are copied.** `densify.cpp` has a private chart-level `buildBaseTin`;
   the service worker repeats the batch-build half of it at `src/service/service_worker.cpp:237-241`, and
   `viewer-export-chart` manually repeats stage4 CDT/DCEL/aniso assembly at
   `src/cli/viewer_export_chart.cpp:28-38`. The triangulation algorithm is the same, but construction
   ownership is scattered.
8. **Documentation drift exists.** Older comments/docs still describe a caller-side
   `resolveWallNodeDepth` protocol and a pre-Morton `IncrementalDelaunay` ordering assumption. The typed
   input assembly in `cdt_input.cpp` is the current fact.

## 8. What must not be consolidated

Keep these separate even after the core cleanup:

- `tools/crossing_audit`: ingest diagnostic. It deliberately inspects constraints without building a
  mesh. Do not make it a hidden pre-processing repair stage.
- `IncrementalDelaunay`: test scaffold unless a future ticket promotes it with explicit constraints,
  ordering semantics, and product callers.
- Legacy `refine` and the viewer upscale overlay: diagnostic instrumentation for the old centroid/pass
  model. Do not rename it as canonical infrastructure.
- `strip` refine/relax: an opt-in measured baseline with simultaneous-pass semantics. Do not silently
  convert it to serialized `LiveCdt` insertion; that is a surface experiment, not a refactoring.
- `tension` ODT/PDE height solving: a surface method. Do not merge height evidence or PDE coefficients
  into the topology core.
- `DDT`, sliver, carve, flat-correction and related laboratory topology operators: negative or
  experimental comparators with different objectives. They may reuse a low-level flip primitive only if a
  later change isolates one without changing their legality/objective semantics.
- Land masks, sounding/spacing grids, segment indexes, strip evidence and confidence queries: caller
  evidence/performance structures, not triangulation ownership.

## 9. Recommended consolidation order — plan, not current fact

This order is deliberately after #194 because crossing semantics determine what input the topology core
may legally receive. It avoids arrangement support unless the author explicitly pulls that scope forward.

1. **Pin current behavior before moving code.** Capture golden regression coverage for the four registry
   methods on representative small fixtures, `cdt` export, scheduler slot/version behavior, strip-pass
   counts, tension mesh shape, and the two #141 hull/scaffold regressions. Byte identity is required
   where #141 already promises it; otherwise record exact topological/depth equality rules.
2. **Implement #194 upstream of the mesh core.** Reconcile or reject typed-wall crossings in input
   assembly/ingest according to the author's semantic decision. The CDT core should continue to enforce
   “no proper crossings” as a contract. Do not encode pier-specific exceptions inside `walkStrip`,
   retriangulation, or Lawson legalization.
3. **Make one batch constrained construction API the only full-mesh constructor.** In implementation
   this may be a physical split of `src/cdt.cpp` into batch construction, constraint insertion, and live
   insertion modules, but the first commit should be movement only. `delaunayConstrained`, `LiveCdt`
   initialization, strip rebuilds, tension rebuilds, stage4 and diagnostics must call the same API.
   The copied chart→TIN/Stage4 assembly wrappers in the service worker and `viewer-export-chart` become
   thin callers of that same construction path rather than parallel recipes.
4. **Remove dead protocol residue.** After behavior pinning, delete the empty wall block in
   `initLiveCdt` and stale caller-side wall-resolution documentation. Do not reintroduce a depth-resolution
   step outside `CdtInput`.
5. **Unify topology bookkeeping inside the geometry core only.** Choose one internal edge-incidence
   representation for batch constraint insertion and live insertion, or document a narrow conversion
   boundary. Do not force downstream DCEL users onto that representation in the same change; DCEL is a
   separate public half-edge interface with wall-barrier consumers.
6. **Shrink the public unconstrained incremental API.** Since `IncrementalDelaunay` is test-only and
   divergent in ordering, either move it under test support or explicitly mark it diagnostic. Do not use
   it as the future constrained live engine.
7. **Keep `LiveCdt` as the only serialized one-point insertion product engine.** If it is generalized,
   add a strictly-guarded point-location operation and exact tests. Do not add vertex-move or edge-split
   operations just because tension/strip could use them; those operations have different surface
   semantics and need separate evidence.
8. **Optimize repeated rebuilds only as measured surface work.** Strip's simultaneous-pass rebuild and
   tension's ODT rebuild are correct expressions of current semantics. Replace them only after a ticket
   states the semantic delta and measures it. Sharing batch-build infrastructure is safe; changing pass
   timing or vertex-motion behavior is not a refactor.
9. **Extract a flip primitive only if two product users need it.** Lawson legality in `LiveCdt` and
   DDT's objective-driven flip are not the same operation. A premature shared abstraction would couple a
   product invariant to a lab experiment.
10. **Add a fail-fast guard to remaining unbounded walks only with regression evidence.** A cap in
    `Builder::walkTo` may be appropriate, but it must return/throw a named diagnostic and be tested;
    do not silently alter a valid walk.
11. **Only then consider file/CMake reorganization.** Physical ownership should follow the stabilized
    contract: batch CDT core, live CDT insertion, downstream DCEL/TIN/sampling, and lab operators.
    Library movement must not change the #192 product/lab verdicts by accident.

## 10. Acceptance checks for the future implementation

A consolidation implementation is acceptable only if all of these hold:

- exact integer predicates remain the only geometric sign tests in mesh topology;
- original chart vertices/edges/depths remain immutable under BRIEF; no arrangement or snap-rounded
  crossing node is introduced without an explicit author decision;
- proper crossing constraints still fail loudly unless #194 changes input semantics upstream;
- scale-1 outputs that currently complete remain byte-identical, and retry behavior matches #141;
- constraints/walls survive as edges and DCEL barriers; originals/brackets/land barriers remain exact;
- canonical scheduler owner/version invalidation behavior is unchanged;
- strip simultaneous-pass and tension ODT-rebuild semantics are either unchanged or explicitly
  re-measured as a surface experiment;
- diagnostic engines listed in section 8 remain outside the product topology contract.

## 11. Remaining risks

- The #141 retry ladder rescues hull-rim cases but does not define the geometric meaning of constraints
  outside a scalloped hull. Consolidation must not mistake the guard for full support.
- `wall_zdouble` infers wet/dry side geometrically. #194 may decide that CATSLC/WATLEV semantics require
  authoritative side or crossing arrangement data; that would make the current heuristic insufficient.
- `LiveCdt` has no general point-location or vertex-move API. Extending it is real geometry work, not a
  mechanical consolidation.
- Tension cost is structural: every ODT step performs a batch CDT. Any incremental replacement changes
  when evidence is measured and therefore can change output even if final topology looks similar.
- Public documentation and code comments contain pre-#191/pre-#076 ordering and wall-depth statements.
  Treat this document plus the linked tickets as the current authority until those references are cleaned.
