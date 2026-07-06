#pragma once

#include <vector>

#include "chart.h"
#include "point.h"

namespace leadline
{

// One contour line at a single depth level: an ORDERED chain of grid vertices. closed = a ring
// (last vertex joins the first); open = an arc that leaves the chart at the domain boundary. Most
// real isobaths are open — they cross the sheet — so both are first-class nodes of the graph.
struct ContourLine
{
  double level;
  std::vector<Point> pts; // ordered; the duplicate endpoint of a closed ring is dropped
  bool closed;
};

// Contour graph of task 092 (step 1). Nodes = contour lines grouped by depth. Adjacency is GIVEN by
// the source chart, not reconstructed: isobaths sit on a discrete level ladder (e.g. 5,10,15,20 m)
// and two lines border a strip exactly when their levels are consecutive rungs. `levels` is that
// sorted ladder. Which POINT corresponds to which across a strip is the geometric question the
// correspondence methods (step 2) answer; this layer only says who is whose neighbour.
struct ContourGraph
{
  std::vector<ContourLine> lines;
  std::vector<double> levels;
};

[[nodiscard]] ContourGraph buildContourGraph(const SparseChart &chart);

// Levels adjacent to `level` on the ladder (shallower and/or deeper neighbour rung); empty if
// `level` is not a rung. This is the chart-given "who borders whom".
[[nodiscard]] std::vector<double> neighborLevels(const ContourGraph &g, double level);

} // namespace leadline
