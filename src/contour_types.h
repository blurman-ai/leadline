#pragma once

#include <vector>

#include "point.h"

namespace leadline
{

// Isobath segment between two vertices on integer grid.
struct Segment
{
  Point a;
  Point b;
};

// Isobath at one level: set of segments (marching squares does not stitch them into polylines).
struct Contour
{
  double level = 0.0;
  std::vector<Segment> segments;
};

} // namespace leadline
