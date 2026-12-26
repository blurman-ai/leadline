#pragma once

#include <vector>

#include "cdt.h"
#include "chart.h"
#include "point.h"

namespace leadline
{

// Input to constrained triangulation, assembled from sparse chart: nodes (soundings + contour
// vertices, deduplicated by exact coordinate) and constraints (contour segments —
// normal; wall links — wall). Indices in constraints reference nodes.
struct CdtInput
{
  std::vector<Point> nodes;
  std::vector<double> depth;  // node depth: sounding / contour level / typed wall dry-side depth
  std::vector<bool> wallNode; // true for a node lying on a wall constraint
  std::vector<ConstraintSegment> constraints;
  std::size_t partialShoreOverlaps = 0; // unmatched LAND edges with collinear partial DEPARE/WALL overlap (#263)
};

// Assemble CDT input from chart. Dedup by coordinate merges common endpoints of adjacent segments.
CdtInput cdtInputFromChart(const SparseChart &chart);

} // namespace leadline
