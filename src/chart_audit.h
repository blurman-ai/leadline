#pragma once

#include <cstdint>
#include <vector>

#include "chart.h"
#include "point.h"

namespace leadline
{

// Which other chart feature supplied the shallower depth at a shared vertex. The TIN holds one node
// per exact coordinate; shallower depth wins (shoal-safe, independent of chart block order).
enum class SharedFeature : std::uint8_t
{
  ContourLevel = 0,
  Sounding = 1,
  Wall = 2,
};

// One charted contour vertex that cannot carry its own level in the TIN because another chart feature
// shares the exact coordinate with a smaller depth.
struct ContourDepthConflict
{
  Point pos;
  double contourLevel = 0.0;
  double nodeDepth = 0.0;
  SharedFeature shared = SharedFeature::ContourLevel;
};

// Ingest honesty census: every non-degenerate charted contour segment must be committed as a
// constraint (never silently dropped). Mixed-depth segments are still constraints, but an endpoint
// carries another feature's shallower depth, so intermediate isobaths meet that charted edge.
struct ChartIngestAudit
{
  int contourSegments = 0;
  int contourConstraints = 0;
  int degenerateSegments = 0;
  int uncommittedSegments = 0;
  int mixedDepthSegments = 0;
  std::vector<ContourDepthConflict> conflicts;
};

[[nodiscard]] ChartIngestAudit auditChartIngest(const SparseChart &chart);

} // namespace leadline
