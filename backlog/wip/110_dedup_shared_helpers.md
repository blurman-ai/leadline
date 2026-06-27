# 110 — Kill the copy-paste archcheck found: shared helpers in common headers

- Stage: 0 (foundation / hygiene)
- Module: TOOLS / EXPORT / GEOMORPH / INTERPOLATE
- Complexity: medium
- Depends on: —
- Related: archcheck standalone `--duplication` run (2026-06-27); JOURNEY entry same date
- Blocks: —
- Start date: 2026-06-27

## Progress
- **A — DONE (2026-06-27).** Extracted `pushWorldFace(dst, mesh, face)` into new header
  `src/export/mesh_faces.h`; removed file-local `pushFace` (gallery_export) and `addFeatureFace`
  (viewer_data), switched both call sites. Build Debug + ctest green; archcheck `--duplication` no longer
  reports the pair (gone from CLI and from below-floor probe, 103→100 pairs). Pure extraction — output
  byte-identical by construction.
- **B / C / D — TODO.**

## Status
NEW. Created from author review (2026-06-27): ran archcheck (`/home/localadm/projects/cpparch`,
`build/release/src/archcheck --duplication src`) standalone over `leadline/src`. 19 pairs above the joint
floor, plus near-clones hidden below it by the line-overlap gate (e.g. true byte-copy `pushFace` vs
`addFeatureFace` scored line=0.36 only because one wraps `push_back` over 3 lines and the other over 1).
Author: eliminate all of this; the fix is a **common header for shared functions**, not local re-copying.

## Evidence (archcheck pairs — what to remove)
Re-run to regenerate: `cd /home/localadm/projects/cpparch && ./build/release/src/archcheck --duplication
/home/localadm/projects/leadline/src`. Clusters by root cause:

### A. World-space face builder — TRUE copy-paste (highest priority)
- `export/gallery_export.cpp:106-116` `pushFace` ≡ `export/viewer_data.cpp:443-452` `addFeatureFace` —
  identical body, only `const Point &p` local + line-wrap differ. archcheck: STRUCTURAL w=0.88, line=0.36
  (hidden below floor by the formatting). → one `pushWorldFace(dst, mesh, face)`.
- `export/gallery_export.cpp:108-115` ↔ `export/viewer_data.cpp:445-451` — same pair, fragment view (ABOVE).

### B. Per-face vertex gather preamble — repeated across geomorph + interpolate
The `triangles[face]` → `{a,b,c}` → unpack vertices/depth/grad preamble recurs in:
`geomorph/curvature.cpp:21-23`, `geomorph/confidence.cpp:15-17`, `interpolate/aniso_estimator.cpp:23-25`,
`tin_field.cpp:18-20`, `geomorph/skeleton.cpp:44-46`, `geomorph/flat_correct.cpp:20-22 & 35-39`,
`interpolate/ddt.cpp:24-26 & 32-36` (EXACT/RENAMED, many pairs). → one `gatherTriangle(tin, face)` /
`faceVertices(tin, face)` helper over the TIN (place next to the TIN type, NOT a new tool).

### C. `Tri` assembly from a face — interpolation schemes
- `interpolate/coons.cpp:32-42` ≡ `interpolate/nielson.cpp:81-91` — EXACT 11 lines (build `Tri` u/f/g).
- `interpolate/coons.cpp:47-48` ≡ `interpolate/nielson.cpp:75-76` — EXACT.
- `interpolate/clough_tocher.cpp:151-163` ↔ `interpolate/powell_sabin.cpp:107-119` (RENAMED) and
  `clough_tocher.cpp:111-125` ↔ `powell_sabin.cpp:124-137` (STRUCTURAL w=0.86) — shared barycentric/spline
  setup. → factor the common `Tri`-from-face into one helper (likely the same as B with gradients).

### D. Smaller / lower-confidence (judge case-by-case, do NOT force)
- `export/gallery_export.cpp:34-42` ↔ `validate/geometry_inspection_export.cpp:20-28` (w=0.995).
- `geomorph/bank_pit.cpp:58-59` ↔ `geomorph/feature_label.cpp:19-21`; `probe_json.cpp` ↔ `viewer_json.cpp`.
- Within-file: `validate/label_components.cpp:46-60 ↔ 68-79`; `geomorph/sliver.cpp:602-616 ↔ 624-634`.
- 1-3 line EXACT (`a.x-b.x` dx/dy, single-line) — idiomatic, likely leave; note in commit if skipped.

## What to do
1. Add a shared header for genuinely common functions. Two homes, by responsibility (do not cross module
   boundaries just to share code): `src/export/mesh_faces.h` for A; a TIN-traversal helper next to the TIN
   type for B/C. **One concrete helper first (YAGNI)** — no generic "mesh utils" grab-bag.
2. Replace each call site; delete the copies.
3. Re-run archcheck `--duplication`; the A/B/C pairs must disappear or drop well below the floor.

## Constraints / cautions
- **Do not refactor inside other people's WIP.** `#109` (repo→English, wip) and any open `#103/#108` work may
  touch the same files — coordinate or sequence after them. Mid-feature refactor is forbidden (CLAUDE.md).
- Commit limits apply (≤50 new lines, ≤2 new files, ≤1 new class per commit) → split A / B / C into
  separate commits with review between.
- **Behavior must not change.** Determinism: byte-identical TIN + identical gate renders before/after
  (`/view` toggle, exported data). This is pure extraction, no logic edits.
- Originals-exact / bracket invariants and all ctest cases stay green.

## DoD
- archcheck `--duplication src` no longer reports the A/B/C pairs (count drops materially from 19).
- New helper(s) in a shared header; each old copy removed, all call sites switched.
- Full build Debug + ctest green; gate renders byte-identical (determinism check).
- CLAUDE.md rule added: before adding a new free function, check the shared header first (done in this task's
  intro commit — see CLAUDE.md "Code quality & anti-AI-slop").
