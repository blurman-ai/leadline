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
  std::vector<Point> line;       // from the near end to the far end; free points, not chart vertices
  std::vector<double> depth;     // positive down; NaN where the chart itself shapes the section or no sounding tells
  std::vector<double> most;      // no deeper than this: see below; NaN where `depth` is
  std::vector<double> charted{}; // what the triangles of the chart say there
};

// Beds of the channels among `pairs`. The middle is the chordal axis of the channel ring (Prasad 1997). A bed is laid
// only where it cuts a triangle edge from one charted line to another, and each such edge is cut once, by the deepest
// channel that crosses it: a channel inside another follows the deep water to the outer bank of a bend. The line keeps
// to the water along its banks, off islands, and stops where the soundings are shallower than the walls.
// The depth is a profile along the line, fitted to the soundings of the channel: a sounding off the middle is read
// through a parabolic section between the walls, so one close to a wall says little about the bed. The smoothing is
// chosen by leave-one-out (Craven & Wahba 1979). The bed is never below the deeper of the two soundings next to the
// place along the channel, at whatever distance they are, nor, outside a deeper isobath that it crosses, below that
// isobath, unless a sounding out there is; and farther than one width past the outermost ones it has no depth, nor
// where the chart's own triangles tell left-out soundings better than the profile. `base` is the triangulation of the
// chart as charted. Nothing here is a charted depth; the caller must not fix it.
[[nodiscard]] std::vector<ChannelBed> findChannelBeds(const SparseChart &chart, const TinField &base,
                                                      const std::vector<IsobathPair> &pairs);

} // namespace leadline
