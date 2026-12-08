# #193 spatial-query degeneracy — measurement report

Date: 2026-12-08. Machine: 20-logical-CPU Intel Core i5-14500HX, 30 GiB RAM, Linux 7.0.0-44-generic x86_64. Build: GCC 15.2.0, Release unless marked otherwise.

## Binding command

```sh
./build/release/headline_stage4 --chart data/enc/crossband/GR3CFQQK.chart \
  --truth-chart data/enc/crossband/GR5QQK01.chart \
  --out /tmp/gr3-canonical.rows --label GR3 --surface canonical
```

The machine was not idle. During the baseline, two older `leadline-191` headline processes initially consumed one core each; they later exited. Other desktop/build work was present. Load is stated with every timing below, so the numbers are not represented as clean-machine timings.

## Before/after result

| run | start loadavg | wall | user CPU | sys CPU | result |
|---|---:|---:|---:|---:|---|
| before, unmodified binary | 5.83 / 5.25 / 4.94 | 37 min 05.44 s | 2163.89 s | 0.39 s | sha256 `7e870235c0ed64ead5f123c5b732f3fe5dff6c63a68cf2502d71030c5601923b` |
| after, final tree | 10.86 / 7.39 / 5.97 | 36.50 s | 33.77 s | 0.14 s | sha256 `7e870235c0ed64ead5f123c5b732f3fe5dff6c63a68cf2502d71030c5601923b` |
| after, final diagnostic tree | 17.87 / 14.49 / 10.76 | 25.30 s | 23.25 s | 0.11 s | same sha256 |
| after, lower-load repeat | 6.03 / 5.71 / 5.22 | 18.69 s | 18.58 s | 0.07 s | same sha256 |
| after, first fixed-tree measurement | 4.83 / 4.94 / 4.87 | 18.07 s | 18.01 s | 0.06 s | same sha256 |

The high-load final repeat is still seconds, but its CPU time is inflated by concurrent CPU/memory traffic. The lower-load repeat is the better steady-state measurement of the same output-producing algorithm; both are reported rather than selecting only the favourable one.

Phase timing of the after run at loadavg 6.03:

```text
load+window       0.2 s CPU
naive-surface     8.8 s CPU
product-surface   9.1 s CPU
confidence-field  0.1 s CPU
emit-plan+truth   0.3 s CPU
```

Phase timing of the before run:

```text
load+window       0.2 s CPU
naive-surface     1007.1 s CPU
product-surface   1155.4 s CPU
confidence-field  0.4 s CPU
emit-plan+truth   0.8 s CPU
```

Against the lower-load after repeat this is a 119x wall-clock reduction (2225.44 s → 18.69 s) and a 116x user-CPU reduction (2163.89 s → 18.58 s). Even the deliberately reported high-load after repeat remains a 61x wall-clock reduction.

## Output preservation

The before and after output files are byte-identical as whole files, not merely on a selected semantic subset:

```text
sha256(/tmp/gr3-canonical.rows)       = 7e870235c0ed64ead5f123c5b732f3fe5dff6c63a68cf2502d71030c5601923b
sha256(/tmp/gr3-after-firstfix.rows) = 7e870235c0ed64ead5f123c5b732f3fe5dff6c63a68cf2502d71030c5601923b
sha256(/tmp/gr3-after.rows)          = 7e870235c0ed64ead5f123c5b732f3fe5dff6c63a68cf2502d71030c5601923b
sha256(/tmp/gr3-final.rows)          = 7e870235c0ed64ead5f123c5b732f3fe5dff6c63a68cf2502d71030c5601923b
sha256(/tmp/gr3-final2.rows)         = 7e870235c0ed64ead5f123c5b732f3fe5dff6c63a68cf2502d71030c5601923b
```

The output statistics remained:

```text
source_segments 1428, source_soundings 62,
naive_segments 16232, product_segments 16443, truth_segments 74049,
profile_rows 177, naive_nodes 70165, product_nodes 71189,
product_detail inserted 1024 (coarse 823, ears 201),
confidence_mean 0.78065443, confidence_min 2.8567601e-05,
confidence_low_fraction 0.13774859
```

## Diagnosis evidence

### gdb before

With ptrace enabled manually, the unmodified baseline process was repeatedly inside:

```text
attachIsoConfidence
→ ConfidenceField::segment
→ SegmentIndex::nearest
→ SegmentIndex::nearestSeg
→ popMinHeap / pushChildren
```

This happened during the naive surface build, before canonical product construction. A later sample after 16 minutes was still in the same naive-surface confidence path.

`perf record` was attempted but the kernel refused perf-event access under the local `perf_event_paranoid` setting; `/tmp/perf-193-firstfix.data` was zero bytes. The internal scoped profiler and gdb stack samples were used instead.

### Post-fix scoped profile

Command: same GR3 command, binary from `build/profile` (`Release + LEADLINE_PROFILE=ON`). Wall 18.97 s, user CPU 18.90 s, loadavg 6.15 / 5.29 / 5.00. Rows below the `META` line are byte-identical to the non-profile output.

