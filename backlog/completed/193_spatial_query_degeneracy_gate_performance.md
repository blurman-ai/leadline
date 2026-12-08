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
- [x] Real GR3CFQQK canonical headline command above completes in seconds rather than minutes; report exact before/after wall/CPU times and machine load.
- [x] No remaining quadratic/full-scan hot spot dominates the profile; name the next hotspot honestly if one remains.
- [x] Output rows or a documented semantic subset are byte-identical before/after when semantics are unchanged; if not, every difference is explained and justified.
- [x] Correctness regression tests pass, including boundary/tie cases.
- [x] Debug ctest green; scoped lint green.
- [x] Ticket moved to completed only with the real GR3 measurement recorded; no claim based only on unit fixtures.

## Rules
Work in branch `t/193-spatial-query-degeneracy` (own worktree). Read `AGENTS.md` first; it is the canon. Stay inside Touches unless impossible and report deviations. Do not merge master or other branches; the parent orchestrator integrates centrally. Commit and push on the ticket branch when complete.


---

## How it works

`SegmentIndex` remains a static deterministic best-first segment tree, but packing no longer sorts only one coordinate. Leaves and upper levels use sort-tile-recursive grouping: x order, vertical slices, y order inside each slice, fixed-capacity groups. Internal children whose bounding-box distance already exceeds the best exact segment distance are not pushed; equality is retained so exact ties still see every candidate. The returned nearest segment therefore remains the same segment as before, with the lowest insertion ordinal winning an exact-distance tie.

`InsertScheduler` keeps the chart land copy it already owned, but now builds one `LandQuery` over it at construction. Candidate validation asks that index instead of scanning every boundary segment on every proposal. `LandQuery` first rejects by per-area bounding boxes; for large boundaries it evaluates only the deterministic y-slab that can contain segments crossing the query ray. Empty inputs, holes, horizontal edges, boundary points, and duplicate segments keep the linear scan's even-odd answer.

No spatial index replaces a geometric predicate. These structures only choose which existing exact/deterministic tests to run. No surface-method, insertion-budget, evidence, height, contouring, or confidence formula changed.

## What controls it

No new runtime parameter was added. Tree capacities remain implementation constants (`kLeafCap`, `kNodeCap`); land y-slab sizing stays inside `LandQuery`. The product CLI and headline commands are unchanged.

Diagnostics are controlled at build time by `-DLEADLINE_PROFILE=ON`: normal builds compile `LL_PROFILE_*` scopes away, while profile builds print the aggregate self/inclusive table to stderr. `headline_stage4` always prints coarse CPU phases to stderr; this diagnostic stream does not affect the rows file.

## What it connects to

- `ConfidenceField` and per-level `LevelLines` use `SegmentIndex::nearest`; they benefit directly from the packing fix.
- Evidence generation and strip-width queries use the same per-rung indexes.
- `InsertScheduler::validate` uses indexed land rejection before spacing, bracket, duplicate, and stale-owner handling.
- `landFaceMask` and isobath invariants continue to use the existing land indexes; this ticket did not create a second land spatial structure.
- `backlog/glm/spatial_query_193/REPORT.md` is the measurement record needed by #191 evidence re-runs and the #172 headline gate.

## Diagnostics

The binding real-chart command completed before in **37 min 05.44 s wall / 2163.89 s user CPU** and after in **18.69 s wall / 18.58 s user CPU** on the lower-load repeat (119x wall, 116x CPU). Repeats under adverse load took 36.50 s and 25.30 s and are reported with load rather than hidden. Before and after rows are whole-file byte-identical, sha256 `7e870235c0ed64ead5f123c5b732f3fe5dff6c63a68cf2502d71030c5601923b`.

The post-fix profile shows the remaining large label honestly: `segment_index.nearest_seg` consumes 77.4% self time because it is called 17.88 million times, at about 0.82 µs per query. That is work volume from full-chart confidence evaluation, not a remaining degenerate full-tree scan. Insertion is secondary: initial census 746.94 ms inclusive, bounded insertion cycle 94.80 ms inclusive, evidence proposals 513.52 ms inclusive, indexed land validation 48.83 ms inclusive, mesh insertion 6.50 ms self.

Tests: `ctest` in Debug is green; scoped `scripts/lint.sh` is green. Regression coverage includes exact ties, duplicate segments, empty/singleton inputs, long vertical/horizontal coastline chains, overlapping long bounding boxes, brute-force nearest-id parity, land holes, horizontal/vertical boundary pieces, boundary probes, duplicate land segments, and empty land input.

No new gate image applies to this infrastructure ticket; the gate evidence is the archived timing report plus byte-identical rows. Full details and exact commands are in `backlog/glm/spatial_query_193/REPORT.md`.
