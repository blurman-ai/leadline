# #170 — tension_surface promotion gate, post-#192 typed-wall corpus

Audience: the author deciding whether `tension` becomes the product default in `#172`.

## Result

`AUTHORITATIVE POST-WALL VERDICT: BLOCKED BY TYPED-INPUT GEOMETRY, NOT BY A TENSION SCORE.`

The regenerated typed-wall corpus is the correct post-#192 input basis, but it does not produce a complete
frozen verdict. AU439145 now ingests real `SLCONS` quays as hard constraints. At least one quay crosses a
coastline constraint, and the current constrained CDT correctly rejects crossing constraints. Every AU439145
cell therefore fails before surface construction. Because AU439145 is part of the frozen seven-chart
hold-out, there is no authoritative shape CI or promote/keep/reject evidence row to hand to the author yet.

This is a semantic input/architecture failure exposed by #192, not a tension failure and not something this
ticket smooths over by silently falling back to legacy untyped charts.

## Typed input regeneration

The frozen shared inputs under `data/enc/crossband/` were not modified. They are legacy untyped (`WALL n`)
and are now compatibility/control inputs only. The authoritative inputs were regenerated from the existing
raw S-57 cells into the worktree-local real directory `data-local/crossband_typed/` with the current
ingester:

```sh
OGR_S57_OPTIONS="SPLIT_MULTIPOINT=ON,ADD_SOUNDG_DEPTH=ON" \
  /tmp/enc_venv_314/bin/python tools/enc_to_chart.py \
  data/enc/crossband/CELL.000 data-local/crossband_typed/CELL.chart
```

All 24 required raw `.000` files are present; no frozen pair fell back to a legacy chart. Conversion used
`pyogrio 0.13.0` with `geopandas` in a temporary venv because the older `/tmp/enc_venv` referenced by the
ENC study no longer exists. All 24 conversions exited 0 with `collapsed=0`.

Provenance:

- [typed_input_conversion_post192.tsv](typed_input_conversion_post192.tsv) — raw/chart sizes and SHA-256,
  coastline/quay line counts, collapse count for every cell;
- [slcons_post192_audit.tsv](slcons_post192_audit.tsv) — raw S-57 `SLCONS` row counts and CATSLC 4/5/6
  counts;
- [quay_heights_post192.tsv](quay_heights_post192.tsv) — ingested quay heights;
- [wall_overlap_post192.tsv](wall_overlap_post192.tsv) — assembled wall-node and overlap counts on the
  seven coarse charts.

After stripping only the `WALL` blocks, all 24 regenerated charts are byte-identical to the frozen legacy
charts. Therefore the frozen contour/sounding/DEPARE input and the fixed review windows are unchanged; the
post-wall delta is exactly wall typing plus newly ingested `SLCONS` lines.

Every ingested quay in the frozen corpus uses the default 3 m top height because the retained source rows
have neither `HEIGHT` nor `VERLEN`. Examples: AU439145 64/64 quays at 3 m, US3EC08M 320/320 at 3 m,
JP44MONC 26/26 at 3 m, JP34NC8G 1/1 at 3 m.

## Wall-semantics delta

Two different post-#192 effects must not be conflated:

1. **New SLCONS hard constraints.** Typed ingest adds quay lines that were absent from the legacy frozen
   charts. On coarse charts this adds original nodes: JP34NC8G +14, AU439145 +198, US3EC08M +855,
   JP44MONC +135. GR3CFQQK, GR4APP12, and NO3B1208 ingest no CATSLC 4/5/6 quays on the coarse side.
2. **Coastline ownership/zeroing at shared vertices.** Post-#192 input assembly marks a coordinate shared
   by a wall and a sounding/contour as a wall node. Pre-#192 those overlaps could remain non-wall and keep
   positive water depths even though the wall constraint existed. This affects charts with zero quays too:
   GR4APP12 has 915 overlaps with positive source depths, GR3CFQQK 465, NO3B1208 41.

Assembled wall evidence on coarse charts:

