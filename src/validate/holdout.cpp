#include "validate/holdout.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace leadline
{

namespace
{

constexpr double kEps = 1e-9;

void widenHeldOutDepares(SparseChart &chart, double level)
{
  double l1 = -1e30;
  double l2 = 1e30;
  for (const Contour &c : chart.contours)
  {
    if (c.level < level - kEps)
      l1 = std::max(l1, c.level);
    if (c.level > level + kEps)
      l2 = std::min(l2, c.level);
  }
  auto drop = [level, l1, l2](DeparePolygon &dp)
  {
    if (std::abs(dp.zmax - level) <= kEps)
    {
      if (l2 > 1e29)
        return true;
      dp.zmax = l2;
    }
    if (std::abs(dp.zmin - level) <= kEps)
    {
      if (l1 < -1e29)
        return true;
      dp.zmin = l1;
    }
    return false;
  };
  chart.depare.erase(std::remove_if(chart.depare.begin(), chart.depare.end(), drop), chart.depare.end());
}
} // namespace

HoldoutChart holdOutLevel(const SparseChart &chart, double level)
{
  HoldoutChart out;
  out.level = level;
  out.chart = chart;
  const ContourGraph fullGraph = buildContourGraph(chart);
  for (const ContourLine &line : fullGraph.lines)
  {
    if (std::abs(line.level - level) <= kEps)
    {
      out.referenceLines.push_back(line);
    }
  }
  for (const Contour &c : chart.contours)
  {
    if (std::abs(c.level - level) <= kEps)
    {
      out.referenceSegments.insert(out.referenceSegments.end(), c.segments.begin(), c.segments.end());
    }
  }
  out.chart.contours.erase(std::remove_if(out.chart.contours.begin(), out.chart.contours.end(),
                                          [level](const Contour &c) { return std::abs(c.level - level) <= kEps; }),
                           out.chart.contours.end());
  widenHeldOutDepares(out.chart, level);
  return out;
}

} // namespace leadline
