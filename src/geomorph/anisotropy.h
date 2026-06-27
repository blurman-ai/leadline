#pragma once

#include <vector>

#include "dcel.h"
#include "geomorph/slope.h"
#include "tin_field.h"

namespace leadline
{

// Dominant direction and coherence of local gradient field at vertex (structure tensor).
// theta — angle of dominant eigenvector (rad); coherence c=(λ1−λ2)/(λ1+λ2) ∈ [0,1]:
// →1 clear direction (slope/channel wall), →0 isotropic/ambiguous (flat/saddle).
struct DirectionField
{
  double theta;
  double coherence;
};

// Closed 2×2 eigensolve of symmetric PSD matrix S=[[a,b],[b,d]] (scale irrelevant — output by ratios).
// Returns angle of dominant eigenvector and coherence.
[[nodiscard]] DirectionField solve2x2(double a, double b, double d);

// Per-vertex structure tensor S(v)=Σ A_f g_f g_fᵀ over 1-ring (weights — face areas), then
// solve2x2. faceGrads — per-face gradients (faceSlopes). One O(E) pass, deterministic.
[[nodiscard]] std::vector<DirectionField> vertexDirections(const TinField &tin, const Dcel &dcel,
                                                           const std::vector<FaceSlope> &faceGrads);

} // namespace leadline
