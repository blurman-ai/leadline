#pragma once

#include <functional>
#include <vector>

#include "geomorph/channel_middle.h"

namespace leadline
{

struct IsobathPair;

// A line through the water of a channel. An end is open where water goes on past it.
struct ChannelWay
{
  ChannelMiddle middle;
  bool frontOpen = false;
  bool backOpen = false;
};

// Greatest depth that the chart has on the straight way from a to b.
using DeepestAcross = std::function<double(Point, Point)>;

// The lines of a channel (#281), a line before the ones that end on it. The middle runs between the two banks (#255);
// where an arm between two parts of one bank leaves it, the line that comes from the deeper side goes on into the arm
// if the way there is deeper than along the channel, and the rest of the middle joins it. Without such an arm this is
// channelMiddle() alone. The bed of the channel stays on that one (#258).
[[nodiscard]] std::vector<ChannelWay> channelWays(const IsobathPair &pair, const DeepestAcross &deepest);

} // namespace leadline
