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

// Replace stub-0 at wall nodes with depth of nearest NON-wall neighbor via one-ring DCEL
// (edge length squared; ties → smaller index). Otherwise 0 in deep water gives false "spike".
// Deterministic, from chart (not truth). dcel.vertices must match in.nodes by index.
void resolveWallNodeDepth(const Dcel &dcel, CdtInput &in);

} // namespace leadline
