#pragma once

#include <array>
#include <vector>

#include "cdt.h"

namespace leadline
{

// Depth-bearing TIN: constrained triangulation + depth at each vertex (index-aligned
// with ct.mesh.vertices). Depth surface is P1-linear on faces (Stage 3); Stage-4
// geomorphology works over the same object.
struct TinField
{
  ConstrainedTriangulation ct;
  std::vector<double> depth;
  // 1 where the limiter decided the depth, so nothing charted tells it: moved with a hollow or a hump that the chart
  // does not have (#267, #280), or on a ramp in a closed isobath (#270). Empty without the limiter.
  std::vector<char> limited = {};
  // Slopes at the corners of the faces (3 * face + corner), in metres of depth per grid step. With them a face is a
  // cubic patch (interpolate/curved_tin.h); empty: the faces are flat. `baryDepth` answers for both.
  std::vector<std::array<double, 2>> slope = {};
};

} // namespace leadline
