# 105 — PROBE TRUST: rollup-status of probe window reliability (#103 R1)

- Stage: 4 / validate (probe)
- Module: VALIDATE / PROBE
- Complexity: small
- Status: **completed** (2026-06-25)
- Opened: 2026-06-25 · Completed: 2026-06-25
- Spawned from: 104 (diagnostics spike; spec R1 there)
- Related: 103 (single-point probe `inspect_at`), 100 (inspection package — backport candidate)
- Commits: producer + dedup `ad500a9`; consumer-wiring (print + meta + buildMeshFromChart→stage4) `5b95631`/`3aa5e67`

## Goal

Merge already-collected probe counters into **single honest status "can we trust this window"**
(`coverage = full | partial | weak`) + line `interpretation_status=agent_required`, so cheap agent doesn't
claim shape on inadequate window (off-mesh / all-sliver), without assembling trust from scattered numbers.
Status on **measurement ADEQUACY**, not shape — agent still judges shape.

## How it works

- Pure function `probeTrust(gridValid, gridTotal, measuredEdges, totalEdges, geoSectionsFull)` in
  `src/validate/section_probe.{h,cpp}` — deterministic, numbers only. Returns `ProbeTrust` (counters +
  `ProbeCoverage`).
- `tools/inspect_at.cpp` (consumer): in `writeArtifacts` after `writeSections` counts `gridValid`
  (on-mesh 10×10 nodes), `totalEdges`, `measuredEdges = totalEdges − n_sliver`, flag `geoSectionsFull`
  (did geo-isobaths land), calls `probeTrust`, prints line `trust:` next to raw data and writes 7 fields
  in `meta.txt`.
- Rule (rollup across all window layers):
  - `weak`  — `on-mesh < 60%` **or** all edges sliver (`measuredEdges == 0`): nothing to measure, don't assert shape;
  - `full`  — `on-mesh ≥ 95%` **and** geo-sections landed **and** `measuredEdges/totalEdges ≥ 50%`;
  - `partial` — else (numbers trustworthy with caveat).

## What controls it

Three `constexpr` thresholds in `probeTrust` (in `section_probe.cpp`), all on **window measurability, not shape**:

| Threshold | Value | Meaning |
|---|---|---|
| `kOnMeshWeak`  | 0.60 | below on-mesh node fraction can't trust window |
| `kOnMeshFull`  | 0.95 | above — mesh coverage full |
| `kMeasuredFull`| 0.50 | measurable (non-sliver) edge fraction for `full` |

Signature `probeTrust` (5 args) **locked** by `inspect_at.cpp` call-site — can't change without fixing consumer.

## Gate (synthetic seabed, eyeballed 2026-06-25)

All three statuses achievable and consistent with raw data, deterministically:

| point | on-mesh | measured edges | geo | status |
|---|---|---|---|---|
| (770,360) wall | 100/100 | 24/30 (80%) | full | **full** |
| (566,500) channel | 100/100 | 18/51 (35%) | full | **partial** |
| (8,500) edge | 90/100 | **0/47 (all sliver)** | skipped | **weak** |
| (6,6)/(995,995) corner | 49/100 | 1/1 | skipped | **weak** |

`weak` at (8,500) — exactly target case BANK-1: smoothness unmeasurable, window honestly marked "don't assert shape".

## Test-invariant

`tests/section_probe_test.cpp` → `LL_TEST(probe_trust)`: 5 checks of pure function (Full / Weak<60% /
Weak all-sliver / Partial / Partial-no-geo-sections). Run: `./build/debug/leadline_tests` → `probe_trust [OK]`,
full suite 288/0. Format/cppcheck/lizard green (`args≤5` passes).

## How to diagnose

```
./build/debug/inspect_at --at-world <x> <y> --run-id <id>     # line trust: next to grid+edges
cat build/audit/<id>/probe/x<x>_y<y>/meta.txt                 # fields coverage_status/onmesh_nodes/...
```
Line `trust:` must agree with `region:`/`edges in patch:` of same run. If contradicts (e.g., `full` with
dominant sliver) — bug in threshold/count, fix before done.

## Changed files

- `src/validate/section_probe.{h,cpp}` — `ProbeCoverage`, `ProbeTrust`, `probeTrust` (producer).
- `tools/inspect_at.cpp` — consumer (call + print + meta); wired in `5b95631`/`3aa5e67`.
- `tools/headline_real.cpp` — removed duplicate `buildMeshFromChart` (now in `stage4`); with producer
  this widened HEAD build (call existed, definition didn't).
- `tests/section_probe_test.cpp` — case `probe_trust`.

## Known limitation / possible follow-up (≤1)

`weak` caught only in extremity (`measured==0` or `on-mesh<60%`). Almost-all-sliver window (e.g., (500,500):
2/40 measurable) reads `partial` — defensible (z-grid and sections there complete, only edge layer weak),
but if need to hit "almost-all-sliver" harder — add floor on `measuredFrac` for `weak`. This is **threshold-tweak
(R1.1)**, open only by author decision, not a bug.

## Do NOT do

- Don't classify shape, don't touch `corridor.*`/`feature_label.*`/089.
- Don't pull needle/cap split and min-angle distribution (this is **R2** from #104 — separate task, only if
  insufficient).
- Don't vendor Verdict/CGAL/Triangle.
