#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

#include "cdt_input.h"
#include "point.h"
#include "quantizer.h"

namespace leadline::strip_detail
{

using GridKey = std::pair<std::int64_t, std::int64_t>;

// World-metre length of a grid displacement (per-axis Quantizer: grid units are not metres, 133).
inline double worldLen(const Quantizer &quant, double dxGrid, double dyGrid)
{
  return std::hypot(dxGrid / quant.scaleX(), dyGrid / quant.scaleY());
}

// Median world length of contour links (non-wall constraints) — the chart's own vertex spacing scale.
inline double medianLinkM(const CdtInput &in, const Quantizer &quant)
{
  std::vector<double> len;
  for (const ConstraintSegment &c : in.constraints)
  {
    if (c.wall)
    {
      continue;
    }
    const Point &a = in.nodes[static_cast<std::size_t>(c.u)];
    const Point &b = in.nodes[static_cast<std::size_t>(c.v)];
    len.push_back(worldLen(quant, a.x - b.x, a.y - b.y));
  }
  if (len.empty())
  {
    return 0.0;
  }
  std::sort(len.begin(), len.end());
  return len[len.size() / 2];
}

// Bucket key for world-metre spatial hash grids (deterministic std::map ordering).
inline GridKey worldCellKey(const Quantizer &quant, const Point &p, double cellM)
{
  const double wx = static_cast<double>(p.x) / quant.scaleX();
  const double wy = static_cast<double>(p.y) / quant.scaleY();
  return {static_cast<std::int64_t>(std::floor(wx / cellM)), static_cast<std::int64_t>(std::floor(wy / cellM))};
}

// Exact integer-grid coordinate set of existing mesh nodes for Steiner dedup.
inline std::set<GridKey> nodeKeySet(const std::vector<Point> &nodes)
{
  std::set<GridKey> taken;
  for (const Point &v : nodes)
  {
    taken.insert({v.x, v.y});
  }
  return taken;
}

// Exact ladder rung index, or -1 when depth is not a ladder rung.
inline int findLevelIndex(const std::vector<double> &levels, double depth)
{
  for (std::size_t i = 0; i < levels.size(); ++i)
  {
    if (levels[i] == depth)
    {
      return static_cast<int>(i);
    }
  }
  return -1;
}

} // namespace leadline::strip_detail
