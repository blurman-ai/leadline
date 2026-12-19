#pragma once

#include <array>
#include <vector>

#include "contour_tin.h"
#include "tin_field.h"

namespace leadline
{

struct C1Params
{
  int variant = 0;
  bool exactOppositeCubic = false;
  bool microPairFix = false;
  bool bridgeConstrained = false;
};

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
  bool exactOppositeCubic = false;
  bool microPairFix = false;
};

// Opt-in experimental C1 variants (0/false/false/false = baseline, bit-identical):
// variant 1 = exact edge-bound projection + targeted per-corner range contraction (bounds preserving);
// variant 2 = exact edge-bound projection + legacy uniform face contraction (bounds preserving);
// variant 3 = legacy cyclic clamp + targeted per-corner range contraction (bounds preserving).
// exactOppositeCubic = canonical cubic edge roots on edges opposite an exact-level vertex;
// microPairFix = sorted micro-patch crossings + single chord when a patch has two crossings;
// bridgeConstrained = share one C1 sector across constrained edges with unequal endpoint depths;
// exactHaloDepth = extend P1 symbolic contour from exact-level faces by N face-edge rings (#229 hallo).
struct C1SurfaceOptions
{
  int variant = 0;
  bool exactOppositeCubic = false;
  bool microPairFix = false;
  bool bridgeConstrained = false;
  int exactHaloDepth = 0;
};

[[nodiscard]] C1Surface buildC1Surface(const TinField &tin, const C1SurfaceOptions &options);
[[nodiscard]] C1Surface buildC1Surface(const TinField &tin, int variant = 0, bool exactOppositeCubic = false,
                                       bool microPairFix = false, bool bridgeConstrained = false);

[[nodiscard]] double cloughTocherSurfaceAt(const TinField &tin, const C1Surface &surface, int face, Point q);
[[nodiscard]] std::array<double, 2> cloughTocherSurfaceGradAt(const TinField &tin, const C1Surface &surface, int face,
                                                              Point q);

// Contour the cubic patches at one level. Endpoints on shared macro edges use a canonical edge cubic,
// so adjacent faces produce byte-identical crossing points and #151 continuity holds.
[[nodiscard]] IsoLevel contourLevelC1(const TinField &tin, const C1Surface &surface, double level);
[[nodiscard]] IsoLevel contourLevelC1(const TinField &tin, const C1Surface &surface, double level,
                                      const std::vector<bool> &skipFace);

} // namespace leadline
