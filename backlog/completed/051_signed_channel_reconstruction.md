# 051 — Signed-channel reconstruction: 2D detect → soundings in corridor → carve to thalweg

- Stage: 4 (geomorphology — headline)
- Module: GEOMORPH / INTERPOLATE / VALIDATE
- Complexity: hard
- Depends on: 020–022 (TIN, contours), signed `planCurvatureAt` (geomorph/curvature)
- Blocks: honest Stage-4 gate "carve vs naive vs truth by corridor"

## Context (read first)

A signed curvature detector already exists (`planCurvatureAt`): it distinguishes channel (kc<0),
ridge (kc>0), slope (kc≈0) — what the sign-blind coherence confused (proven
numerically: channel −3.35, bank +0.81, slope ≈0).

But **the detector is not yet a reconstruction.** It says WHERE and WHAT (channel/ridge in plan,
2D), but not HOW MUCH (deflection amplitude). This task adds the missing piece:
**the channel bed depth is taken from soundings lying INSIDE the corridor**, and the surface is guided
to the thalweg through them. Detector → where; soundings → how much.

Any outcome is a result. The goal is not "beat naive at any cost" but to honestly answer:
does sign-aware reconstruction via in-corridor soundings give a measurable gain where
naive has a gap. No soundings in corridor — nothing to deepen from, naive is correct, that is an honest
conclusion, not a failure.

## Pipeline

### A. Corridor detection in plan (2D)
- From signed plan-curvature label faces/vertices: channel (kc < −τ), ridge (kc > +τ),
  slope (|kc| ≤ τ). Threshold τ — calibrated constant (DECISIONS, stop-flag).
- Confirmation rule by line pair: corridor = channel only if on both sides the sign
  of normal derivative dz/dn is **outward-consistent** (both sides shallow outward = channel;
  both deepen outward = ridge; signs diverge = slope, DO NOT touch).

### B. Thalweg axis (medial line of corridor)
- Corridor centerline = medial axis / skeleton between a pair of bounding contours
  (medial axis / distance transform; cite source). Axis — where to guide the deflection.

### C. Channel depth from soundings in corridor (KEY IDEA)
- Collect soundings INSIDE the corridor. Channel-bed depth along axis = from them: project
  each onto the axis, use projections to build a depth profile along the thalweg (along —
  interpolation/smoothing by projections; across — falloff from axis to contours).
- **This is a MEASURED deflection amplitude, not invented.**
- **Amplitude source hierarchy (not equivalent):**
  1. **Soundings in corridor — primary path.** Soundings are usually present in a channel. Normal case.
  2. **Corridor geometry — fallback, rare.** No soundings: estimate amplitude from
     geometry (width, contour approach steepness). Shape and sign — from detector;
     amplitude is estimated → mark with low confidence.
  - Do not equate: (1) measurement vs (2) estimate. Always (1) first.

### D. Carve into surface geometry
- Guide surface to thalweg: along axis — to measured depth (C); across — smooth
  falloff from axis to contours. Ridge — mirror (raise to measured shoal).
- Slope / divergent signs / no soundings → **exactly naive**.
- **Bracket clamp required:** do not go outside the bounding contours and
  corridor soundings (do not speculate deeper than measured). Originals-exact maintained.

## HONEST TEST (critical)

**Before running RMSE, prove there is a GAP in the input:**
- between a pair of contours detected as channel, the input has **no intermediate contour**
  that itself traces the channel. Otherwise naive will reconstruct the channel from the contour and carve
  adds nothing. Thin: keep the bounding levels, remove the ones drawing the channel itself, but
  keep bed soundings — then the only source of channel shape = soundings.

**Metric — shape along axis, not area-wide RMSE across the whole map:**
- depth error along the thalweg line (profile: reconstruction vs truth);
- position/depth error of channel floor;
- per-region RMSE — context; headline — along corridor/axis (area-wide RMSE buries effect in the mass
  of flat slope).

**Three honest outcomes, all are results:**
1. carve via in-corridor soundings beats naive in the corridor → thesis confirmed.
2. does not beat even so → honest frontier: reliably reconstructing channel shape from sparse soundings
   without dense sounding lines is not possible. Show why.
3. no soundings in corridor → nothing to reconstruct, naive is correct by construction.

## Visualisation (tie to viewer, tasks 050/052)
- Corridor (channel/ridge/slope by sign), thalweg axis, soundings in corridor, naive/carve toggle,
  dynamic cross-section across channel: naive vs carve vs truth by eye.

## Rules
- Per-commit limits; test at each step (sign detection, axis, sounding collection, carve).
  Invariants: originals-exact, bracket, "no soundings → == naive".
- Every non-trivial method — a public source (medial axis, distance transform,
  signed curvature Peckham/Mitasova). No source → stop-flag. Determinism.
- Reuse `local_quad`, `sample`, `contour_tin`, `curvature` without duplication.

## Commit order (guidance)
1. Corridor detection (channel/ridge/slope by sign) + consistent-sign rule for line pair + test.
2. Thalweg axis (medial corridor line) + test.
3. Collect in-corridor soundings + depth profile along axis + test (no soundings → empty).
4. Carve estimator (guide to axis, cross-slope falloff, slope→naive, bracket, originals-exact) + test.
5. Honest thinning (channel without intermediate contour, soundings kept) + prove the gap.
6. Shape metric along axis + run carve vs naive vs truth by corridor → GATE.
7. Viewer: corridor/axis/soundings layer + naive/carve toggle + cross-section.

## First action
Step 1 (corridor detection by sign + line-pair rule), stop at the test, show
channel/ridge/slope numbers. Then axis, then — the key part — collect soundings in the corridor and
build depth profile from them.

## Status (2026-07-02)
**Superseded — closed without implementation.** No progress section was ever opened on this task. The
thalweg/medial-axis piece (B/C/D above) is now owned by `083` (contour-skeleton + sounding-anchored
thalweg); the curvature-based corridor-detection piece (A) is replaced wholesale by `108` (channels from
Morse-Smale separatrices, connected by construction — see `backlog/completed/108_morse_smale_channels.md`),
which also supersedes the stopgap connected-component/PCA filter added in fix `dd41b3b`. Per
`backlog/backlog_review.md` ("Stale / superseded"): supersede, close with a pointer to 083/108. Moved to
`completed/` as the record; no further work planned under this file.
