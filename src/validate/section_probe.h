#pragma once

#include <vector>

#include "chart.h"
#include "point.h"

namespace leadline
{

// Region around a probe centre, scaled to local source-data density (task #103). Lengths in GRID units.
struct ProbeRegion
{
  double charLen = 0.0; // characteristic length: s (contour mode) or d (fallback)
  double side = 0.0;    // window side = 4 * charLen
  bool contourMode = false;
  double sGrid = 0.0;  // length of nearest source-isobath segment
  double dGrid = 0.0;  // distance to nearest source datum
  double dcGrid = 0.0; // distance to nearest contour segment (large sentinel if no contours)
};

// s = length of the nearest contour segment; d = distance to the nearest source datum (contour vertex
// or Cartographic sounding; NeatlineSupport excluded — it is triangulation scaffolding, not data, 095).
// contourMode iff ANY source contour exists → side = 4*s; the fallback side = 4*d is used only on a
// contour-free chart. Tie-break by iteration order (lowest index) → deterministic.
[[nodiscard]] ProbeRegion probeRegion(const SparseChart &chart, Point center);

// A regular n×n node grid of values (row-major j*n+i) with per-axis world coords — input to the normal.
struct GridView
{
  const std::vector<double> &z;
  const std::vector<char> &valid;
  int n;
  const std::vector<double> &wx;
  const std::vector<double> &wy;
};

// Central-difference gradient (and validity) at node (i,j), using actual node world spacing; one-sided at
// the borders. ok=false if a needed neighbour is invalid. Pure — the probe's normal estimate, testable.
struct Grad2
{
  bool ok = false;
  double gx = 0.0, gy = 0.0;
};

[[nodiscard]] Grad2 centralGradient(const GridView &v, int i, int j);

} // namespace leadline
