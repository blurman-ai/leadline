#include "cdt_input.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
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

struct NearestNonWall
{
  double distance = std::numeric_limits<double>::infinity();
  int source = -1;
};

using ActiveNearest = std::set<std::pair<double, int>>;

struct NearestSearch
{
  const Dcel *dcel = nullptr;
  const std::vector<std::vector<int>> *adjacency = nullptr;
  std::vector<NearestNonWall> *nearest = nullptr;
  ActiveNearest *active = nullptr;
};

void relaxNearestNonWall(const NearestSearch &search, double du, int u)
{
  std::vector<NearestNonWall> &nearest = *search.nearest;
  ActiveNearest &active = *search.active;
  const int sourceU = nearest[static_cast<std::size_t>(u)].source;
  for (const int v : (*search.adjacency)[static_cast<std::size_t>(u)])
  {
    const Point &a = search.dcel->vertices[static_cast<std::size_t>(u)];
    const Point &b = search.dcel->vertices[static_cast<std::size_t>(v)];
    const double length = std::hypot(static_cast<double>(a.x - b.x), static_cast<double>(a.y - b.y));
    const double candidate = du + length;
    NearestNonWall &target = nearest[static_cast<std::size_t>(v)];
    if (candidate < target.distance ||
        (candidate == target.distance && sourceU >= 0 && (target.source < 0 || sourceU < target.source)))
    {
      active.erase({target.distance, v});
      target = {candidate, sourceU};
      active.insert({target.distance, v});
    }
  }
}

// Multi-source Dijkstra from every non-wall chart node. Wall-only one-rings occur where dense wall
// polylines are themselves the only triangulation vertices; walking through those wall nodes keeps the
// copied depth tied to real chart depth evidence instead of leaving the input placeholder zero.
std::vector<NearestNonWall> nearestNonWallSources(const Dcel &dcel, const std::vector<bool> &wallNode)
{
  const int n = static_cast<int>(dcel.vertices.size());
  const auto adjacency = buildNodeAdjacency(dcel);
  std::vector<NearestNonWall> nearest(static_cast<std::size_t>(n));
  ActiveNearest active;
  for (int v = 0; v < n; ++v)
  {
    if (!wallNode[static_cast<std::size_t>(v)])
    {
      nearest[static_cast<std::size_t>(v)] = {0.0, v};
      active.insert({0.0, v});
    }
  }
  while (!active.empty())
  {
    const auto [du, u] = *active.begin();
    active.erase(active.begin());
    relaxNearestNonWall(NearestSearch{&dcel, &adjacency, &nearest, &active}, du, u);
  }
  return nearest;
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
  const auto nearest = nearestNonWallSources(dcel, in.wallNode);
  int resolved = 0;
  for (int v = 0; v < static_cast<int>(in.wallNode.size()); ++v)
  {
    const int source = nearest[static_cast<std::size_t>(v)].source;
    if (!in.wallNode[static_cast<std::size_t>(v)] || source < 0)
    {
      continue;
    }
    in.depth[static_cast<std::size_t>(v)] = in.depth[static_cast<std::size_t>(source)];
    ++resolved;
  }
  return resolved;
}

} // namespace leadline
