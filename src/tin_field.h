#pragma once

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
};

} // namespace leadline
