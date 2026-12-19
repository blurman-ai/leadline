#pragma once

#include <array>
#include <vector>

#include "contour_tin.h"
#include "tin_field.h"

namespace leadline
{

// #229 opt-in C1 Clough-Tocher product surface on a fixed TIN: per face-corner gradients (3 * F,
// grid units), C1 inside each strip, a crease at constrained source isobaths, exact constant
// reproduction along constrained source contour edges, and range-restricted gradients so every
// Bezier control ordinate lies inside the face corner range (Schumaker & Speleers 2010).
struct C1Surface
{
  std::vector<std::array<double, 2>> cornerGrad;
  int contourEdges = 0;
  int contourSectorsZeroed = 0;
  int initialRingingFaces = 0;
  int rangeIterations = 0;
  double initialWorstOvershootM = 0.0;
  double finalWorstOvershootM = 0.0;
  int exactHaloDepth = 0; // experimental: extend P1 symbolic contour from exact-level faces by N face rings
};

[[nodiscard]] C1Surface buildC1Surface(const TinField &tin, int exactHaloDepth = 0);

[[nodiscard]] double cloughTocherSurfaceAt(const TinField &tin, const C1Surface &surface, int face, Point q);
[[nodiscard]] std::array<double, 2> cloughTocherSurfaceGradAt(const TinField &tin, const C1Surface &surface, int face,
                                                              Point q);

// Contour the cubic patches at one level. Endpoints on shared macro edges use a canonical edge cubic,
// so adjacent faces produce byte-identical crossing points and #151 continuity holds.
[[nodiscard]] IsoLevel contourLevelC1(const TinField &tin, const C1Surface &surface, double level);
[[nodiscard]] IsoLevel contourLevelC1(const TinField &tin, const C1Surface &surface, double level,
                                      const std::vector<bool> &skipFace);

} // namespace leadline
