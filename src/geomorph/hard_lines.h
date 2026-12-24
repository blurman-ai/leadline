#pragma once

#include <vector>

#include "contour_types.h"
#include "geomorph/segment_index.h"
#include "point.h"

namespace leadline
{

// Lines that no closure may touch, indexed for exact contact queries.
struct HardLines
{
  std::vector<Segment> segs;
  SegmentIndex index;
};

[[nodiscard]] HardLines indexHardLines(std::vector<Segment> segs);

// The segment touches the closure a-b elsewhere than in a common end.
[[nodiscard]] bool blocksClosure(const Segment &s, Point a, Point b);

// Exact contact invariant: apart from the hard segments incident to its endpoints the closure touches
// no hard line. This rejects every crossing; it also rejects a tangent closure, which is a
// documented false-negative class. An incident segment may share only that endpoint.
[[nodiscard]] bool closureClear(Point a, Point b, const HardLines &hard);

} // namespace leadline
