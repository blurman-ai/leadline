#pragma once

#include <vector>

#include "contour_types.h"
#include "geomorph/water_mesh.h"
#include "point.h"

namespace leadline
{

// A line of the shore that crosses another one, or itself, away from their common vertices.
struct CrossingShore
{
  int line = -1;
  int crosses = -1; // the longest line it crosses among those that stay; `line` if it crosses itself
};

// Charted shores never cross. Where two of them do, one is wrong and nothing in the chart tells which (#119).
// No triangulation holds both, so the shorter one is named here, for the caller to leave out and to report. The
// choice rests on length and position alone, not on the order of `lines`. A line that crosses itself is always named.
[[nodiscard]] std::vector<CrossingShore> findCrossingShores(const std::vector<std::vector<Segment>> &lines,
                                                            const GridMetric &metric);

} // namespace leadline
