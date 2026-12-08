# 176 — Binary scene transport (GLB + FlatGeobuf/GeoJSON) instead of nested-array JSON

- Stage: web
- Module: EXPORT
- Complexity: medium — export/probe_json.cpp, viewer_json.cpp, json_util.h
- Depends on: #162
- Blocks: #178, #180
- Wave: 3 (start when every "Depends on" ticket is merged)
- Touches: src/export/glb_writer.* (new), src/export/fgb_writer.* (new), tests/glb_*
- Executor: agent
- Start date: 2026-12-08
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)
- Reopened: 2026-12-08 (audit)

> **Frozen 2026-12-09 (author, #192):** the external-user web product waits until Stage 4 closes and Stage 5 delivers its figure. Merged code stays as is; do not start or extend this ticket.

## Reopened 2026-12-08 (audit)

The uncompressed GLB/FGB writers are merged and useful transport primitives, but the ≥5× size target is unmet. Closure requires the author's decision on compressed mesh transport (meshopt/Draco or an explicitly accepted revised target).

## Goal
Surfaces travel as glTF/GLB meshes with custom attributes (depth, confidence, provenance original/inserted) and isobaths as FlatGeobuf (GeoJSON for export), so a 500k-face chart loads in the browser in seconds.

## Why (evidence)
Scenes are emitted as JSON with `vertices: [[x,y],…]`, `z: […]`, `triangles: [[a,b,c],…]` and parsed with `triangles.flat()` in the browser. AU439145 has 559k faces — this format will not scale and doubles memory on both ends.

## Scope
- GLB writer in C++ (no new heavy deps; a minimal writer is ~200 lines) with `_DEPTH`, `_CONFIDENCE`, `_PROVENANCE` attributes.
- Isobaths: FlatGeobuf with level, synthetic flag, confidence.
- Coordinates: local metres + georef header (the chart's GEOREF) so the client can place it on a basemap.

## Definition of Done
- [ ] AU439145 scene: size and load time measured vs JSON — **size target not met: 1.40× smaller measured vs ≥5× required**; parse is about 95× faster. Spec-compliant uncompressed indexed GLB cannot meet the size target.
- [x] Golden test: GLB round-trip equals the TIN fixture topology and transported attributes.

## Rules
Work in branch `t/176-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.


---

## How it works

`src/export/glb_writer.{h,cpp}` is a dependency-free binary glTF 2.0 writer. Its input is the transport
struct `GlbMesh`: chart-local metre `xy`, positive-down `depth`, per-vertex `confidence`, per-vertex
`provenance`, indexed triangles, and optional `georef` / `method` / `paramsHash` metadata. The writer
validates equal attribute lengths and triangle index ranges, emits one GLB with one JSON chunk and one BIN
chunk, and lays out positions, `_DEPTH`, `_CONFIDENCE`, `_PROVENANCE`, and indices as separate aligned
buffer views/accessors. glTF display positions use `(east, -depth, -north)`; the original positive-down
depth remains in `_DEPTH`, so transport does not depend on the display convention. Asset extras carry the
advisory caveat, the coordinate-system note, and the supplied chart georef/method/parameter hash.

`src/export/fgb_writer.{h,cpp}` is a dependency-free FlatGeobuf writer for isolines. It implements the small
subset of the public FlatBuffers binary format needed by the public FlatGeobuf header/feature schemas: tables,
strings, scalar vectors, offset vectors, size prefixes, and alignment. The dataset is a no-spatial-index
`MultiLineString` layer named `leadline-isobaths` with columns `level` (Double), `synthetic` (Bool), and
`confidence` (Float). Each `FgbIsoline` becomes one feature; feature properties use the FlatGeobuf
column-index/key encoding. Header metadata carries the chart-local coordinate note, the supplied GEOREF
payload, and the advisory caveat.

Both writers are transport primitives only. They deliberately do not reach into `SparseChart`, `TinField`, or
the viewer scene model; the caller owns conversion and provenance selection. In particular, `readChart`
currently discards the first-comment GEOREF payload, so the AU measurement harness read that first line
directly. A future integration ticket should either preserve GEOREF in the chart model or pass it from the
ingest service.

## What controls it

- `GlbMesh::xy`, `depth`, `confidence`, `provenance`, and `triangles`: mesh payload and parallel-attribute
  contract. Empty or inconsistent arrays are hard errors.
- `GlbProvenance`: transported provenance byte (`Original=0`, `Inserted=1`).
- `GlbMesh::georef`, `method`, `paramsHash`: optional audit metadata in glTF asset extras.
- `FgbIsoline::level`, `synthetic`, `confidence`, `parts`: one FlatGeobuf multi-part isoline feature. Every
  part needs at least two points.
- `writeFlatGeobufIsolines(..., georef)`: caller-supplied chart GEOREF payload for header metadata.

## What it connects to

- Build wiring: `src/export/glb_writer.cpp` and `src/export/fgb_writer.cpp` are in `leadline_core`;
  `tests/glb_writer_test.cpp` and `tests/glb_fgb_writer_test.cpp` are in `leadline_tests`.
- Downstream tickets: #178 can consume the GLB transport in the web client; #180 can reuse the FlatGeobuf
  isoline writer for interoperability exports.
- There is intentionally no viewer/client integration in this ticket. Existing nested-array JSON export is
  unchanged, so this branch does not alter the current viewer protocol.

## Diagnostics

- GLB golden round-trip: `glb_roundtrip_equals_tin` builds a Delaunay TIN fixture, writes GLB, parses the
  container and glTF JSON independently in the test, and checks indexed topology plus `POSITION`, `_DEPTH`,
  `_CONFIDENCE`, `_PROVENANCE`, georef, method, params hash, and advisory metadata.
- GLB determinism/validation: `glb_output_is_deterministic` and `glb_rejects_inconsistent_mesh`.
- FlatGeobuf schema/feature tests: `fgb_header_schema_georef_and_envelope`,
  `fgb_feature_geometry_and_properties_roundtrip`, and `fgb_output_is_deterministic_and_validates_parts`.
  The tests decode vtables, scalar fields, vectors, geometry `ends`/`xy`, and property bytes directly from
  the public binary layouts rather than comparing only writer output bytes.
- Independent FlatGeobuf probe: the Python `flatbuffers` runtime (no writer code shared) opened the generated
  AU439145 file and decoded header `geometry_type=5`, `features_count=8`, `index_node_size=0`, envelope
  `[0, 0, 87132.70554299669, 108969.86784528101]`, three columns, all eight feature size prefixes, and first
  feature geometry (`57844` ends, `231376` XY values). GDAL/OGR was not installed on the machine, so no GDAL
  open check was run.
- AU439145 GLB payload: canonical base TIN has `279593` vertices and `559123` faces. Generated GLB size was
  `12582328` bytes and contained georef
  `lon0=1450000000 lat0=-389788885 mx=87132.705553114691 my=111320`.
- Same-payload nested-array JSON baseline (`vertices`, `triangles`, `z` in the existing probe style) was
  `17560146` bytes. Size ratio JSON/GLB = `1.396×` (GLB 28.3% smaller), **not** the target `≥5×`.
- Load/parse timing, Node.js v22.23.3, median of five end-to-end local-load runs (warmed page-cache file read
  included): JSON `JSON.parse` plus `vertices.flat()`/`triangles.flat()` = `178.35 ms`; GLB container parse plus
  typed array views = `1.876 ms` (about `95×` faster). The timing script used the same machine and input payload
  for both formats.
- Why the size target is impossible for this exact uncompressed glTF shape: the uint32 index buffer alone is
  `559123*3*4 = 6709476` bytes, already `1.91×` larger than the `3512029` bytes allowed for a 5× reduction of
  the `17560146`-byte JSON baseline, before positions or any required attributes are counted. Meeting 5× needs
  a compressed transport such as meshopt/Draco (with a browser decoder and a different dependency/scope), not
  the minimal uncompressed GLB writer this ticket scoped.
- AU439145 source contours as an unstitched FlatGeobuf export probe: `8` level features, `240119` two-point
  parts, `480238` points, `8645572` bytes versus `8929988` bytes for equivalent GeoJSON (`1.033×`). This low
  ratio is expected because production/source contours are unstitched segments, so each segment carries a
  part-end entry and endpoint duplication; it is not evidence about stitched-isobath compression.
- Validation before closing: Debug configure/build green; `(cd build/debug && ctest --output-on-failure)`
  passed `2/2` tests (`leadline_tests` 85.33 s, `gallery_profile_parity` 0.08 s). `scripts/lint.sh` on the
  changed C++ files passed clang-format, cppcheck, and lizard. The user-local `clang-format` shim is broken
  on this machine (`ModuleNotFoundError: clang_format`), so lint was run with `/usr/bin` ahead of
  `~/.local/bin` in `PATH`, selecting clang-format 18.1.8.
- No visual gate image is attached: this ticket adds binary writers and measurements, not rendering output.