| coarse chart | coastline lines | quay lines | wall nodes | negative-depth wall nodes | overlap vertices | overlap positive-depth vertices |
|---|---:|---:|---:|---:|---:|---:|
| JP34NC8G | 445 | 1 | 26986 | 16 | 222 | 185 |
| GR3CFQQK | 366 | 0 | 16000 | 0 | 465 | 465 |
| GR4APP12 | 303 | 0 | 14711 | 0 | 915 | 915 |
| AU439145 | 311 | 64 | 37392 | 239 | 82 | 24 |
| US3EC08M | 525 | 320 | 144242 | 1099 | 83 | 3 |
| NO3B1208 | 532 | 0 | 45795 | 0 | 41 | 41 |
| JP44MONC | 179 | 26 | 3366 | 140 | 68 | 15 |

Negative depths are the positive-up 3 m quay tops represented in the positive-down depth field. No positive
water-depth wall node remains in the typed input assembly.

## AU439145 crossing failure

`tools/crossing_audit` on the typed AU439145 input reports 27 crossing constraint pairs: 24 contour/wall
and 3 wall/wall. The other six coarse charts report zero crossings. Detailed output:
[AU439145_typed_crossing_audit.log](AU439145_typed_crossing_audit.log); summary:
[typed_crossing_summary.tsv](typed_crossing_summary.tsv).

The first hard failure is explicit and reproducible:

```text
delaunayConstrained: crossing constraints unsupported (v1, single chart)
inserting: wall v279622(50004756,146577160)-v279623(50323716,146541809)
crosses:   wall v262451(50288598,146431570)-v262452(50311476,146547536)
```

The inserting segment is typed `QUAY` record index 315, height 3 m; the crossed segment is typed
`COASTLINE` record index 251. All four variants fail identically because all surfaces share the same
constrained base input. This is not a runtime flake. It means typed ingest can manufacture mutually
crossing hard constraints from independently generalized published chart features; the current pipeline
has no exact intersection/splitting semantics for them. Repair belongs outside #170.

Because the failure occurs before surface construction, AU439145 has no post-wall surface cost or shape
row. Its failure wall time is only the time needed to reach the CDT exception, not a surface-build cost.

## Harness and comparability

The frozen benchmark harness and spellings are unchanged. The authoritative run uses:

```sh
OUT=backlog/glm/tension_gate/corpus170_post192 \
DATA=data-local/crossband_typed \
JOBS=3 CAP_MB=6000 \
bash backlog/glm/tension_gate/corpus_170.sh
```

Variants:

| variant | exact bench spelling | post-wall meaning |
|---|---|---|
| naive | `--variant naive` | no insertion baseline over typed input |
| canonical | `--variant canonical` | product default over typed input |
| coarseonly | `--variant canonical --sched-coarse-only` | coarse-topology-source control over typed input; still tension-solved |
| tension | `--variant tension --tension-navier-contours --tension-adaptive-power --tension-fc-normal 4.0 --tension-curv-gain -0.5 --tension-aniso 1.0` | dense ODT topology plus tensioned height solve |

Every scoring cell uses `--densify-max-depth 0`. Plot rows use fixed centres from `plot_centers.tsv`; the
centres remain valid because all non-wall chart content is unchanged. The fixed window affects visual rows,
never scores.

The full frozen corpus was attempted: 68 cells, 17 pairs × 4 variants. Result: **56 successful cells,
12 failed cells**. The 12 failures are exactly the three AU439145 pairs across all four variants. Every
non-AU cell completed. Fixed cross-variant plot windows are internally consistent for all 14 successful
pair plots.

The frozen summarizer writes TSV rows, but its Markdown path is not failure-tolerant: with AU cells missing
it raises `ValueError: cannot convert float NaN to integer`, leaving the full/tune/holdout Markdown files
empty. That is a reporting limitation of the frozen tool under a failed corpus, not a score. To avoid
inventing a replacement benchmark, the only generated Markdown summaries are explicitly labelled
`*_no_au_diagnostic`; they use the same frozen summarizer and pair format after removing AU rows. They are
useful diagnostics and are not the authoritative frozen verdict.

## Post-wall measurements on successful cells

These rows are evidence about typed-wall impact, but they are **not** the frozen seven-chart verdict while
AU439145 is absent.

### Non-authoritative no-AU diagnostic

These rows answer what typed walls did on the six charts that can build. They must not be quoted as the
#170 verdict:

