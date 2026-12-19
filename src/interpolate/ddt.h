#pragma once

#include "tin_field.h"

namespace leadline
{

// Result of DDT edge-swap pass. Originals immutable — only pair-face diagonals change
// (topology); depth by indices same. abnBefore/After — total ABN-cost to measure effect.
struct DdtResult
{
  TinField tin;
  double abnBefore = 0.0;
  double abnAfter = 0.0;
  int flips = 0;
};

// Total ABN-cost of TIN: sum over INTERIOR (not constrained, not wall) edges of
// 1−cos(angle between normals) of two adjacent P1-faces. unitsPerMeter (= chart scale, units/meter)
// scales z to xy units — otherwise normals nearly vertical and cost scale-dependent/tiny. Measure
// of seam consistency; double (topology fixed during measurement). Dyn-Levin-Rippa 1990.
[[nodiscard]] double abnCost(const TinField &tin, double unitsPerMeter);

// DDT-pass limits (seldom change, so in struct, not positional args):
struct DdtLimits
{
  // SLIVER GUARD FLOOR (degrees): flip FORBIDDEN if creates face with min-angle < threshold — EXCEPT when
  // min-angle doesn't fall below old pair (thin face ALONG feature allowed, Rippa 1992). Holds slivers
  // at +0 (without it pure ABN produced +19% slivers <10°). LOWER = passes thin skewed faces, HIGHER = stricter.
  double minAngleDeg = 20.0;
  // ITERATION CEILING: pass repeats while there are flips in pass, but at most maxPasses. Converges to fixed point
  // within a few passes (idempotent-test: 2nd pass = 0 flips). 20 — buffer. Doesn't affect criterion/determinism.
  int maxPasses = 20;
  // #232 opt-in restricted correction criterion. Zero keeps the legacy guard above bit-identical.
  // When restrictedMinAngleDeg > 0 a flip whose new face pair world min-angle falls below this floor is
  // allowed only if its combined local ABN gain is at least restrictedStressGain (high-stress wrinkle
  // exception; restrictedStressGain <= 0 disables the exception). unitsPerMeterY = 0 uses unitsPerMeter.
  double restrictedMinAngleDeg = 0.0;
  double restrictedStressGain = 0.0;
  double unitsPerMeterY = 0.0;
};

// Data-dependent triangulation: edge-swap pass over DATA (Dyn-Levin-Rippa 1990, ABN criterion).
// For each interior free edge, flips diagonal IF ALL three conditions hold:
//  (1) quadrilateral strictly convex (exact orient2d);
//  (2) SIGNIFICANCE: flip reduces COMBINED local score by at least minGain. score =
//      ABN-cost (sum over diagonal AND 4 outer quad edges — functional not separable)
//      + alignWeight·coherence·(1−alignment(diagonal, feature-direction)). NO flip for micro-gain:
//      reorientation justified only by substantial geomorphology improvement (else noise, breeding skewed slivers);
//  (3) GUARD: flip doesn't create sliver worse than floor — min-angle of new face pair ≥ minAngleDeg OR
//      not worse than old pair (thin face ALONG feature allowed — Rippa 1992 — skewed-below-floor guard blocks it).
// Feature-direction = minor eigenvector of structure-tensor (perp gradient, anisotropy.h); coherence
// weights confidence (isotropic/saddle → rely on pure ABN). alignWeight=0 → pure ABN (default,
// ABN already indirectly accounts for gradient). Diagonal aligns ALONG feature (channel/slope/wall). NOT Delaunay.
// 041 (flat-swap) — special case. Constrained/wall immutable. Iterate to fixed point or maxPasses;
// deterministic edge-index traversal, touched-guard per pass → monotonic functional decrease.
//
// PARAMETERS (calibration 2026-06-23; candidates for config export — DdtParams):
[[nodiscard]] DdtResult
ddtSwap(const TinField &tin,
        // Chart scale units/meter (= chart.scaleX; analytics 1000, New York harbor US5NY1CM = 10). Scales
        // z (meters) to xy units before normal calculation. WITHOUT it xy(units)≫z(meters) → normals nearly
        // vertical → ABN artificially tiny (analytics yielded 1e-6) AND scale-dependent (threshold doesn't
        // transfer between charts). MANDATORY, no default. Affects: absolute ABN/score magnitude.
        double unitsPerMeter,
        // SIGNIFICANCE THRESHOLD: how much combined score (ABN[+direction]) must drop for flip to occur.
        // MAIN "aggressiveness" knob. Heavy tail (New York harbor, alignWeight=0):
        // 0 → 4477 flips (everything slightly better); 0.005 → 138 flips = 79% total ABN gain; 0.01 (default)
        // → 77 flips only at steep slope/channel edge; 0.1 → 7. LOWER = more flips (incl. noisy on flat),
        // HIGHER = only most significant. Not about slivers (guard holds them) — purely "how substantial must
        // geomorphology improvement be". Units: 1−cos of normals, summed over 5 quad edges.
        double minGain = 0.01,
        // DIRECTIONAL TERM WEIGHT: adds to score incentive "diagonal along feature" = alignWeight·coherence·
        // (1−alignment(diagonal, perp-gradient)). 0 (default) → pure ABN (ABN already indirectly pulls along feature;
        // explicit term gives MODEST boost). >0 amplifies structure-tensor alignment: New York harbor
        // 0.02 → 959 flips (mean-align 0.31→0.312), 0.05 → 1826. Slivers +0 at ANY weight (guard).
        // >~0.05 direction STARTS DEFEATING smoothness (ABN gain drops) — don't overdo. coherence self-mutes
        // term in isotropic/flat zones. Affects: how many diagonals reach along-feature.
        double alignWeight = 0.0,
        // Pass limits (sliver guard + iteration ceiling) — see DdtLimits. Default {20°, 20 passes}.
        DdtLimits limits = {});

} // namespace leadline
