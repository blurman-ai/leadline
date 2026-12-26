#pragma once

#include <cstddef>
#include <limits>
#include <vector>

#include "point.h"

namespace leadline
{

struct IsobathPair;

// Closest place on points[from..to): distance and position along it.
struct Foot
{
  double distance = std::numeric_limits<double>::infinity();
  double along = 0.0;
};

[[nodiscard]] Foot footOn(const std::vector<Point> &points, std::size_t from, std::size_t to, Point p);

// The middle of a channel with, at every vertex, the way from the near end and the width of the channel.
struct ChannelMiddle
{
  std::vector<Point> at;
  std::vector<double> along;
  std::vector<double> width;
};

// Chordal axis of the channel ring (Prasad 1997) with steps of at most a quarter of the width.
[[nodiscard]] ChannelMiddle channelMiddle(const IsobathPair &pair);

} // namespace leadline
