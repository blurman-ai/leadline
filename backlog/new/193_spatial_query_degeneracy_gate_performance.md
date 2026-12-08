# 193 — Spatial-query degeneracy makes the Stage-4 headline gate minutes instead of seconds

- Stage: 4 infrastructure
- Module: GEOMORPH / LAND_MASK / INTERPOLATE / VALIDATE
- Complexity: medium-hard — spatial indexing, exact output preservation, real-chart benchmark
- Depends on: —
- Blocks: #191 evidence re-run, #172 headline gate, fast author visual review
- Wave: corrective infrastructure; may run alongside #191 and #141
- Touches: src/geomorph/segment_index.*, src/land_mask.*, src/interpolate/insert_scheduler.*, spatial-index helpers/tests, tools/headline_stage4.cpp only if needed for timing diagnostics, tests/, backlog/glm/spatial_query_193/
- Executor: agent implementation + benchmark evidence
- Filed: 2026-12-08 after author rejected minutes-long headline construction as abnormal

## Goal
Make spatial queries used by real-chart surface construction and confidence evaluation sublinear in practice, so the exact GR3CFQQK Stage-4 headline gate returns in seconds, not minutes. Do not change surface semantics: nearest/inside results, TINs, isobaths, confidence values and exported rows must remain identical unless a pre-existing bug is proven and documented.

## Evidence / why
The author states the whole surface+isobath construction is seconds and preparation should be milliseconds. Two independent hot spots were observed on GR3CFQQK with gdb after enabling ptrace:

1. old `/home/localadm/projects/leadline-191` headline processes spent minutes in
   `ConfidenceField::segment → SegmentIndex::nearestSeg`; the first-level STR packing sorted only by x, producing huge overlapping leaf bboxes and degenerate near-full tree walks;
2. after a local experimental STR packing fix, a fresh canonical headline run still burned CPU in
   `InsertScheduler::validate → pointInLand → boundaryContainsPoint`, a linear scan of large land boundaries per insertion candidate.

A local uncommitted patch in `/home/localadm/projects/leadline-integration-161-180/src/geomorph/segment_index.cpp` improves leaf packing conceptually (sort x, split slices, sort y inside slices) and passes Debug ctest, but it is **not sufficient evidence** and must not be copied blindly. The agent may use, improve, or discard it after measuring.

## Scope
- Audit every spatial hot query on the real GR3CFQQK headline path: nearest segment/point, point-in-land, DEPARE/containment, contour/rung lookup used by insertion validation and confidence.
- Replace linear scans or degenerate tree behaviour with a simple deterministic spatial index. A uniform grid is acceptable and preferred where it is simpler than a clever structure; proper STR/R-tree packing is also acceptable if measured. Exact integer predicates remain mandatory where they are currently required; spatial indexing is an acceleration structure, not a predicate replacement.
- Preserve deterministic tie-breaking and output bytes where semantics are unchanged.
- Add regression tests with adversarial/degenerate geometry: long vertical/horizontal coastlines, many overlapping bboxes, points exactly on boundaries, empty inputs, duplicate segments, ties.
- If any existing result changes, prove whether the old or new result is correct; do not hide semantic changes inside a performance ticket.

## Mandatory measurement (промер)
Use the real chart pair, not only synthetic fixtures:

```sh
./build/release/headline_stage4 --chart data/enc/crossband/GR3CFQQK.chart \
  --truth-chart data/enc/crossband/GR5QQK01.chart \
  --out /tmp/gr3-canonical.rows --label GR3 --surface canonical
```

Measure wall time and CPU time before/after, with the same build type and machine load stated. Also run a smaller fixture/unit benchmark if useful, but the real GR3 number is binding. Archive commands, before/after timings, gdb/perf evidence if used, and output hashes in `backlog/glm/spatial_query_193/REPORT.md`.

## Definition of Done
- [ ] Real GR3CFQQK canonical headline command above completes in seconds rather than minutes; report exact before/after wall/CPU times and machine load.
- [ ] No remaining quadratic/full-scan hot spot dominates the profile; name the next hotspot honestly if one remains.
- [ ] Output rows or a documented semantic subset are byte-identical before/after when semantics are unchanged; if not, every difference is explained and justified.
- [ ] Correctness regression tests pass, including boundary/tie cases.
- [ ] Debug ctest green; scoped lint green.
- [ ] Ticket moved to completed only with the real GR3 measurement recorded; no claim based only on unit fixtures.

## Rules
Work in branch `t/193-spatial-query-degeneracy` (own worktree). Read `AGENTS.md` first; it is the canon. Stay inside Touches unless impossible and report deviations. Do not merge master or other branches; the parent orchestrator integrates centrally. Commit and push on the ticket branch when complete.
