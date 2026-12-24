#pragma once

#include <vector>

#include "contour_types.h"
#include "geomorph/hard_lines.h"
#include "geomorph/water_mesh.h"

namespace leadline
{

// Short breaks in the isobaths of one level (#255). An isobath closes on itself or runs to a shore or the chart
// limit, so two loose ends that point at each other belong to one line. `lines` holds the isobath edges of the level
// (ShoreEdge::bothSides) and the shores, `chartLines` every isobath and shore of the chart. The result joins chart
// vertices and is constructed, never source geometry.
//
// Two ends are joined when each is the nearest loose end of the other, the link meets no charted line, and both lines
// run towards the link: within 45 degrees, measured over one length of the break so that a curled end does not decide.
// Distance and direction of the ends are the usual cues for broken contours. The banks of an open channel are square to
// the link between their ends and stay open.
[[nodiscard]] std::vector<Segment> findIsobathBreaks(const std::vector<ShoreEdge> &lines, const GridMetric &metric,
                                                     const HardLines &chartLines);

} // namespace leadline
