#pragma once

#include <vector>

#include "chart.h"
#include "contour_types.h"
#include "geomorph/contour_graph.h"

namespace leadline
{

// Thinned chart (the hidden rung's Contour removed) plus that level's stitched reference lines and
// raw segments. Soundings, other rungs, DEPARE and walls are untouched.
struct HoldoutChart
{
  SparseChart chart;
  std::vector<ContourLine> referenceLines;
  std::vector<Segment> referenceSegments;
  double level = 0.0;
};

[[nodiscard]] HoldoutChart holdOutLevel(const SparseChart &chart, double level);

} // namespace leadline
