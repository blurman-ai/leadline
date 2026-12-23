#pragma once

#include <cstddef>
#include <vector>

#include "geomorph/water_mesh.h"
#include "point.h"

namespace leadline
{

// How far a shore changes its direction between two of its vertices (#119).
//
// The direction at a place is that of the chord over a window of fixed length along the shore, so a jag shorter than
// the window does not count as a side of a bay. The turn is the largest change from one window to a later one:
// from the steepest way into the land to the steepest way out of it. 0 is a straight shore, 180 are two
// parallel sides or a semicircle, more is a bay that widens behind its mouth. Between two places where an end of the
// window passes a vertex the direction changes monotonically, so only those places are looked at, and splitting a
// link changes nothing.
class ShoreTurn
{
public:
  // `line` has the water on its left and must outlive this object.
  ShoreTurn(const std::vector<Point> &line, const GridMetric &metric);

  // In degrees, between the vertices `start` and `end` for a window no longer than the shore between them.
  [[nodiscard]] double between(int start, int end, double windowM) const;

private:
  struct Vec
  {
    double x = 0.0;
    double y = 0.0;
  };

  [[nodiscard]] Vec along(std::size_t &link, double arcM) const;
  [[nodiscard]] double nextPlace(double at, double windowM, double last, std::size_t &back, std::size_t &front) const;

  const std::vector<Point> &line_;
  GridMetric metric_;
  std::vector<double> arc_;
};

} // namespace leadline
