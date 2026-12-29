#include "cdt_input.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "chart_audit.h"
#include "depare_contour.h"

namespace leadline
{

namespace
{

using NodeIndex = std::map<std::pair<std::int64_t, std::int64_t>, int>;

// Return index of node p, creating it on first occurrence (dedup by exact coordinate). A coordinate
// shared with a sounding/contour/wall keeps one depth: the shallower value wins (shoal-safe and
// independent of chart block order). It is still a wall node whenever any feature marks it so.
int addNode(CdtInput &in, NodeIndex &idx, const Point &p, double d, bool isWall)
{
  const auto key = std::make_pair(p.x, p.y);
  const auto it = idx.find(key);
  if (it != idx.end())
  {
    in.wallNode[it->second] = in.wallNode[it->second] || isWall;
    in.depth[it->second] = std::min(in.depth[it->second], d);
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

using EdgeCoords = std::pair<std::pair<std::int64_t, std::int64_t>, std::pair<std::int64_t, std::int64_t>>;

EdgeCoords canonicalEdge(const Point &a, const Point &b)
{
  const auto pa = std::make_pair(a.x, a.y);
  const auto pb = std::make_pair(b.x, b.y);
  return pa < pb ? EdgeCoords{pa, pb} : EdgeCoords{pb, pa};
}

std::set<EdgeCoords> collectWallEdges(const SparseChart &chart)
{
  std::set<EdgeCoords> wallEdges;
  for (const Wall &w : chart.walls)
  {
    for (std::size_t i = 0; i + 1 < w.line.size(); ++i)
    {
      if (w.line[i] != w.line[i + 1])
      {
        wallEdges.insert(canonicalEdge(w.line[i], w.line[i + 1]));
      }
    }
  }
  return wallEdges;
}

// Shallowest safe foot depth (max(0, DRVAL1)) for each DEPARE/DRGARE boundary edge.
std::map<EdgeCoords, double> collectDepareFoot(const SparseChart &chart)
{
  std::map<EdgeCoords, double> depareFoot;
  for (const DeparePolygon &d : chart.depare)
  {
    const double foot = (std::isfinite(d.zmin) && d.zmin > 0.0) ? d.zmin : 0.0;
    for (const Segment &s : d.boundary)
    {
      if (s.a != s.b)
      {
        const EdgeCoords key = canonicalEdge(s.a, s.b);
        const auto [it, inserted] = depareFoot.emplace(key, foot);
        if (!inserted && foot < it->second)
        {
          it->second = foot;
        }
      }
    }
  }
  return depareFoot;
}

using LineKey = std::tuple<std::int64_t, std::int64_t, __int128>;
using Span = std::pair<std::int64_t, std::int64_t>;
using LineIndex = std::map<LineKey, std::vector<Span>>;

std::pair<LineKey, Span> edgeLineSpan(const Point &a, const Point &b)
{
  std::int64_t dx = b.x - a.x;
  std::int64_t dy = b.y - a.y;
  const std::int64_t g = std::gcd(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy);
  dx /= g;
  dy /= g;
  if (dx < 0 || (dx == 0 && dy < 0))
  {
    dx = -dx;
    dy = -dy;
  }
  const __int128 c = static_cast<__int128>(dx) * a.y - static_cast<__int128>(dy) * a.x;
  const std::int64_t t0 = dx != 0 ? a.x : a.y;
  const std::int64_t t1 = dx != 0 ? b.x : b.y;
  return {{dx, dy, c}, t0 < t1 ? Span{t0, t1} : Span{t1, t0}};
}

LineIndex indexEdgeLines(const std::set<EdgeCoords> &edges)
{
  LineIndex out;
  for (const EdgeCoords &e : edges)
  {
    const Point a{e.first.first, e.first.second};
    const Point b{e.second.first, e.second.second};
    auto [key, span] = edgeLineSpan(a, b);
    out[key].push_back(span);
  }
  return out;
}

bool hasCollinearOverlap(const LineIndex &index, const Point &a, const Point &b)
{
  const auto [key, span] = edgeLineSpan(a, b);
  const auto it = index.find(key);
  if (it == index.end())
  {
    return false;
  }
  return std::any_of(it->second.begin(), it->second.end(), [&span](const Span &s)
                     { return std::max(span.first, s.first) < std::min(span.second, s.second); });
}

LineIndex indexDepareLines(const std::map<EdgeCoords, double> &depareFoot)
{
  LineIndex out;
  for (const auto &[key, _] : depareFoot)
  {
    const Point a{key.first.first, key.first.second};
    const Point b{key.second.first, key.second.second};
    auto [lineKey, span] = edgeLineSpan(a, b);
    out[lineKey].push_back(span);
  }
  return out;
}

struct ShoreMatchContext
{
  const std::set<EdgeCoords> &wallEdges;
  const std::map<EdgeCoords, double> &depareFoot;
  const LineIndex &wallLines;
  const LineIndex &depareLines;
  std::set<EdgeCoords> seen;
  int sourceNodes;
};

int shoreNode(CdtInput &in, NodeIndex &idx, Point p, double depth, int sourceNodes)
{
  const auto it = idx.find({p.x, p.y});
  if (it != idx.end() && it->second < sourceNodes)
  {
    in.wallNode[it->second] = true;
    return it->second;
  }
  return addNode(in, idx, p, depth, true);
}

void processLandShoreSegment(CdtInput &in, NodeIndex &idx, const Segment &s, ShoreMatchContext &ctx)
{
  if (s.a == s.b)
  {
    return;
  }
  const EdgeCoords key = canonicalEdge(s.a, s.b);
  if (!ctx.seen.insert(key).second || ctx.wallEdges.count(key) != 0)
  {
    return;
  }
  if (hasCollinearOverlap(ctx.wallLines, s.a, s.b))
  {
    ++in.partialShoreOverlaps;
  }
  else if (const auto depIt = ctx.depareFoot.find(key); depIt != ctx.depareFoot.end())
  {
    const int a = shoreNode(in, idx, s.a, depIt->second, ctx.sourceNodes);
    const int b = shoreNode(in, idx, s.b, depIt->second, ctx.sourceNodes);
    in.constraints.push_back({a, b, true});
  }
  else if (hasCollinearOverlap(ctx.depareLines, s.a, s.b))
  {
    ++in.partialShoreOverlaps;
  }
}

// #263: Under S-57 App. B.1 Group 1, a LAND edge shared with DEPARE/DRGARE separates land from water
// (not an open pile pier over water). Add any such edge lacking a WALL using the safe foot depth
// max(0, DRVAL1) of the adjacent depth area(s). Charted depths outrank these bounds (D4).
// Exact integer line-overlap check counts partial overlaps and prevents duplicate constraints on WALL.
void addMissingLandShore(CdtInput &in, NodeIndex &idx, const SparseChart &chart, int sourceNodes)
{
  if (chart.land.empty() || chart.depare.empty())
  {
    return;
  }
  const std::set<EdgeCoords> wallEdges = collectWallEdges(chart);
  const std::map<EdgeCoords, double> depareFoot = collectDepareFoot(chart);
  const LineIndex wallLines = indexEdgeLines(wallEdges);
  const LineIndex depareLines = indexDepareLines(depareFoot);
  ShoreMatchContext ctx{wallEdges, depareFoot, wallLines, depareLines, {}, sourceNodes};
  for (const LandArea &l : chart.land)
  {
    for (const Segment &s : l.boundary)
    {
      processLandShoreSegment(in, idx, s, ctx);
    }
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

// Preserve a charted water contact where the planar index also carries a quay top.
std::map<int, double> quayContacts(const CdtInput &in, const NodeIndex &idx, const SparseChart &chart)
{
  std::map<int, double> depths;
  for (const Wall &wall : chart.walls)
    if (wall.type == WallType::Quay)
      for (const Point &p : wall.line)
        if (const auto it = idx.find({p.x, p.y}); it != idx.end())
          depths.try_emplace(it->second, in.depth[it->second]);
  return depths;
}

void addContours(CdtInput &in, NodeIndex &idx, const std::vector<Contour> &contours)
{
  for (const Contour &c : contours)
    for (const Segment &s : c.segments)
      addConstraint(in, idx, s, c.level, false);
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
  addContours(in, idx, chart.contours);
  const int sourceNodes = static_cast<int>(in.nodes.size());
  const auto contacts = quayContacts(in, idx, chart);
  const DepareRestoration restoration = restoreDepareIsobaths(chart);
  addContours(in, idx, restoration.contours);
  addWalls(in, idx, chart.walls);
  addMissingLandShore(in, idx, chart, sourceNodes);
  for (const auto &[node, depth] : contacts)
    in.depth[node] = depth;
  return in;
}

namespace
{

using PointKey = std::pair<std::int64_t, std::int64_t>;

struct PointFeatures
{
  double minDepth = std::numeric_limits<double>::infinity();
  double soundingDepth = std::numeric_limits<double>::infinity();
  double wallDepth = std::numeric_limits<double>::infinity();
  bool hasSounding = false;
  bool hasWall = false;
};

PointKey pointKey(const Point &p) { return {p.x, p.y}; }

void noteFeatureDepth(PointFeatures &f, double d) { f.minDepth = std::min(f.minDepth, d); }

void collectFeatures(const SparseChart &chart, std::map<PointKey, PointFeatures> &features)
{
  for (const Sounding &s : chart.soundings)
  {
    PointFeatures &f = features[pointKey(s.pos)];
    f.hasSounding = true;
    f.soundingDepth = std::min(f.soundingDepth, s.depth);
    noteFeatureDepth(f, s.depth);
  }
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      noteFeatureDepth(features[pointKey(s.a)], c.level);
      noteFeatureDepth(features[pointKey(s.b)], c.level);
    }
  }
  for (const Wall &w : chart.walls)
  {
    const double dryDepth = wallDryDepth(w);
    for (const Point &p : w.line)
    {
      PointFeatures &f = features[pointKey(p)];
      f.hasWall = true;
      f.wallDepth = std::min(f.wallDepth, dryDepth);
      if (w.type != WallType::Quay || !std::isfinite(f.minDepth))
        noteFeatureDepth(f, dryDepth);
    }
  }
}

SharedFeature conflictCause(const PointFeatures &f, double level)
{
  if (f.hasWall && f.wallDepth == f.minDepth && f.wallDepth < level)
  {
    return SharedFeature::Wall;
  }
  if (f.hasSounding && f.soundingDepth == f.minDepth && f.soundingDepth < level)
  {
    return SharedFeature::Sounding;
  }
  return SharedFeature::ContourLevel;
}

using NodeMap = std::map<PointKey, int>;
using EdgeSet = std::set<std::pair<int, int>>;

NodeMap nodeIndexByPoint(const CdtInput &in)
{
  NodeMap out;
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    out.emplace(pointKey(in.nodes[i]), static_cast<int>(i));
  }
  return out;
}

EdgeSet constraintEdges(const CdtInput &in)
{
  EdgeSet out;
  for (const ConstraintSegment &c : in.constraints)
  {
    const auto ends = std::minmax(c.u, c.v);
    out.emplace(ends.first, ends.second);
  }
  return out;
}

bool segmentCommitted(const Segment &s, const NodeMap &nodes, const EdgeSet &edges)
{
  const auto a = nodes.find(pointKey(s.a));
  const auto b = nodes.find(pointKey(s.b));
  if (a == nodes.end() || b == nodes.end() || a->second == b->second)
  {
    return false;
  }
  const auto ends = std::minmax(a->second, b->second);
  return edges.count({ends.first, ends.second}) != 0;
}

void addConflict(const Point &p, double level, const PointFeatures &f, std::set<std::pair<PointKey, double>> &seen,
                 ChartIngestAudit &audit)
{
  if (f.minDepth == level || !seen.insert({pointKey(p), level}).second)
  {
    return;
  }
  audit.conflicts.push_back(ContourDepthConflict{p, level, f.minDepth, conflictCause(f, level)});
}

} // namespace

struct SegmentAuditState
{
  const std::map<PointKey, PointFeatures> &features;
  NodeMap nodes;
  EdgeSet edges;
  std::set<std::pair<PointKey, double>> seen;
};

void auditContourSegment(const Segment &s, double level, SegmentAuditState &st, ChartIngestAudit &audit)
{
  ++audit.contourSegments;
  if (s.a == s.b)
  {
    ++audit.degenerateSegments;
    return;
  }
  if (segmentCommitted(s, st.nodes, st.edges))
  {
    ++audit.contourConstraints;
  }
  else
  {
    ++audit.uncommittedSegments;
  }
  const PointFeatures &fa = st.features.at(pointKey(s.a));
  const PointFeatures &fb = st.features.at(pointKey(s.b));
  if (fa.minDepth != level || fb.minDepth != level)
  {
    ++audit.mixedDepthSegments;
  }
  addConflict(s.a, level, fa, st.seen, audit);
  addConflict(s.b, level, fb, st.seen, audit);
}

ChartIngestAudit auditChartIngest(const SparseChart &chart)
{
  ChartIngestAudit audit;
  std::map<PointKey, PointFeatures> features;
  collectFeatures(chart, features);
  const CdtInput in = cdtInputFromChart(chart);
  SegmentAuditState st{features, nodeIndexByPoint(in), constraintEdges(in), {}};
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      auditContourSegment(s, c.level, st, audit);
    }
  }
  return audit;
}

} // namespace leadline
