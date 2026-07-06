#include "geomorph/contour_graph.h"

#include <algorithm>
#include <set>
#include <utility>

#include "contour_generalize.h"

namespace leadline
{

ContourGraph buildContourGraph(const SparseChart &chart)
{
  ContourGraph g;
  std::set<double> ladder;
  for (const Contour &c : chart.contours)
  {
    ladder.insert(c.level);
    for (std::vector<Point> &chain : stitchSegments(c.segments))
    {
      if (chain.size() < 2)
      {
        continue;
      }
      const bool closed = chain.front() == chain.back();
      if (closed)
      {
        chain.pop_back(); // drop duplicate endpoint; ring order preserved
        if (chain.size() < 3)
        {
          continue; // degenerate ring
        }
      }
      g.lines.push_back(ContourLine{c.level, std::move(chain), closed});
    }
  }
  g.levels.assign(ladder.begin(), ladder.end());
  return g;
}

std::vector<double> neighborLevels(const ContourGraph &g, double level)
{
  std::vector<double> out;
  const auto it = std::find(g.levels.begin(), g.levels.end(), level);
  if (it == g.levels.end())
  {
    return out;
  }
  if (it != g.levels.begin())
  {
    out.push_back(*(it - 1));
  }
  if (it + 1 != g.levels.end())
  {
    out.push_back(*(it + 1));
  }
  return out;
}

} // namespace leadline
