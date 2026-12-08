#include "cdt_input.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "depare_contour.h"

namespace leadline
{

namespace
{

using NodeIndex = std::map<std::pair<std::int64_t, std::int64_t>, int>;

// Return index of node p, creating it on first occurrence (dedup by exact coordinate). A coordinate
// shared with a sounding/contour is still a wall node: the wall owns the dry side of the vertical step.
int addNode(CdtInput &in, NodeIndex &idx, const Point &p, double d, bool isWall)
{
  const auto key = std::make_pair(p.x, p.y);
  const auto it = idx.find(key);
  if (it != idx.end())
  {
    in.wallNode[it->second] = in.wallNode[it->second] || isWall;
    return it->second;
  }
  const int id = static_cast<int>(in.nodes.size());
  in.nodes.push_back(p);
  in.depth.push_back(d);
  in.wallNode.push_back(isWall);
  idx.emplace(key, id);
  return id;
}

void addConstraint(CdtInput &in, NodeIndex &idx, const Segment &seg, double d, bool wall)
{
  const int ia = addNode(in, idx, seg.a, d, wall);
  const int ib = addNode(in, idx, seg.b, d, wall);
  if (ia != ib) // skip degenerate (zero-length) segment
  {
    in.constraints.push_back(ConstraintSegment{ia, ib, wall});
  }
}

void addWalls(CdtInput &in, NodeIndex &idx, const std::vector<Wall> &walls)
{
  for (const Wall &w : walls)
  {
    const double dryDepth = wallDryDepth(w);
    for (std::size_t i = 0; i + 1 < w.line.size(); ++i)
    {
      addConstraint(in, idx, Segment{w.line[i], w.line[i + 1]}, dryDepth, true);
    }
  }
  // At a shared wall vertex, use the highest dry side (the smallest positive-down depth). This is
  // deterministic and independent of wall order where a quay meets the zero-datum coastline.
  for (const Wall &w : walls)
  {
    const double dryDepth = wallDryDepth(w);
    for (const Point &p : w.line)
    {
      const auto it = idx.find({p.x, p.y});
      if (it != idx.end() && dryDepth < in.depth[it->second])
      {
        in.depth[it->second] = dryDepth;
      }
    }
  }
}

} // namespace

CdtInput cdtInputFromChart(const SparseChart &chart)
{
  CdtInput in;
  NodeIndex idx;
  for (const Sounding &s : chart.soundings)
  {
    addNode(in, idx, s.pos, s.depth, false);
  }
  // Isobaths: original DEPCNT. If missing — recover from DEPARE boundaries (S-57 UOC §5.4.3):
  // edge of two adjacent DEPARE = isobath at range boundary. This way DEPARE-only charts also carry TIN.
  std::vector<Contour> fromDepare;
  if (chart.contours.empty())
  {
    fromDepare = contoursFromDepare(chart.depare);
  }
  const std::vector<Contour> &contours = chart.contours.empty() ? fromDepare : chart.contours;
  for (const Contour &c : contours)
  {
    for (const Segment &seg : c.segments)
    {
      addConstraint(in, idx, seg, c.level, false);
    }
  }
  addWalls(in, idx, chart.walls);
  return in;
}

} // namespace leadline
