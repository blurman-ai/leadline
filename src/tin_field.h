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
};

} // namespace leadline
