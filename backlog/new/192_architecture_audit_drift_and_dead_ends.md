# 192 — Architecture audit 2026-12-08: drift, dead ends and principle violations beyond #191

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
   Clough–Tocher; the web client re-interpolates sections itself in TypeScript (`web/client/src/section.ts`:
   barycentric P1 + bilinear on grids). Three surfaces under one name — the same class of error as #191.
4. **Real-chart ingest logic lives in Python.** `tools/enc_to_chart.py` (247 lines) decides feature semantics
   (COALNE → WALL) and the coordinate transform; AGENTS.md allows Python for plotting only. The integer
   anisotropic rescale is the "fake projection" of open #134. #177 (C++ ingest) is the planned fix.
5. **Three Delaunay engines in one file.** `src/cdt.cpp` (1264 lines) holds `Builder` (Bowyer–Watson),
   `IncrementalDelaunay` and `LiveCdt`; `tension` builds its own dense ODT TIN. The `delaunayConstrained`
   hang along a scalloped hull (STATUS 2026-12-03) is still open.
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
5. **CDT consolidation plan:** document which engine serves which path; fix or isolate the
   `delaunayConstrained` hang with a reproducer test.
6. **Backlog/rules hygiene (agent decides, per DECISIONS 2026-12-09):** apply the #168 moves so `wip/` ≤ 3;
   move merged tickets out of `new/` with their verdicts; settle #163's target; reconcile "v2-relax" with BRIEF
   (BRIEF wins unless the author amends BRIEF); fix the stale module list in AGENTS.md; delete `bb/156-phase2`.
7. Every finished item: STATUS.md delta + DECISIONS entry where a rule changed.

## Definition of Done
- [ ] No code path can read an unresolved wall depth; coastline nodes are at 0 m in every surface (test on a
      real ENC chart: count of coastline nodes with depth ≠ 0 is 0; printed by the tool, not inferred).
- [ ] Wall type is in the chart format and written by both ingesters; a quay fixture gets its top height.
- [ ] Tension corpus re-run after item 1; #170 report states the delta against the stub-era numbers.
- [ ] `leadline` product binary links only product modules; each formerly unreachable module has a verdict
      (lab / deleted) in this file.
- [ ] Display/export/web-section surface identity is either equal to the sliced surface or explicitly labelled.
- [ ] `delaunayConstrained` hang has a reproducer test (fixed or isolated with a precise blocker).
- [ ] `ls backlog/wip | wc -l` ≤ 3; no merged ticket left in `new/`; "v2-relax" reconciled with BRIEF.
- [ ] Debug ctest green; scoped lint green; GitHub CI green on the merge.

## Rules
Work in branches `t/192-<item>-*`, one item per branch where items do not share files; item 1 coordinates with
the #191 owner. Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.
Questions to the author only under AGENTS.md "What to ask the author".
