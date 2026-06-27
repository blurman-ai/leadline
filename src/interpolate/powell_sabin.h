#pragma once

#include <array>
#include <vector>

#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Powell-Sabin C1 QUADRATIC macro-element (6-split): interior point = centroid, edges split at
// midpoints (compatible type-1 subdivision). Interpolates vertex values
// (tin.depth) and gradients (vgrad, grid units); C1 across edges. Degree 2 (below cubic CT) → less
// overshoot. Source (clean-room): Powell & Sabin (1977), ACM TOMS 3(4):316–325, DOI
// 10.1145/355759.355761; Hermite construction from vertex tangent planes — standard (Lai & Schumaker
// "Spline Functions on Triangulations"). See GEOMORPHOLOGY_METHODS.md §9.8 / DECISIONS 2026-06-21.
[[nodiscard]] double powellSabinAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face,
                                   Point q);

// Analytical gradient (dz/dx,dz/dy) of PS surface at q (grid units) — for C1 verification.
[[nodiscard]] std::array<double, 2>
powellSabinGradAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face, Point q);

} // namespace leadline
