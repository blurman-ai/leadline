#pragma once

#include <cstddef>
#include <vector>

#include "chart.h"
#include "contour_tin.h"

namespace leadline
{
inline constexpr int kEncFactor = 10000000;

struct EncConfidence
{
  double mean;
  double minimum;
  EvidenceClass evidence;
};

struct EncContour
{
  double depth;
  std::vector<Point> vertices;
  std::vector<EncConfidence> confidence; // One entry per consecutive pair of vertices.
};

struct EncContours
{
  std::vector<EncContour> lines;
  std::size_t collapsed;
};

EncContours encContours(const SparseChart &chart, const std::vector<IsoLevel> &levels);
} // namespace leadline
