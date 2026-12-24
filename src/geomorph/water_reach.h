#pragma once

#include <array>
#include <functional>
#include <vector>

#include "geomorph/water_mesh.h"
#include "point.h"

namespace leadline
{

// Water between two shores that face each other (#119): a river, a strait, an arm of a fork.
struct WaterReach
{
  static constexpr int kClosure = -1; // constructed straight edge: an open end or a side mouth

  // Edge from `from` to the start of the following edge. `shore` indexes the caller's shore edges.
  struct Edge
  {
    Point from;
    int shore = kClosure;
  };

  // One triangle of the channel, crossed from bank to bank.
  struct Slice
  {
    std::array<Point, 3> corners; // counter-clockwise
    double lengthM = 0.0;
    double widthM = 0.0;
  };

  std::vector<Edge> ring;     // counter-clockwise: one bank, the far end, the other bank, the near end
  std::size_t farEnd = 0;     // ring index of the first vertex of the second bank
  bool nearOpen = false;      // the last edge closes the near end; otherwise the banks join in a head
  bool farOpen = false;       // edge farEnd - 1 closes the far end
  double lengthM = 0.0;       // along the reach: channel area divided by the local width, summed
  double facingLengthM = 0.0; // the part of lengthM along which both banks run
  double areaM2 = 0.0;        // channel triangles only, without coves behind the banks
  double minWidthM = 0.0;     //
  double maxWidthM = 0.0;     //
  std::vector<Slice> course;  // from the near end to the far end; the lengths add up to lengthM
};

// Place where the ends of reaches meet: a fork, or an end at the side mouth of another reach.
struct ReachJunction
{
  struct End
  {
    int reach = -1; // index into WaterReachSet::reaches; -1 for water that is no accepted reach
    Point a;        // the closure of that reach, or the side of the junction where it runs through
    Point b;
    bool through = false; // the reach does not end here: it is a wider reading that also covers the junction
  };

  std::vector<End> ends;
  std::vector<WaterReach::Edge> ring; // water between the ends, counter-clockwise; empty if the ends coincide
};

struct WaterReachRules
{
  double maxBankFlareDeg = 90.0;
  double minBranchArcRatio = 3.0;
  double minForkWidthRatio = 0.5;
  double minElongation = 1.2;
  double minLengthM = 0.0;
  double smallestIslandM = 0.0; // first step of the island scale series; 0 reads the shore with all islands only
};

struct WaterReachSet
{
  std::vector<WaterReach> reaches;
  std::vector<ReachJunction> junctions;
  int unchartedReaches = 0; // reaches mostly outside the charted depth areas, such as a notch in the chart limits
  int unlinkedEnds = 0;     // reach ends at a junction that another island scale describes with other closures
  int unusableRings = 0;    // reaches dropped because a shore touches itself or a closure meets a shore
};

// What the search needs to know about the chart beyond its shores. Called from several threads at once.
struct ChartQueries
{
  std::function<bool(Point, Point)> closureClear;     // a straight closure meets no shore, islands included
  std::function<bool(Point, Point, Point)> isCharted; // the centre of a water triangle lies in a depth area
};

[[nodiscard]] WaterReachSet findWaterReaches(const std::vector<ShoreEdge> &shore, const GridMetric &metric,
                                             const WaterReachRules &rules, const ChartQueries &chart);

} // namespace leadline
