#pragma once

#include <vector>

#include "contour_extract.h"
#include "contour_tin.h"

namespace leadline
{

// The isobath eye's "mathematician's numbers" for one stitched isobath family at one level
// (#122; born in the isobath_gate, shared with point_lab): a cartographer rejects zigzag, so the
// jaggedness (mean |turning angle|) and fragmentation (components, tiny noise islands) ARE the
// quality surface.
struct IsoStats
{
  std::size_t components = 0;
  int tiny = 0;           // stitched polylines shorter than 20 m ("noise islands")
  double lengthM = 0.0;   // total length, world meters
  double meanTurnDeg = 0; // mean |turning angle| per interior vertex; straight chain = 0
};

// Stats over stitched polylines of the segments; scale = grid units per world meter.
[[nodiscard]] IsoStats isoStats(const std::vector<Segment> &segs, double scale);

// IsoSeg (double grid) -> integer Segment (grid step is ~1 mm at scale 1000: sub-visual rounding),
// so stitching/length/turning reuse the one shared integer stitcher.
[[nodiscard]] std::vector<Segment> toSegments(const IsoLevel &iso);

} // namespace leadline
