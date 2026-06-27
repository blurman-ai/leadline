#pragma once

#include <vector>

#include "chart.h"
#include "point.h"

namespace leadline
{

// Closed ring of isobath at one level (stitched from marching-segments of chart). ring — vertices in
// order, closed (last connects to first).
struct ContourLoop
{
  double level = 0.0;
  std::vector<Point> ring;
};

// Stitch chart contour segments into CLOSED loops (open chains at domain boundary discarded).
// Deterministic (traversal in segment order). Endpoints match exactly (integer grid).
[[nodiscard]] std::vector<ContourLoop> stitchLoops(const SparseChart &chart);

// Point p inside ring (ray casting, odd number of intersections). Boundary behavior unspecified.
[[nodiscard]] bool pointInLoop(const std::vector<Point> &ring, Point p);

} // namespace leadline