```text
VERDICT variant=canonical shape_geomean=0.9526 shape_ci95=[0.9137,0.9864] shape_signs better=5 worse=1 unchanged=0 of=6 shape_charts_worse_than_+5%=0 guard_geomean=0.9891 guard_ci95=[0.9723,0.9981] guard_worst=1.0002 rule=MET
VERDICT variant=coarseonly shape_geomean=0.9863 shape_ci95=[0.9562,1.0126] shape_signs better=4 worse=2 unchanged=0 of=6 shape_charts_worse_than_+5%=0 guard_geomean=0.9896 guard_ci95=[0.9731,0.9983] guard_worst=1.0006 rule=NOT MET
VERDICT variant=tension shape_geomean=0.9219 shape_ci95=[0.8255,0.9945] shape_signs better=5 worse=1 unchanged=0 of=6 shape_charts_worse_than_+5%=0 guard_geomean=0.9652 guard_ci95=[0.9155,0.9886] guard_worst=1.0000 rule=MET
VSFLIP variant=tension shape_geomean_over_coarseonly=0.9347 shape_ci95=[0.8592,1.0014] turn_geomean_over_coarseonly=0.6402 turn_ci95=[0.4770,0.8287]
CELLS present=40 of 40 failed=12
```

The missing AU chart is decisive: in the pre-wall control AU was exactly where dense tension failed the
+5% shape limit (1.0616). Therefore the no-AU `MET` rows cannot be extrapolated. They only show that, on
the successful charts, typed-wall semantics did not obviously destroy either canonical or dense tension.

Per-chart diagnostic hidden-rung ratios to naive:

| coarse chart | canonical | coarseonly | tension |
|---|---:|---:|---:|
| NO3B1208 | 0.9776 | 1.0185 | 0.9717 |
| JP44MONC | 0.9432 | 0.9924 | 1.0137 |
| JP34NC8G | 0.9812 | 0.9963 | 0.8962 |
| GR3CFQQK | 1.0164 | 1.0273 | 0.9870 |
| GR4APP12 | 0.8666 | 0.9220 | 0.7112 |
| US3EC08M | 0.9379 | 0.9650 | 0.9908 |

### Typed-wall impact against the pre-wall control

First truth pairing per coarse chart; `recon` is bracketed hidden-rung mean metres. Ratio is typed/post-wall
over post-#191/pre-wall control, so below 1 is closer after the typed-wall change.

| coarse chart | original-node delta | naive ratio | canonical ratio | tension ratio | reading |
|---|---:|---:|---:|---:|---|
| JP34NC8G | +14 | 1.0030 | 1.0010 | 1.0020 | one quay; slight positional worsening |
| GR3CFQQK | 0 | 0.9722 | 0.9744 | 0.9735 | no quay; coastline ownership/zeroing improves all variants |
| GR4APP12 | 0 | 1.0000 | 1.0004 | 1.0000 | many overlaps, but this crop is effectively unchanged |
| AU439145 | +198 input nodes | n/a | n/a | n/a | no surface: crossing constraints |
| US3EC08M | +855 | 1.0007 | 0.9985 | 1.0296 | canonical nearly unchanged; dense tension materially worse |
| NO3B1208 | 0 | 1.0000 | 1.0000 | 1.0000 | unchanged in this pairing |
| JP44MONC | +135 | 1.0013 | 1.0127 | 0.9741 | canonical worse, dense tension better |

Dense-tension duplicate-cell spread remains zero on all successful duplicate coarse-chart cells.

## Comparison across epochs

The three evidence epochs are separated and must not be averaged:

| row | pre-#191 legacy/stub era | post-#191/pre-#192 control | post-#192 typed-wall authoritative basis |
|---|---|---|---|
| input wall semantics | untyped walls; copied/stub-depth inconsistencies | untyped legacy walls forced to zero in measured paths | typed walls; coastline 0, quays negative dry-side heights |
| canonical holdout shape / CI | 0.9938 / [0.9795,1.0058] | 0.9594 / [0.9217,0.9927] | BLOCKED — AU missing |
| canonical rule | NOT MET | MET | BLOCKED — AU missing |
| tension holdout shape / CI | 0.9474 / [0.8515,1.0264] | 0.9405 / [0.8488,1.0147] | BLOCKED — AU missing |
| tension rule | NOT MET | NOT MET | BLOCKED — AU missing |
| tension guard worst | 1.0660 | 1.0022 | BLOCKED — AU missing |
| verdict usability | superseded | intermediate control only | blocked before a complete frozen verdict |

