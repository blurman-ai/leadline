# 192 — Architecture audit 2026-12-08: drift, dead ends and principle violations beyond #191

> **Closed 2026-12-21: items 1 (typed walls, #194/#196/#170/#172), 2 (`leadline_product`/`leadline_lab` split), 5 (`docs/CDT_ENGINES.md`), and 6 (backlog/rules hygiene) are shipped; item 3 audit is in `docs/SURFACE_IDENTITY_AUDIT.md` with service/web payload parity moved to #245; item 4 remains #177.**

- Stage: 4 (cross-cutting)
- Module: CDT_INPUT / INTERPOLATE / GEOMORPH / INGEST / EXPORT / BACKLOG
- Complexity: medium-hard — several independent clean-ups; each item below may become its own ticket
- Depends on: — (item 1 must be coordinated with #191, which touches the same wall code)
- Blocks: trustworthy #170 re-decision, #172 closure, #173 Stage 5
- Wave: corrective, alongside #191
- Touches: src/cdt_input.{h,cpp}, src/densify.cpp, src/geomorph/wall_zdouble.*, tools/enc_to_chart.py, tools/ingest_s57.py, chart format reader/writer, CMakeLists.txt, src/interpolate/, src/geomorph/, web/client/src/section.ts, backlog/, STATUS.md, DECISIONS.md
- Executor: agent; author decisions already recorded in DECISIONS 2026-12-09 (no further author input required)
- Filed: 2026-12-09 (read-only audit of origin/master 1adc172 + t/191 d9adff9 against BRIEF.md and AGENTS.md)

## Goal
Stop the project turning into an uncontrolled set of patches and caveats: fix the structural problems found
by the audit, so that what the product computes, what the viewer shows and what the rules say are one thing.
#191 owns the derivative-height drift; this ticket owns everything else the audit found.

## Findings (evidence)

1. **`WALL` conflates coastline and quay, and carries a stub depth.** `tools/enc_to_chart.py` writes `COALNE`
   as `WALL` (on the real ENC corpus nearly all walls are coastline); quays (`SLCONS`) exist only in
   `tools/ingest_s57.py`. `cdtInputFromChart` gives wall nodes depth `0.0`, and every caller must remember
   `resolveWallNodeDepth` (copy the nearest non-wall neighbour depth). Of ~41 callers about half do not.
   `tension` did not until #191 `0545216`; so #158–#170 tension evidence was measured on stubs. Since that
   commit `tension` copies neighbour depth into coastline nodes, while only `wall_zdouble` (stage4 CLI,
   viewer) puts coastline at 0 (#107 step 1, `f6310bc`). `cdt_input.cpp` says "094 TEMPORARILY DISABLED"
   above code labelled "EXPERIMENT wall-ON", unchanged since 2026-06-24. Two-z walls (BRIEF §6 Stage 2)
   reach only stage4/viewer, not `densify`. Author decision: DECISIONS 2026-12-09 "Wall types".
2. **BRIEF Stage-4 core never reached the product.** Flow direction, thalwegs, curvature, ANUDEM-style carving,
   anisotropic interpolation and the DEPARE-gap rule are not on the `densify` path; base tickets 024 (slope),
   025 (curvature), 032 (DEPARE gap) sit in `new/` since June. 26 `.cpp` files (~7.2k lines) are unreachable
   from any product binary (incl. `coons`, `nielson`, `carve`, `sliver` 755, `sounding_constraint` 565,
   `point_probe` 668, `profile_chain` 570). #163 split only the CLIs: `leadline_core` still links everything.
3. **What is shown is not what is computed.** Isobaths are sliced from the TIN (P1); display/export uses
   Clough–Tocher in analytic viewer/stage4 paths; the web client re-interpolates sections itself in
   TypeScript (`web/client/src/section.ts`: barycentric P1 over transported triangles; grids are first
   triangulated client-side — the bilinear helper is currently dead code). Multiple surfaces coexist under
   product-adjacent names — the same class of error as #191.
4. **Real-chart ingest logic lives in Python.** `tools/enc_to_chart.py` (247 lines) decides feature semantics
   (COALNE → WALL) and the coordinate transform; AGENTS.md allows Python for plotting only. The integer
   anisotropic rescale is the "fake projection" of open #134. #177 (C++ ingest) is the planned fix.
5. **Three Delaunay engines in one file.** `src/cdt.cpp` (1264 lines) holds `Builder` (Bowyer–Watson),
   `IncrementalDelaunay` and `LiveCdt`; `tension` builds its own dense ODT TIN. The `delaunayConstrained`
   hang along the hull is still open since July — tracked separately in #141.
6. **Default promoted on noise; shape objective not met** (already recorded in #191 / DECISIONS 2026-12-08):
   `canonical` = coplanar `CoarseFace` + `FlatEar`; `sched / coarseonly = 1.0006`.
7. **Process leaks.** `wip/` holds 13 tickets against the ≤3 limit (#168 closed with moves "pending author");
   #163/#170/#172 were merged but sit in `new/` with unmet DoD; several tickets wait on "author decisions"
   that the domain already answers (#107 step 2 stalled 2026-06-26 → 2026-12-08). `DECISIONS.md` is ~2000
   lines and its 2026-06-22 "v2-relax" (originals may move ≤1 cell) contradicts BRIEF §1, which wins per
   AGENTS.md. AGENTS.md still lists "planned modules ingest/walls/contour/routing" that do not match `src/`.
8. **Scope pivot without a decision.** LAUNCH 2026-12-08 made the web product "for external users" (#181–#187)
   with no DECISIONS entry. Author froze it 2026-12-09.
9. **Leftovers.** Branch `bb/156-phase2` (4 commits, ticket closed negative) and ~25 per-ticket worktrees
   `~/projects/leadline-1NN` for merged tickets on the author's machine.

What is fine (keep it so): exact integer predicates, no `long double`/epsilon in geometric predicates, no depth
raster in the pipeline, no snap rounding outside synthetic fabrication, deterministic ordering (`std::map` where
iteration matters).

## Scope
1. **Typed walls (with #191 owner, before more wall work there).** Chart format carries the wall type (or the
   dry-side height); `enc_to_chart.py`/`ingest_s57.py` write it from COALNE/SLCONS; coastline dry side 0 m,
   quay top from `HEIGHT`/`VERLEN` (default 3 m only if absent). Replace the stub-depth + "remember to resolve"
   protocol with a single resolution inside input assembly, so no caller can see an unresolved wall. Remove
   the stale "TEMPORARILY DISABLED" comment. Make every surface path (naive, canonical, strip, tension,
   viewer worker) honour it. Re-run the #170 tension evidence afterwards.
2. **Product vs lab boundary.** Split `leadline_core` into a product library and a lab library; move the
   unreachable modules to the lab library or delete the ones with a closed negative verdict (history keeps
   them). Decide per module with a one-line verdict in the ticket.
3. **One surface, one name.** Display, export and web sections read the same product surface the isobaths are
   sliced from, or are labelled as a different surface in the UI and payload. Web client stops re-interpolating
   on its own (#178 payload parity) — when web unfreezes.
4. **Ingest to C++** stays #177; meanwhile no new semantics in Python ingesters beyond item 1.
5. **CDT consolidation plan:** document which engine serves which path. The `delaunayConstrained`
   hang is its own ticket, #141 (two reproducers, termination guard) — not part of this one.
6. **Backlog/rules hygiene (agent decides, per DECISIONS 2026-12-09):** apply the #168 moves so `wip/` ≤ 3;
   move merged tickets out of `new/` with their verdicts; settle #163's target; reconcile "v2-relax" with BRIEF
   (BRIEF wins unless the author amends BRIEF); fix the stale module list in AGENTS.md; document the exact
   pending `bb/156-phase2` deletion for author/orchestrator confirmation instead of deleting it here.
7. Every finished item: STATUS.md delta + DECISIONS entry where a rule changed.

## Definition of Done
- [ ] No code path can read an unresolved wall depth; coastline nodes are at 0 m in every surface (test on a
      real ENC chart: count of coastline nodes with depth ≠ 0 is 0; printed by the tool, not inferred).
- [ ] Wall type is in the chart format and written by both ingesters; a quay fixture gets its top height.
- [ ] Tension corpus re-run after item 1; #170 report states the delta against the stub-era numbers.
- [x] `leadline` product binary links only product modules; each formerly unreachable module has a verdict
      (lab / deleted) in this file (item 2, 2026-12-09).
- [ ] Display/export/web-section surface identity is either equal to the sliced surface or explicitly labelled.
- [ ] `ls backlog/wip | wc -l` ≤ 3; no merged ticket left in `new/`; "v2-relax" reconciled with BRIEF.
      2026-12-09 evidence: WIP count is 2 (#191/#194), v2-relax is reconciled in DECISIONS/AGENTS/ROADMAP,
      and #163 is completed; the literal no-merged-ticket clause remains unmet because open #170/#172 stay
      requeued in `new/` with their author gates unchanged.
- [ ] Debug ctest green; scoped lint green; GitHub CI green on the merge.

## Rules
Work in branches `t/192-<item>-*`, one item per branch where items do not share files; item 1 coordinates with
the #191 owner. Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.
Questions to the author only under AGENTS.md "What to ask the author".

## Item 2 module verdicts (2026-12-09)

Boundary evidence: a pre-split linker map showed 28 `leadline_core` compilation units that were never extracted
into either product binary (`leadline` or `leadline_service_worker`). Those units now form `leadline_lab`;
product binaries link only `leadline_product`, while tests and lab executables link `leadline_lab`. No module was
deleted: even the closed-negative comparators below are still live lab evidence through gates/tests, and this item
does not retire diagnostics.

| module | verdict |
|---|---|
| `seabed_verif` | lab — fabricated verification scene and sounding layout; used by verification gates/scoreboards, never by product ingest. |
| `sounding_sample` | lab — legacy regular-grid sampler has only test callers; the shared `Sounding` type stays in its header in this build-only change. |
| `preprocess/contour_collapse` | lab — input-collapse experiment for insertion demos and archived sliver probes, not product ingest. |
| `export/glb_writer` | lab — mesh writer currently exercised by writer tests only; no product export calls it. |
| `export/fgb_writer` | lab — isobath FlatGeobuf writer currently test-only; product gallery/viewer exports do not call it. |
| `geomorph/flow_accum` | lab — Priority-Flood research layer used by flow/channel instruments, not by `densify`. |
| `geomorph/channel_init` | lab — slope-area channel-initiation experiment consumed only by lab/test instrumentation. |
| `interpolate/nielson` | lab — C1 interpolation comparator kept for method-comparison gates/tests; not a selected product surface. |
| `interpolate/coons` | lab — closed-negative #043 comparator retained with its gate/test as evidence, not product. |
| `interpolate/ddt` | lab — data-dependent topology experiment with dedicated gates/truth harness, not `densify` topology. |
| `validate/lab_scene` | lab — shared fabricated-scene loader for measurement tools. |
| `validate/label_components` | lab — inspection/classifier diagnostics; no product surface decision. |
| `validate/geometry_check` | lab — geometry-inspection harness helper, not the product validation path. |
| `validate/point_probe` | lab — live point-insertion microscope (#122/#139), explicitly diagnostic. |
| `validate/scoreboard` | lab — estimator comparison scoreboard, not product output. |
| `validate/face_set` | lab — polyline face-set measurement primitive for #140/#142/#143. |
| `validate/profile_chain` | lab — cross-profile recognizer chain builder for channel laboratories. |
| `validate/geometry_inspection_case` | lab — case selection for #100 inspection packages. |
| `validate/geometry_inspection_export` | lab — #100 inspection-package writer. |
| `validate/geometry_profile` | lab — profile descriptor for inspection/probe diagnostics. |
| `geomorph/feature_coherence` | lab — classifier-coherence research patch still discussed in #108/#113; no production classifier path. |
| `geomorph/contour_morph` | lab — lines-first construction instrument; #156 is negative for promotion, but the instrument remains measurable. |
| `geomorph/sounding_constraint` | lab — lines-first/strip sounding-fusion instrument; #156 explicitly keeps its parameters lab-only. |
| `geomorph/carve` | lab — ANUDEM carving prototype/gate; not wired into `densify`. |
| `geomorph/sliver` | lab — sliver detection/refinement experiment retained for diagnostics and demos, not production refinement. |
| `validate/surface_diag` | lab — fold/crease surface diagnostic used by audit tools/tests. |
| `validate/section_probe` | lab — probe-window trust diagnostic for `inspect_at`/section work. |
| `validate/kink_audit` | lab — elastic-kink measurement harness. |

## Item 3 audit evidence (2026-12-09)

Audit-only branch `t/192-surface-identity-audit`; the item-3 DoD is deliberately still unchecked. The full
matrix and recommended implementation slices are in `docs/SURFACE_IDENTITY_AUDIT.md`.

- The product `.iso` export and the `/runs` service scene are the clean paths: each uses one `SurfaceBuild`
  object, slices that same TIN, and serializes a topological copy of the same mesh/isobath result. The gateway
  stores and serves the nested scene byte-for-byte, but scene JSON currently writes precision-12 floating-point
  values rather than round-trip precision. The tension worker uses the documented prepare/solve split of the same
  tension algorithm, but bypasses `buildSurface` and drops some metadata (`heightEvidence`, tension stats,
  ISO confidence state); geometry parity is contractual rather than directly regression-tested.
- The web client renders the transported TIN triangles without reconstructing topology, and GeoJSON copies
  transported `synthetic/isobaths` without re-slicing. Its dynamic depth slice and cross-section nevertheless
  recompute intersections/samples in TypeScript: same continuous P1 mesh in ordinary cases, but not the C++
  grid-coordinate implementation/edge-case treatment and not byte-identical in degenerate cases.
- The largest concrete label mismatch is the static chart viewer strip scene: the code comments called
  `surface/strip-tin` the product TIN, but it is built through default-parameter strip code and a mesh
  rebuild, while registry strip sets shallow-only and DEPARE clamps; `contours/strip-densified` is a uniform
  unmasked re-slice, not the adaptive/masked `.iso` output. Frozen-default `canonical` is absent from the static viewer/gallery scenes altogether.
- Clough-Tocher is confined to analytic/diagnostic display-field paths (`stage4`, VTK, static geomorph
  field). Those paths mostly carry `geomorph` names, but stale comments called the dense field a product
  display/export surface. This branch makes only factual comment/header corrections in
  `src/cli/display_mesh.cpp`, `src/cli/strip_scene.cpp`, `src/export/viewer_data.cpp`, and
  `tools/viewer/viewer.js`; no geometry, behavior, payload schema, UX, default, or product rename changed.
- Deferred decisions/implementation: service parity hardening, a registry-built product layer in the legacy
  viewer, estimator-field labelling, and post-Stage-5 web provenance/server-authored exports.

## Item 5 audit evidence (2026-12-09)

Documentation-only branch `t/192-cdt-consolidation-plan`. The deliverable is
[docs/CDT_ENGINES.md](../../docs/CDT_ENGINES.md), linked from the Stage-2 CDT section of `docs/PIPELINE.md`.
No geometry, CMake, source behavior, crossing-repair semantics, arrangement support, default, or #194 author
decision changed.

- The document separates current fact from recommended plan. It identifies the batch Bowyer–Watson builder,
  batch Anglada constraint insertion, test-only `IncrementalDelaunay`, and live constrained `LiveCdt`; it also
  corrects the audit shorthand by showing that `tension` reuses batch `delaunayConstrained` rather than owning a
  separate triangulation algorithm.
- It maps naive/canonical/strip/tension, service, stage4/viewer, CLI diagnostic, and lab/test paths to their
  actual construction mechanism; records caller invariants; locates constraint insertion, strip walking, wall
  handling, spatial indexes, and termination guards; and names concrete duplication/divergence, including
  copied mesh-assembly wrappers in the service worker and `viewer-export-chart`.
- The recommended order is explicitly post-#194: pin behavior, implement the author's crossing decision upstream
  of the mesh core, then unify full-mesh construction and internal topology bookkeeping without changing strip
  simultaneous-pass semantics, tension ODT rebuild semantics, DDT/lab operators, or diagnostic probes.
- Validation on the branch: markdown relative links pass, `git diff --check` passes, all 98 numeric source
  references in the document resolve to existing files/ranges, and a 63-anchor function/call-chain grep audit
  has zero mismatches.

## Item 6 hygiene evidence (2026-12-09)

Applied under the author-delegated engineering judgment in DECISIONS 2026-12-09; no geometry/product semantics
were changed.

- #168 moves applied: 083, 096, 103, 108, 111, 113, 117, 120, 122, 123, 132 and 140 moved to `completed/`
  with verdict notes; 092 and 107 parked in `future/`; 126 and 139 requeued in `new/` with re-measured
  estimates. `backlog/backlog_review.md` carries the application record.
- Final WIP count is 2: #191 and #194. They are placed in `wip/` because their implementation/classification
  evidence is merged and their next action is an active author gate. #170/#172 were not closed and their pending
  author gates were not altered; they remain requeued in `new/` because their usable evidence is downstream of
  #191/#194 and the post-wall corpus refresh. This is why the literal "no merged ticket left in `new/`" clause
  remains unchecked rather than being cosmetically satisfied.
- #163 moved to `completed/`. The original ≥3× target is still recorded as missed; DECISIONS accepts the
  measured 1.50× result as the revised terminal engineering target because the post-split build is already
  CPU-saturated (184.1 s edge time, 46.0 s theoretical four-job minimum, 47.0 s observed).
- v2-relax reconciliation: DECISIONS now states that the 2026-06-22 relaxation did not amend BRIEF and is not
  operative permission to move original chart vertices/edges while BRIEF is unchanged. AGENTS.md and
  docs/ROADMAP.md were aligned, and #194's open decision matrix no longer treats snap-rounding as currently
  licensed. BRIEF's normative text was not amended.
- AGENTS.md's stale planned-module inventory now describes the post-#163/#192 `leadline_product` /
  `leadline_lab` layout and explicitly leaves routing as future Stage-5 work.
- Branch deletion remains pending. Local branch `bb/156-phase2` has four unmerged commits and is checked out at
  `/home/localadm/projects/leadline-156b`; no remote branch exists. The worktree also has untracked `data/`.
  Recommended author/orchestrator action after inspecting/removing or preserving that untracked data:
  `git worktree remove /home/localadm/projects/leadline-156b && git branch -D bb/156-phase2`. Not executed here
  because branch/worktree deletion is destructive and requires explicit confirmation.
