#pragma once

#include <vector>

#include "cdt.h"
#include "chart.h"
#include "dcel.h"
#include "point.h"

namespace leadline
{

// Input to constrained triangulation, assembled from sparse chart: nodes (soundings + contour
// vertices, deduplicated by exact coordinate) and constraints (contour segments —
// normal; wall links — wall). Indices in constraints reference nodes.
struct CdtInput
{
  std::vector<Point> nodes;
  std::vector<double> depth;  // node depth: sounding / contour level / 0 at wall (see resolve)
  std::vector<bool> wallNode; // true for node FIRST created by wall (depth is stub 0)
  std::vector<ConstraintSegment> constraints;
};

// Assemble CDT input from chart. Dedup by coordinate merges common endpoints of adjacent segments.
CdtInput cdtInputFromChart(const SparseChart &chart);

// Replace stub depths at wall nodes with depth of the nearest non-wall chart node reachable through
// the triangulation (shortest mesh path; deterministic ties). Wall-only one-rings must not keep the
// input placeholder zero in deep water. Returns how many wall nodes received chart-depth evidence.
// dcel.vertices must match in.nodes by index.
int resolveWallNodeDepth(const Dcel &dcel, CdtInput &in);

} // namespace leadline
