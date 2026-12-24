#pragma once

#include <vector>

#include "point.h"

namespace leadline
{

struct IsobathPair;
struct SparseChart;
struct TinField;

// Bed of one channel or of a piece of it (#258): a line along the middle with an estimated depth at every vertex.
struct ChannelBed
{
  std::vector<Point> line;     // from the near end to the far end; free points, not chart vertices
  std::vector<double> depth;   // positive down; NaN where the chart itself shapes the section or no sounding tells
  std::vector<double> charted; // what the triangles of the chart say there
};

// Beds of the outermost channels among `pairs`. The middle is the chordal axis of the channel ring (Prasad 1997), one
// vertex per half width. The depth is a profile along it, fitted to the soundings of the channel: a sounding off the
// middle is read through a parabolic section between the walls, so one close to a wall says little about the bed. The
// smoothing is chosen by leave-one-out (Craven & Wahba 1979) and the bed is never below the deepest sounding.
// Farther than one width past the outermost soundings it has no depth.
// Where the chart's own triangles tell left-out soundings better than the profile, only the pieces are kept that cross
// a triangle edge from one charted line to another, and they have no depths. `base` is the triangulation of the chart
// as charted. Nothing here is a charted depth; the caller must not fix it.
[[nodiscard]] std::vector<ChannelBed> findChannelBeds(const SparseChart &chart, const TinField &base,
                                                      const std::vector<IsobathPair> &pairs);

} // namespace leadline
