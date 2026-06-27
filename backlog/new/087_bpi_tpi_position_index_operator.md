# 087 — BPI/TPI by TIN k-ring: rejected as feature detection basis

- Stage: 4
- Module: GEOMORPH
- Result: rejected spike / negative result
- Blocks: none; conclusion for 089 — **do not use BPI as feature detection basis**

## Decision after visual/data gate (2026-06-24)

`bpiAt`/TPI by k-ring **not kept in code** as working technology. Formula `z − mean(k-ring)`
mathematically defined, but on our TIN scene gives wrong signal for task: scene edges, quay wall,
channel edge and isolated isobaths get stronger BPI hits than real weak features. Not just bad threshold —
scalar signal itself doesn't separate needed object class.

Verified symptom:

| what | BPI | result |
|---|---:|---|
| real weak pit | ≈0.75 | BPI-only misses |
| false point at boundary/isobath | ≈1.04–1.78 | BPI-only marks as feature |

## What was done

- Removed `position_index.{h,cpp}` from build.
- Deleted `position_index_test.cpp`.
- Removed BPI viewer layer and `window.LEADLINE_BPI` click-diagnostic export.
- `bank_pit` returned to former local apex-vs-level logic until proper replacement in 089.

## Conclusion for 089

089 must use new feature-classification technology, not BPI:

- Don't return `bpiAt` as “descriptor for 089”.
- Don't draw BPI-only or BPI+support as feature layer.
- Don't fix with thresholds: measured problem in signal, not single threshold number.
- If using Geomorphons-like approach, must be full classifier with support,
  score margin, confidence and `Unknown`, not cover for BPI.

## Clean-room

TPI/BPI as method public, but on current project's TIN/DCEL formulation proved unsuitable for robust
feature detection. Don't introduce raster. Don't transcribe others' thresholds/templates.
