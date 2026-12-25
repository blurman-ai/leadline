#pragma once

#include <array>
#include <utility>
#include <vector>

#include "geomorph/ring_topology.h"
#include "geomorph/segment_index.h"
#include "point.h"

namespace leadline
{

struct SparseChart;
struct TinField;

// A charted depth is not shallower than that (S-57 CATZOC A1).
[[nodiscard]] double surely(double depth);

// The lines of a chart, asked whether a stretch of a new line keeps to the water and how far it stays from them (#118).
class ChartedLines
{
public:
  // The edge of a land area counts as a coast also where the chart draws no line along it.
  // `surface` is the triangulation that the depths between the charted ones are read from.
  ChartedLines(const SparseChart &chart, const TinField &base, const TinField &surface);

  // No line is touched.
  [[nodiscard]] bool clear(Point a, Point b) const;

  // Only lines deeper than `level` are met between a and b. A line met at one of its vertices is met as well.
  [[nodiscard]] bool goesDown(Point a, Point b, double level) const;

  // Every line crossed on the way from a to b is deeper than the one before, the first one deeper than `level`. A bank
  // on the way, or the way out of a hole, crosses one isobath twice.
  [[nodiscard]] bool descends(Point a, Point b, double level) const;

  // Nowhere on the way is the chart as triangulated shallower than `least`; minus infinity is no limit.
  [[nodiscard]] bool holds(Point a, Point b, double least) const;

  // What the chart as triangulated tells along the way from a, where `reached` was the deepest so far. The way climbs
  // where that is shallower than a depth met before by more than it is uncertain, and a sounding or an isobath there
  // tells so. A side that is shallow only for the bank it ends on tells nothing: the bottom off a bank is not known.
  struct Descent
  {
    double reached;
    bool climbs = false;
  };
  [[nodiscard]] Descent descent(Point a, Point b, double reached) const;

  // No coast, quay or edge of land is met between a and b.
  [[nodiscard]] bool keepsOffCoast(Point a, Point b) const;

  // Nor does the way lie on land.
  [[nodiscard]] bool staysWet(Point a, Point b) const;

  [[nodiscard]] double distance(const std::array<double, 2> &p) const;
  [[nodiscard]] double distance(Point p) const;

  // The way from a to b keeps farther from the lines than p does: p lies in a cove of the way, as the middle of a
  // bridge between two points of one bank does. The circle without lines around its middle holds the whole way.
  [[nodiscard]] bool passesBy(Point a, Point p, Point b) const;

  // The straight way from a to b keeps as far from the lines as the middle of an evenly widening water would.
  [[nodiscard]] bool widensEvenly(Point a, Point b) const;

  // Place on the bridge a-b that is farthest from the lines: where the middle axis of the water crosses it (DEST,
  // appendix A). The middle of a bridge that runs askew is not on the axis.
  [[nodiscard]] Point middleOf(Point a, Point b) const;

private:
  struct Met
  {
    double at; // share of the way
    double depth;
    double told; // as `sideTold_`
  };

  void addSides(const TinField &surface);
  // Sides of triangles that the way from a to b meets, in order, without those at a.
  [[nodiscard]] std::vector<Met> sidesMet(Point a, Point b) const;

  std::vector<std::pair<Point, Point>> lines_;
  std::vector<double> depth_; // minus infinity for coast and quays
  SegmentIndex index_;
  AreaIndex land_;
  std::vector<std::pair<Point, Point>> sides_; // of all triangles
  std::vector<std::pair<double, double>> sideDepth_;
  std::vector<double> sideTold_; // shallowest depth charted on it, but for its ends on the banks; infinity if none
  SegmentIndex sideIndex_;
};

} // namespace leadline