```text
=== leadline profile (self time) ===
   self_ms       %    calls    incl_ms  label
  14650.86   77.4% 17882572   14650.86  segment_index.nearest_seg
    838.95    4.4%        1    9638.26  headline.product_surface
    755.67    4.0%        1    8646.99  headline.naive_surface
    734.55    3.9%        3     734.55  delaunayConstrained
    646.57    3.4%  1944878     646.57  land_query.contains
    315.72    1.7%        1     316.25  headline.emit_profile_rows
    237.67    1.3%        3     840.27  land_face_mask.build
    185.77    1.0%   243245     513.52  insert_scheduler.evidence_propose
    166.71    0.9%    70089     166.71  insert_scheduler.validate_spacing
    133.13    0.7%        1     133.13  headline.emit_isobath_rows
     78.42    0.4%       27      78.42  segment_index.build
     69.99    0.4%        1     144.29  headline.load_truth
     39.34    0.2%    73313     254.88  insert_scheduler.validate
     31.85    0.2%    72337     282.10  insert_scheduler.admit
     17.83    0.1%   156685     813.44  insert_scheduler.generate
     12.98    0.1%        1     746.94  insert_scheduler.initial_census
      6.50    0.0%     1024       6.50  insert_scheduler.mesh_insert
      5.43    0.0%        1      58.49  headline.confidence_field_build
      3.94    0.0%    73313      48.83  insert_scheduler.validate_land
      2.22    0.0%     1024      81.70  insert_scheduler.repair
      1.35    0.0%        4       1.35  land_query.build
      0.90    0.0%     1024      90.33  insert_scheduler.insert
      0.87    0.0%     1024       4.29  insert_scheduler.next
      0.19    0.0%        1      94.80  insert_scheduler.run
```

Interpretation:

- `segment_index.nearest_seg` is still the largest self-time label, but no longer because each query walks most of a degenerate tree. It is called 17.88 million times; mean self cost is about 0.82 µs per query. The dominant cost is now the volume of confidence evaluations over the full chart, not quadratic tree descent.
- The insertion census and cycle are not the main cost. Initial evidence census costs 746.94 ms inclusive; the bounded insertion cycle (`insert_scheduler.run`) costs 94.80 ms inclusive. Evidence proposals cost 513.52 ms inclusive across generation/regeneration; spacing validation costs 166.71 ms self; indexed land validation costs 48.83 ms inclusive; actual mesh insertion costs 6.50 ms self.
- Most `land_query.contains` calls come from face-mask construction and isobath/validation paths, not from insertion candidate validation. The scheduler accounts for only 73,313 validation calls.
- `delaunayConstrained` (734.55 ms over three builds) and export/probe emission are visible but secondary.

## Changes made

1. `SegmentIndex` now uses deterministic sort-tile-recursive grouping for leaves and upper nodes: sort by centre x, cut vertical slices, sort each slice by centre y, then cut fixed-capacity groups. Internal-node children that cannot beat the current nearest distance are not pushed. Tie semantics remain exact: distance equality (`<=`) is retained and equal-distance leaf candidates resolve to the lowest original segment ordinal.
2. `InsertScheduler` now owns a copy of the chart land polygons plus a `LandQuery` built once. Candidate validation uses that existing acceleration structure instead of rescanning every boundary segment. `LandQuery` itself already combined per-area bounding boxes with deterministic y-slab partitioning for large boundaries.
3. Permanent diagnostic-only timing was left in place: ordinary Release builds compile `LL_PROFILE_*` scopes away; `-DLEADLINE_PROFILE=ON` reports the phase/insertion table above. `headline_stage4` prints coarse CPU phases unconditionally on stderr; rows on stdout/file output are unchanged.

No pipeline geometry logic moved to Python. No floating-point geometric predicate replaced an exact integer predicate. The spatial indexes are lookup accelerators only.

## Spatial-query audit

| path | result |
|---|---|
| confidence → `SegmentIndex::nearestSeg` | degenerate STR packing fixed; remaining cost is query volume over the full chart |
| insertion validation → point-in-land | linear per-candidate land scan replaced by existing indexed `LandQuery` |
| insertion spacing | already grid indexed; now visible in profile and secondary |
| contour/rung lookup in evidence generation | already uses per-level `SegmentIndex`; benefits from the same packing fix |
| DEPARE containment | already banded/indexed through `DepareIndex`; no dominant full scan observed |
| land face masks | already use the land segment grid plus `LandQuery`; visible but not dominant |

## Regression evidence

Added or extended tests:

- `segment_index_nearest_id_keeps_lowest_index_on_exact_ties`
- `segment_index_degenerate_coastline_soup_matches_bruteforce_ids`
- existing brute-force, determinism, empty/singleton, crossing, root-descent and `nearestWithId` tests
- `land_query_matches_linear_scan_on_boundaries_holes_and_duplicate_segments`
- `insert_scheduler_uses_indexed_land_rejection`

Validation already run:

```text
(cd build/debug && ctest --output-on-failure)
100% tests passed, 0 tests failed out of 2; leadline_tests 119.81 s, gallery_profile_parity 0.08 s

scripts/lint.sh src/geomorph/segment_index.cpp src/geomorph/segment_index.h \
  src/interpolate/insert_scheduler.cpp src/interpolate/insert_scheduler.h src/land_mask.cpp \
  tests/insert_scheduler_test.cpp tests/segment_index_test.cpp tools/headline_stage4.cpp
format OK, cppcheck OK, lizard OK

archcheck --duplication src
exit 0; report contains pre-existing duplication candidates, no new blocker identified
```

## Remaining hotspot

The next performance question is algorithmic work volume, not spatial-index degeneracy: confidence is evaluated across the full chart even though this headline diagnostic emits only the display window. Reducing or lazily scoping that work would require a separate semantics/API decision and is outside this ticket. Within the current required output semantics, no remaining quadratic or full-scan spatial query dominates the profile.
