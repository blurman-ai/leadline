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

// Keep untyped wall nodes at coastline datum 0. The current chart format does not distinguish COALNE
// from SLCONS/quay walls, and geometry must not infer that type from neighbouring depths; typed wall
// heights belong to #192. Returns how many wall nodes were copied from neighbours (currently always 0).
// The Dcel parameter remains part of the legacy call protocol until #192 removes that leak.
int resolveWallNodeDepth(const Dcel &dcel, CdtInput &in);

} // namespace leadline
