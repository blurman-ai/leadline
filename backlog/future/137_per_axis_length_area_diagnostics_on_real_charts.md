# 137 — Per-axis length/area diagnostics in inspect_at/point_lab on real anisotropic charts

> **Parked 2026-12-18: diagnostic-only, ≤5 % value, depends on #133.**

- Complexity: medium — shared `isoStats` (3 callers) + ~10 `inspect_at` length/area sites; a length on an anisotropic grid is direction-dependent (`√((dx/sX)²+(dy/sY)²)`), area /both axes — not a scalar swap. ≤5% value, so low priority. (Re-scoped from the /backlog-review "quick_win" after reading the sites — JOURNEY 2026-07-18.)

**Status:** new · **Spun off from #135** (2026-07-18) · **Depends on:** #133 (one-to-one ingest — until an
anisotropic chart can exist, this is unobservable) · **Executor:** Haiku-safe once #133 lands (mechanical,
byte-identity oracle on synthetic + a per-axis check on a real chart).

## 1. What was deferred and why

#135 made every **product/measurement** world-gradient site per-axis (surface_diag, viewer_data,
point_probe) and verified byte-identity. It left the **diagnostic length/area/density** readouts in the two
real-chart-capable inspection tools using `scaleX()` as a single representative scale, with a comment at
each:

- `tools/inspect_at.cpp` — `runDensity` (segment length / label size / area / density in metres), the
  probe `Report` scale field, `detectCrenulations` length threshold.
- `tools/point_lab.cpp` — probe window size, `hLocal`, strip distances (all human-facing `%.0f/%.1f`
  stderr diagnostics).

This is **exact on synthetic charts** (isotropic by construction) and **below display precision** on a real
chart within one harbour-scale window (anisotropy is cos(lat); the readouts print whole metres). So it is
honest today. It becomes genuinely wrong only when #133 makes real ENC charts carry an anisotropic grid AND
someone reads these diagnostics at a scale where cos(lat) matters (high latitude, cell-wide extent).

`inspect_at.cpp:392` (patch sampling step) was ALREADY made properly per-axis in #135 (a square grid patch
is a world rectangle → stepX/stepY) — that one feeds a sampled field, not a human readout, so it mattered.

## 2. The actual work

A length in world metres is **direction-dependent** on an anisotropic grid, and an area **divides by both
axes** — so this is not a scalar swap:

- **Segment length** (`contourDensity`): `sqrt((dx/scaleX)² + (dy/scaleY)²)`, not `len_grid / scale`.
- **Area** (label size): grid area `/ (scaleX·scaleY)`.
- **Isotropic radii/windows** (probe window, crenulation threshold): decide per site — a world-circular
  search radius maps to a grid ellipse; pick the finer axis so it never under-covers (the #135 §4 policy),
  or sample per-axis.

## 3. Промер ([[task-needs-check-sounding]])

- **Synthetic (isotropic) must stay byte-identical** — same oracle #135 used (`confidence_gate`,
  `ct_square_demo`, and inspect_at/point_lab on a synthetic scene): output unchanged.
- **On a real chart, the corrected metre readouts must move by the known cos(lat) factor** in the predicted
  direction, and match an independent per-axis recomputation ([[verify-on-real-data]]).
- Grep clean: after this, `scaleX()`-as-representative-length is gone from these two tools (or explicitly
  justified where a single representative is genuinely wanted).

## 4. Guardrails

- Diagnostic tools only — no product invariant is at stake here (that is why #135 deferred it rather than
  blocking on it). Do not let this creep into the pipeline.
- Do not add a grid-core "isotropic length" abstraction unless ≥2 sites genuinely share one policy
  (AGENTS.md: no abstraction before a second real case) — inline `scaleX()/scaleY()` with a named meaning is
  usually clearer.