The post-#191/pre-#192 control remains useful as a compatibility comparison, but it is not authoritative.
A partial legacy-input post-#192 run was stopped before completion once the input-basis error was found;
no row from it is used or retained as evidence.

## Runtime, RSS, and failure cost

AU439145 has no surface-build cost because all variants fail in constrained CDT construction. Its maximum
failure-process cost is not comparable to successful surface builds:

| variant | max total wall s | peak RSS MiB | meaning |
|---|---:|---:|---|
| naive | 7.24 | 130.7 | CDT crossing failure |
| canonical | 7.41 | 157.6 | CDT crossing failure |
| coarseonly | 10.25 | 157.4 | CDT crossing failure |
| tension | 7.61 | 130.5 | CDT crossing failure |

For the largest successful typed chart with many quays, US3EC08M, maxima over its three truth cells are:

| variant | max surface wall s | max total wall s | peak RSS MiB |
|---|---:|---:|---:|
| naive | 5.78 | 10.28 | 236.9 |
| canonical | 20.19 | 39.33 | 365.2 |
| coarseonly | 14.40 | 19.84 | 292.7 |
| tension | 23.78 | 45.11 | 382.1 |

NO3B1208, whose typed input has no added quay nodes, reached canonical total wall 210.67 s and tension
170.34 s under external machine load. Because NO3 runtime should not materially depend on added quays, this
is a warning that wall time in this run is load-contaminated. RSS is the more reliable cost evidence here:
typed dense tension peaks at 382.1 MiB on successful US cells versus 365.2 MiB for canonical. No runtime
conclusion beyond that is safe.

## Visual evidence

Best/worst selection can only rank the six successful coarse charts. By first-pair tension/naive
bracketed hidden-rung ratio, the three best are GR4APP12 (0.7112), JP34NC8G (0.8962), NO3B1208 (0.9717);
the three worst are JP44MONC (1.0137), US3EC08M (0.9908), GR3CFQQK (0.9870). AU439145 cannot be rendered
in the authoritative input because no variant builds a surface.

| case | chart | plan crop | section |
|---|---|---|---|
| best | GR4APP12__GR5V6K02 | [plan](crops_post192/GR4APP12__GR5V6K02.plan.png) | [section](crops_post192/GR4APP12__GR5V6K02.section.png) |
| best | JP34NC8G__JP54NC8H | [plan](crops_post192/JP34NC8G__JP54NC8H.plan.png) | [section](crops_post192/JP34NC8G__JP54NC8H.section.png) |
| best | NO3B1208__NO5D1211 | [plan](crops_post192/NO3B1208__NO5D1211.plan.png) | [section](crops_post192/NO3B1208__NO5D1211.section.png) |
| worst | JP44MONC__JP54MONC | [plan](crops_post192/JP44MONC__JP54MONC.plan.png) | [section](crops_post192/JP44MONC__JP54MONC.section.png) |
| worst | US3EC08M__US5BALAD | [plan](crops_post192/US3EC08M__US5BALAD.plan.png) | [section](crops_post192/US3EC08M__US5BALAD.section.png) |
| worst | GR3CFQQK__GR5QQK01 | [plan](crops_post192/GR3CFQQK__GR5QQK01.plan.png) | [section](crops_post192/GR3CFQQK__GR5QQK01.section.png) |

All rendered panels in each pair share one fixed window and section line. Dense tension is still visibly the
smoothest surface, especially in GR4/JP34/NO3. JP44 shows the central tradeoff clearly: the dense-tension
line is smoother but sits farther from the pinned full-surface rung. In US3EC08M the added quay constraints
coincide with a material dense-tension positional worsening. These images explain the diagnostics; they do
not supply the missing AU verdict.

## Measurement caveats

1. The hidden-rung instrument remains the frozen `strip_bench` thinned-chart instrument. It is the required
   comparator for this ticket, not a claim that it is the ideal instrument.
2. JP44MONC truth soundings have no overlapping converted public truth coverage (`snd n=0`), so those pairs
   are shape-only and unmeasured on the guard axis.
3. The hold-out file reuses fine cells in regions already represented in tune. This is the frozen #167
   split; a MET verdict would still be evidence for the author, not an automatic agent decision.
4. Runtime was measured under a shared, heavily loaded machine. RSS is more comparable than wall time here.
5. `--variant oracle` and `canonicaltopo` are bench-only diagnostics, not product surface registry entries.
