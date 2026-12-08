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

// Replace stub depths only at wall nodes with non-wall chart evidence on BOTH geometric sides of the
// incident wall segment (nearest such neighbour, deterministic ties). If one side is empty, that side is
// dry land under the #107 coastline rule and the wall node intentionally remains at datum 0; the chart
// format does not yet distinguish COALNE from SLCONS/quay walls. Returns how many wall nodes were copied.
// dcel.vertices must match in.nodes by index.
int resolveWallNodeDepth(const Dcel &dcel, CdtInput &in);

} // namespace leadline
