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

// Return index of node p, creating it on first occurrence (dedup by exact coordinate).
// isWall marks node as wall ONLY on creation — one matching sounding/contour remains non-wall.
int addNode(CdtInput &in, NodeIndex &idx, const Point &p, double d, bool isWall)
{
  const auto key = std::make_pair(p.x, p.y);
  const auto it = idx.find(key);
  if (it != idx.end())
  {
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

std::int64_t sqDist(const Point &a, const Point &b)
{
  const std::int64_t dx = a.x - b.x;
  const std::int64_t dy = a.y - b.y;
  return dx * dx + dy * dy;
}

// Outgoing half-edges of every vertex (CSR: edges[start[v] .. start[v + 1]) ), ascending half-edge
// index inside each list. Built once per resolve: the one-ring walk below used to rescan every
// half-edge per wall node, i.e. O(wall nodes x half edges) — 1.5 s on GR4APP12, 66 s on a 559k-face chart.
struct VertexFans
{
  std::vector<int> start;
  std::vector<int> edges;
};

VertexFans buildVertexFans(const Dcel &dcel)
{
  VertexFans out;
  out.start.assign(dcel.vertices.size() + 1, 0);
  for (const HalfEdge &he : dcel.halfEdges)
  {
    if (he.origin >= 0 && he.origin < static_cast<int>(dcel.vertices.size()))
    {
      ++out.start[static_cast<std::size_t>(he.origin) + 1];
    }
  }
  for (std::size_t v = 1; v < out.start.size(); ++v)
  {
    out.start[v] += out.start[v - 1];
  }
  out.edges.resize(static_cast<std::size_t>(out.start.back()));
  std::vector<int> fill(out.start.begin(), out.start.end() - 1);
  for (std::size_t h = 0; h < dcel.halfEdges.size(); ++h)
  {
    const int origin = dcel.halfEdges[h].origin;
    if (origin >= 0 && origin < static_cast<int>(dcel.vertices.size()))
    {
      out.edges[static_cast<std::size_t>(fill[static_cast<std::size_t>(origin)]++)] = static_cast<int>(h);
    }
  }
  return out;
}

// Nearest NON-wall neighbor of node v via one-ring (half-edges starting at v); ties → smaller index.
// Same visiting order as the old full scan (ascending half-edge), so the choice is bit-identical.
int oneRingNearestNonWall(const Dcel &dcel, const VertexFans &fans, const std::vector<bool> &wallNode, int v)
{
  int best = -1;
  std::int64_t bestD2 = 0;
  const std::size_t from = static_cast<std::size_t>(fans.start[static_cast<std::size_t>(v)]);
  const std::size_t to = static_cast<std::size_t>(fans.start[static_cast<std::size_t>(v) + 1]);
  for (std::size_t slot = from; slot < to; ++slot)
  {
    const int w = halfEdgeDest(dcel, fans.edges[slot]);
    if (wallNode[static_cast<std::size_t>(w)])
    {
      continue;
    }
    const std::int64_t d2 =
        sqDist(dcel.vertices[static_cast<std::size_t>(v)], dcel.vertices[static_cast<std::size_t>(w)]);
    if (best < 0 || d2 < bestD2 || (d2 == bestD2 && w < best))
    {
      best = w;
      bestD2 = d2;
    }
  }
  return best;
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
  // 094 TEMPORARILY DISABLED: naive TIN built ONLY from soundings and isobaths — should not know about
  // walls (nor about shelves/DEM vertices). Wall as constraint gives wall-nodes → resolveWallNodeDepth
  // copies neighbor depth into them (terrace) and gap to contour (slivers). Detect wall LATER by
  // isobath densification + normal kink, not embed it. Code retained for geomorph discussion (054).
  for (const Wall &w : chart.walls) // EXPERIMENT wall-ON
  {
    for (std::size_t i = 0; i + 1 < w.line.size(); ++i)
    {
      addConstraint(in, idx, Segment{w.line[i], w.line[i + 1]}, 0.0, true);
    }
  }
  return in;
}

void resolveWallNodeDepth(const Dcel &dcel, CdtInput &in)
{
  if (std::none_of(in.wallNode.begin(), in.wallNode.end(), [](bool w) { return w; }))
  {
    return;
  }
  const VertexFans fans = buildVertexFans(dcel);
  for (int v = 0; v < static_cast<int>(in.wallNode.size()); ++v)
  {
    if (!in.wallNode[static_cast<std::size_t>(v)] || v + 1 >= static_cast<int>(fans.start.size()))
    {
      continue;
    }
    const int best = oneRingNearestNonWall(dcel, fans, in.wallNode, v);
    if (best >= 0)
    {
      in.depth[static_cast<std::size_t>(v)] = in.depth[static_cast<std::size_t>(best)];
    }
  }
}

} // namespace leadline
