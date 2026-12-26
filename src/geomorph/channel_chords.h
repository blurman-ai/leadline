#pragma once

#include <utility>
#include <vector>

#include "cdt.h"
#include "geomorph/channel_middle.h"

namespace leadline
{

struct IsobathPair;

// Closed ring edge i runs from ring[i] to the next vertex.
[[nodiscard]] std::vector<std::pair<Point, Point>> ringEdges(const std::vector<Point> &ring);

// Constrained triangulation of the ring of a channel alone.
struct RingMesh
{
  ConstrainedTriangulation ct;
  std::vector<int> first;                 // the first ring index of every vertex
  std::vector<std::pair<int, int>> edges; // of the ring, the lower vertex first
};

[[nodiscard]] RingMesh triangulateRing(const std::vector<Point> &ring);

// Those inside the ring.
[[nodiscard]] std::vector<int> waterTriangles(const IsobathPair &pair, const RingMesh &ring);

// A clear line across the water from one bank to the other, as ring indices.
using Chord = std::pair<int, int>;

// From the near end to the far one.
[[nodiscard]] std::vector<Chord> chordsAcross(const IsobathPair &pair, const RingMesh &ring);

// Midpoint of a chord and the width of the water there.
struct Midpoint
{
  Point at;
  double width = 0.0;
  bool inArm = false; // the chord joins two places of one bank
};

// The line through midpoints that follow each other, with steps of at most a quarter of the width.
[[nodiscard]] ChannelMiddle middleThrough(const IsobathPair &pair, const std::vector<Midpoint> &through);

} // namespace leadline
