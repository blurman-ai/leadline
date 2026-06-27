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
};

// Build TinField; depth must be aligned with vertices (assert size).
TinField buildTinField(ConstrainedTriangulation ct, std::vector<double> depth);

// Three corner depths of face in triangle vertex order (a, b, c).
[[nodiscard]] std::array<double, 3> faceDepths(const TinField &tin, int face);

// Mean length of three edges of face (grid units) — local TIN scale for kernels/probes.
[[nodiscard]] double faceMeanEdge(const TinField &tin, int face);

// Centroid of face (grid units, integer division — ≤0.5 cell).
[[nodiscard]] Point faceCentroid(const TinField &tin, int face);

} // namespace leadline
