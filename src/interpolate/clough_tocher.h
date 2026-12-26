#pragma once

#include <array>
#include <vector>

#include "face_data.h"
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

// Crease-aware patch API (#229): gradients are per face-corner (3 * faceCount, grid units) so a
// constrained source isobath can carry a slope jump while the interior of each strip is C1.
struct CloughTocherMicro
{
  double ax = 0.0, ay = 0.0;
  double bx = 0.0, by = 0.0;
  double cx = 0.0, cy = 0.0;
  std::array<double, 10> ord{};
};

[[nodiscard]] std::array<CloughTocherMicro, 3>
cloughTocherFaceMicros(const TinField &tin, const std::vector<std::array<double, 2>> &cornerGrad, int face);
[[nodiscard]] std::array<CloughTocherMicro, 3> cloughTocherMicros(const std::array<V2, 3> &u,
                                                                  const std::array<double, 3> &f,
                                                                  const std::array<std::array<double, 2>, 3> &g);
// Depth and slope on a patch that is at hand, for many points of one face.
[[nodiscard]] double cloughTocherMicrosAt(const std::array<CloughTocherMicro, 3> &patch, Point q);
[[nodiscard]] std::array<double, 2> cloughTocherMicrosGradAt(const std::array<CloughTocherMicro, 3> &patch, Point q);
[[nodiscard]] double cloughTocherPatchAt(const TinField &tin, const std::vector<std::array<double, 2>> &cornerGrad,
                                         int face, Point q);
[[nodiscard]] std::array<double, 2>
cloughTocherPatchGradAt(const TinField &tin, const std::vector<std::array<double, 2>> &cornerGrad, int face, Point q);
[[nodiscard]] std::array<double, 2>
cloughTocherPatchControlSpan(const TinField &tin, const std::vector<std::array<double, 2>> &cornerGrad, int face);

} // namespace leadline
