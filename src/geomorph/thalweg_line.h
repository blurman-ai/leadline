#pragma once

#include <cstdint>
#include <vector>

#include "point.h"

namespace leadline
{

enum class ThalwegRank : std::uint8_t
{
  Channel = 0, // the middle of a channel (#255), the line on which its bed is laid (#258)
  Main = 1,    // from the head of a bay or a side valley to a deeper place
  Branch = 2,  // from another head to a line of rank Main
};

// What tells a stretch of a line.
enum class ThalwegSource : std::uint8_t
{
  Channel = 0, // two banks of a channel
  Depths = 1,  // charted depths at both ends, or on the way from one to a channel
  Shape = 2,   // only the shape of the water: no depth of the chart lies between its banks
};

// A line along which the bottom is expected to be deepest (#118). No depth is assigned and none is claimed.
struct ThalwegLine
{
  ThalwegRank rank = ThalwegRank::Main;
  std::vector<Point> line;           // from the head down; a channel from its near end
  std::vector<double> width;         // grid units, from bank to bank; 0 at a head and at a charted depth
  std::vector<ThalwegSource> source; // of the stretch that begins at the vertex; the last one repeats
  int joins = -1;                    // the line on which this one ends, or -1
};

} // namespace leadline
