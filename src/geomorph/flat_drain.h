#pragma once

#include <array>
#include <functional>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include "point.h"

namespace leadline
{

struct SparseChart;
struct TinField;

// Where a way down goes over: a charted vertex, or the middle of a side that joins two vertices of one charted line
// across the water ("bridge"). No depth is known on a bridge, only that the bottom is not above its banks.
struct DrainNode;
// Whether water can go straight from one place to the other: not over land, nor over what is shallower than both.
using WetBetween = std::function<bool(const DrainNode &, const DrainNode &)>;

struct DrainNode
{
  Point at;
  Point a; // ends of the bridge; the vertex itself otherwise
  Point b;
  double width = 0.0;               // of a bridge, its length; 0 at a vertex
  double depth = 0.0;               // charted; NaN on a bridge
  std::array<int, 2> banks{-1, -1}; // numbers of the lines that a bridge joins
  double told = 0.0;                // charted here: the depth of a vertex, the level of the lines that a bridge joins
  double bank = 0.0; // what the bottom here is surely not above: level of the drain, of a deeper isobath, a sounding
  int next = -1;     // towards the outlet, -1 at one
  double way = std::numeric_limits<double>::infinity();   // length to the outlet
  double pass = -std::numeric_limits<double>::infinity(); // shallowest charted depth on that way; minus infinity where
                                                          // a bridge is on it
  bool ends = false; // on a deeper isobath or where the chart ends: no way goes on from here
};

// A corner of a line of the chart from which water leads away: a flat triangle with two sides on the line.
struct DrainHead
{
  Point at;
  int node = -1; // its only bridge
};

// The water between two charted lines at one level, with the way down from every place to the nearest outlet.
struct FlatDrain
{
  double level = 0.0; // of the lines; minus infinity for coast and quays
  double least = 0.0; // as in the rules
  std::vector<DrainNode> nodes;
  std::vector<DrainHead> heads;
  std::vector<std::vector<int>> links; // per node: where water can go from there

  // A line has been laid along these nodes: ways that are shorter to it than to their outlet lead to it from now on.
  void leadTo(const std::vector<int> &line, const WetBetween &descends);
};

// An outlet known to the caller: length still to go to it from a place, or nothing.
using OutletAt = std::function<std::optional<double>(const DrainNode &)>;

// What the caller knows of the water.
struct DrainRules
{
  OutletAt outlet;
  WetBetween wet;
  WetBetween descends = [](const DrainNode &, const DrainNode &) { return true; }; // from the first to the second
  double least = 0.0;                                                              // length of the shortest line drawn
};

// Drains of all parts of the chart, the shallowest level first (Favalli & Pareschi 2004, DEST: flat triangles, their
// skeleton and the end at a deeper vertex). Of two ways the one whose shallowest charted place is deeper is taken, then
// the shorter one. Outlets are the deeper isobaths of the part, soundings that no triangle joins to its banks, places
// named by `rules`, and in a closed part without any of them its deepest sounding. Coast and quays bank any water,
// also where an isobath of 0 m lies beside them: the ground between is not flat. Where the chart ends there is no bank:
// a triangle there tells nothing, no head lies there, and a way that meets a depth there has left the chart. `offLand`
// holds 1 per triangle that does not lie on land.
[[nodiscard]] std::vector<FlatDrain> flatDrains(const SparseChart &chart, const TinField &base,
                                                const std::vector<char> &offLand, const DrainRules &rules);

} // namespace leadline
