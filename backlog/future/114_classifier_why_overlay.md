# 114 — Viewer: per-component "why" overlay for classifier labels

> **Parked 2026-12-18: viewer diagnostic for the old #113 classifier; the landform track (#217–#226) owns classification now.**

- Stage: 4 (geomorphology) — feature classifier diagnostics
- Module: GEOMORPH / export / viewer
- Complexity: medium
- Depends on: 089 (BathyFeature facade + label_components), 103 (section probe / inspect_at)
- Related: 085 (probe viewer), 106 (gallery), 108 (Morse-Smale channels), 110 (dedup)
- Start date: 2026-07-02

## Status

NEW. Written from a 2026-07-02 audit: the "why is this face Channel/Bank" question is
answerable today only from two console tools, never from `/view` itself.

## Problem (what is wrong now)

A human looking at `/view` cannot see WHY a face carries the label it does. The evidence
exists — component id / face count / elongation / support / touchesFrame / touchesWall — but
only reaches:
- `tools/label_components_dump.cpp` — per-component console table over the whole mesh
  (`--chart <file>` option added 2026-07-02, `buildMeshFromChart`).
- `inspect_at` — per hand-typed world point, `src/validate/section_probe.{h,cpp}` +
  `tools/inspect_at.cpp:734` (`writeMeta`, prints `comp_faces`/`comp_label`/`touches_frame`/
  `touches_wall`/`elong` to `meta.txt`).

Nothing in the viewer is clickable to reveal this. A component the author is staring at in
3D has no path back to its numbers without leaving the viewer, hand-picking a world point,
and re-running a console binary.

### Two confusions compounding the problem (found during today's audit)

1. **Two different elongation formulas coexist**, and the diagnostic-facing one is not the
   one making the decision:
   - `src/validate/label_components.cpp:74-97` — bbox-based (`LabelComponent::elongation`,
     doc: "longer bbox extent / shorter extent"). This is what `label_components_dump` and
     `inspect_at`'s `meta.txt` print.
   - `src/geomorph/feature_coherence.cpp:70-83` — PCA-based (`elongation(const Component&)`,
     `√(λ1/λ2)` of centroid covariance, "rotation-invariant, unlike bbox: diagonal channel not
     penalized"). This is the formula `coherentFeatureLabels` actually uses to demote
     Channel/Ridge — **the real decision** — and it is `static`/anonymous-namespace, not
     exported. `src/geomorph/feature_coherence.h`'s own `CoherenceParams::minElongation` doc
     comment even says "bbox long/short", describing the wrong formula for its own field.
   - This mismatch already caused a diagnostic bug during today's runs (a component's printed
     elongation disagreed with why it was/wasn't demoted).
2. **`inspect_at` keeps a private copy of classifier bits.** `chartLevelsUnique` is duplicated
   at `tools/inspect_at.cpp:611` (used at :755, :1152, :1633, :1644) instead of routing through
   `src/geomorph/feature_support.{h,cpp}`. Noted as a follow-up in #106; still unresolved.

## Plan sketch

- **Unify elongation first** (small, separable step): export the PCA formula from
  `feature_coherence.cpp` (e.g. into `feature_coherence.h` or a shared home both
  `label_components.cpp` and `feature_coherence.cpp` can call), and make
  `LabelComponent::elongation` use it instead of the bbox formula — or, if bbox is kept for a
  different purpose, rename the fields so it's unambiguous which one is the deciding value and
  fix the stale `CoherenceParams` doc comment. Either way: one elongation formula backs both
  the demotion decision and everything that prints "elongation" as a diagnostic.
- **Route `inspect_at`'s `chartLevelsUnique` through `feature_support`** instead of keeping a
  private copy (closes the #106 follow-up named above).
- **Export per-component records into the probe scene** as landmarks + a component-color
  layer: id, label, faces, elongation (the unified formula), support, bbox, touchesFrame,
  touchesWall. Reuse the existing landmark dropdown (`tools/viewer/viewer.js:211`, `P.landmarks`
  → "Fly here" `<select>`) so a component is one dropdown pick away; surface its numbers next
  to the existing Shift-click feedback channel (`tools/viewer/viewer.js` feedback group) rather
  than inventing a second UI pattern.
- `label_components_dump` learns to print worst-offender components (smallest elongation above
  the Channel/Ridge demotion boundary, smallest face count) as a ready-made landmark list, so
  the viewer export and the console tool are visibly deriving from the same table.

## Acceptance (DoD)

- In `/view`, selecting a classifier component (landmark dropdown or click) shows its numbers:
  id, label, faces, elongation, support, touchesFrame, touchesWall.
- Those numbers match `label_components_dump`'s table **byte-for-byte** for the same
  mesh/component (machine-checkable: diff the viewer-exported component JSON against the
  dump's table for a fixed fixture, expect zero mismatches — tool prints the diff count).
- Single elongation formula used by both the demotion decision
  (`coherentFeatureLabels`) and all diagnostics (`label_components_dump`, `inspect_at`,
  the new viewer overlay): `build/release/src/archcheck --duplication src` shows no new
  duplicate pair introduced by this change.
- `inspect_at.cpp:611`'s private `chartLevelsUnique` removed in favor of
  `feature_support`; `ctest` still green.

## Self-check (before showing author)

Does the viewer's printed elongation for a Channel/Ridge component actually match the value
`coherentFeatureLabels` used to decide its fate, or only match the dump tool's (possibly still
bbox-based) number? Pick 2-3 real components by hand and verify the number in `/view` against
both console tools, not just against one of them agreeing with the other.

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

VERDICT: current, no #117 interaction.
CHECK SOUNDING: /view overlay itself + parity with inspect_at's CLAIMED line at the same click (same
component id / face count / support values — byte-equal numbers from one source of truth).
