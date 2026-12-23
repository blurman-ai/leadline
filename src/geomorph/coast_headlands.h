#pragma once

#include <vector>

#include "geomorph/water_mesh.h"
#include "point.h"

namespace leadline
{

// Headlands of one coast line at a series of window sizes (#119).
//
// The turn of the coast at a vertex is measured between two points of the line one window away on either side,
// so it belongs to the shape and not to the vertices: splitting a link changes nothing. A headland of a window
// is a seaward extremum of that turn (Swirad & Rees 2015). No single window fits all bays: a window longer than
// a bay hides it. Every window from the finest upwards, doubling each time, is therefore searched, and each
// headland is then followed from its own window down to the finest one, which puts it on the corner itself
// (coarse-to-fine tracking, Witkin 1983).
struct HeadlandLevel
{
  double windowM = 0.0;
  std::vector<int> vertices; // ascending
};

struct HeadlandRules
{
  double minTurnDeg = 15.0;
  double finestWindowM = 0.0;
};

// `line` has the water on its left; a closed line repeats its first vertex at the end.
[[nodiscard]] std::vector<HeadlandLevel> findHeadlands(const std::vector<Point> &line, const GridMetric &metric,
                                                       const HeadlandRules &rules);

} // namespace leadline
