#pragma once

#include <array>
#include <vector>

#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Reduced cubic Clough-Tocher C1-interpolant (Hsieh-Clough-Tocher 3-split + CTo construction of control
// points). Truly C1 across edges; interpolates vertex values (tin.depth) and gradients (vgrad,
// grid-units). Source (clean-room): Kosinka & Cashman (2015), CAGD 37, §3 formulas (11)–(16);
// Speleers (2010); Farin (1985/1986); Clough & Tocher (1965). See GEOMORPHOLOGY_METHODS.md §9.4/§9.8.
[[nodiscard]] double cloughTocherAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face,
                                    Point q);

// ANALYTICAL gradient (dz/dx, dz/dy) of CT surface at point q of face (grid-units). True
// gradient of cubic — no finite difference (which on curved patch interferes with curvature discontinuity at
// edge). For C1 check: gradient must match across edge from both faces.
[[nodiscard]] std::array<double, 2>
cloughTocherGradAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face, Point q);

// [min,max] of all BB-control ordinates of CT element of face (Bezier convex hull): if it is within
// [min,max] of corner depths — surface GUARANTEED not to ring. For anti-overshoot tension.
[[nodiscard]] std::array<double, 2> cloughTocherControlSpan(const TinField &tin,
                                                            const std::vector<std::array<double, 2>> &vgrad, int face);

} // namespace leadline
