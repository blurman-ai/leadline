#include "cdt_input.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "depare_contour.h"
#include "predicates.h"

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

std::vector<std::vector<int>> buildNodeAdjacency(const Dcel &dcel)
{
  std::vector<std::vector<int>> adjacency(dcel.vertices.size());
  for (std::size_t h = 0; h < dcel.halfEdges.size(); ++h)
  {
    const int u = dcel.halfEdges[h].origin;
    const int v = halfEdgeDest(dcel, static_cast<int>(h));
    if (u < 0 || v < 0)
    {
      continue;
    }
    adjacency[static_cast<std::size_t>(u)].push_back(v);
    adjacency[static_cast<std::size_t>(v)].push_back(u);
  }
  return adjacency;
}

std::int64_t sqDist(const Point &a, const Point &b)
{
  const std::int64_t dx = a.x - b.x;
  const std::int64_t dy = a.y - b.y;
  return dx * dx + dy * dy;
}

std::vector<int> wallReferenceNeighbors(const CdtInput &in)
{
  std::vector<int> ref(in.nodes.size(), -1);
  for (const ConstraintSegment &c : in.constraints)
  {
    if (!c.wall)
    {
      continue;
    }
    if (ref[static_cast<std::size_t>(c.u)] < 0 || c.v < ref[static_cast<std::size_t>(c.u)])
    {
      ref[static_cast<std::size_t>(c.u)] = c.v;
    }
    if (ref[static_cast<std::size_t>(c.v)] < 0 || c.u < ref[static_cast<std::size_t>(c.v)])
    {
      ref[static_cast<std::size_t>(c.v)] = c.u;
    }
  }
  return ref;
}

struct WallOneRingEvidence
{
  int positive = -1;
  int negative = -1;
  int nearest = -1;
};

void updateNearest(int &best, std::int64_t &bestD2, int candidate, std::int64_t d2)
{
  if (best < 0 || d2 < bestD2 || (d2 == bestD2 && candidate < best))
  {
    best = candidate;
    bestD2 = d2;
  }
}

// Nearest non-wall nodes around v, split by exact side of the incident wall segment v→ref. A non-wall
// neighbour on only one side means the other side is empty dry land under #107, not evidence to copy.
WallOneRingEvidence scanWallOneRing(const Dcel &dcel, const std::vector<std::vector<int>> &adjacency,
                                    const std::vector<bool> &wallNode, int v, int ref)
{
  WallOneRingEvidence out;
  std::int64_t posD2 = 0;
  std::int64_t negD2 = 0;
  std::int64_t nearestD2 = 0;
  const Point &pv = dcel.vertices[static_cast<std::size_t>(v)];
  const Point &pr = dcel.vertices[static_cast<std::size_t>(ref)];
  for (const int w : adjacency[static_cast<std::size_t>(v)])
  {
    if (wallNode[static_cast<std::size_t>(w)])
    {
      continue;
    }
    const Point &pw = dcel.vertices[static_cast<std::size_t>(w)];
    const std::int64_t d2 = sqDist(pv, pw);
    const int side = orient2d(pv, pr, pw);
    if (side > 0)
    {
      updateNearest(out.positive, posD2, w, d2);
    }
    else if (side < 0)
    {
      updateNearest(out.negative, negD2, w, d2);
    }
    updateNearest(out.nearest, nearestD2, w, d2);
  }
  return out;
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

int resolveWallNodeDepth(const Dcel &dcel, CdtInput &in)
{
  if (std::none_of(in.wallNode.begin(), in.wallNode.end(), [](bool w) { return w; }))
  {
    return 0;
  }
  const auto adjacency = buildNodeAdjacency(dcel);
  const std::vector<int> refs = wallReferenceNeighbors(in);
  int resolved = 0;
  for (int v = 0; v < static_cast<int>(in.wallNode.size()); ++v)
  {
    const int ref = refs[static_cast<std::size_t>(v)];
    if (!in.wallNode[static_cast<std::size_t>(v)] || ref < 0)
    {
      continue;
    }
    const WallOneRingEvidence evidence = scanWallOneRing(dcel, adjacency, in.wallNode, v, ref);
    if (evidence.positive < 0 || evidence.negative < 0 || evidence.nearest < 0)
    {
      continue; // empty dry side: coastline datum stays 0 until the format carries wall type
    }
    in.depth[static_cast<std::size_t>(v)] = in.depth[static_cast<std::size_t>(evidence.nearest)];
    ++resolved;
  }
  return resolved;
}

} // namespace leadline
