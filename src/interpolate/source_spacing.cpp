#include "interpolate/source_spacing.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "cdt.h"
#include "chart_quantizer.h"
#include "interpolate/strip_common.h"

namespace leadline
{

namespace
{

using Edge = std::array<int, 2>;

// Unique undirected edges of the triangulation, sorted (deterministic).
std::vector<Edge> uniqueEdges(const Triangulation &mesh)
{
  std::vector<Edge> out;
  out.reserve(3 * mesh.triangles.size());
  for (const Triangle &t : mesh.triangles)
  {
    for (const Edge &e : {Edge{t.a, t.b}, Edge{t.b, t.c}, Edge{t.c, t.a}})
    {
      out.push_back(e[0] < e[1] ? e : Edge{e[1], e[0]});
    }
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

double medianOf(std::vector<double> &v)
{
  if (v.empty())
  {
    return 0.0;
  }
  const auto mid = v.begin() + static_cast<std::ptrdiff_t>(v.size() / 2);
  std::nth_element(v.begin(), mid, v.end());
  return *mid;
}

std::vector<double> nodeMedians(const std::vector<Point> &nodes, const std::vector<Edge> &edges, const Quantizer &quant,
                                double fallbackM)
{
  std::vector<std::vector<double>> inc(nodes.size());
  for (const Edge &e : edges)
  {
    const Point &a = nodes[static_cast<std::size_t>(e[0])];
    const Point &b = nodes[static_cast<std::size_t>(e[1])];
    const double len = strip_detail::worldLen(quant, static_cast<double>(a.x - b.x), static_cast<double>(a.y - b.y));
    inc[static_cast<std::size_t>(e[0])].push_back(len);
    inc[static_cast<std::size_t>(e[1])].push_back(len);
  }
  std::vector<double> out(nodes.size(), fallbackM);
  for (std::size_t i = 0; i < nodes.size(); ++i)
  {
    if (!inc[i].empty())
    {
      out[i] = medianOf(inc[i]);
    }
  }
  return out;
}

} // namespace

SourceSpacing::SourceSpacing(const CdtInput &input, const Quantizer &quant)
    : input_(std::make_unique<CdtInput>(input)), medianLinkM_(strip_detail::medianLinkM(input, quant))
{
  if (input_->nodes.size() < 3)
  {
    nodeM_.assign(input_->nodes.size(), medianLinkM_);
    return;
  }
  const ConstrainedTriangulation ct = delaunayConstrained(input_->nodes, input_->constraints);
  edgeEnds_ = uniqueEdges(ct.mesh);
  nodeM_ = nodeMedians(input_->nodes, edgeEnds_, quant, medianLinkM_);
  std::vector<std::pair<Point, Point>> segs;
  segs.reserve(edgeEnds_.size());
  for (const Edge &e : edgeEnds_)
  {
    segs.emplace_back(input_->nodes[static_cast<std::size_t>(e[0])], input_->nodes[static_cast<std::size_t>(e[1])]);
  }
  edges_.build(segs);
}

double SourceSpacing::atM(const Point &p) const
{
  std::array<double, 2> hit{};
  std::size_t id = 0;
  if (edges_.empty() || !edges_.nearestWithId({static_cast<double>(p.x), static_cast<double>(p.y)}, hit, id))
  {
    return medianLinkM_;
  }
  const Edge &e = edgeEnds_[id];
  const Point &a = input_->nodes[static_cast<std::size_t>(e[0])];
  const Point &b = input_->nodes[static_cast<std::size_t>(e[1])];
  const double dx = static_cast<double>(b.x - a.x);
  const double dy = static_cast<double>(b.y - a.y);
  const double len2 = dx * dx + dy * dy;
  const double t = len2 > 0.0 ? std::clamp(((hit[0] - a.x) * dx + (hit[1] - a.y) * dy) / len2, 0.0, 1.0) : 0.0;
  return (1.0 - t) * nodeM_[static_cast<std::size_t>(e[0])] + t * nodeM_[static_cast<std::size_t>(e[1])];
}

SourceSpacing::~SourceSpacing() = default;

const CdtInput &scaleInput(const SparseChart &chart, const CdtInput &in)
{
  return chart.sourceSpacing ? chart.sourceSpacing->input() : in;
}

std::shared_ptr<const SourceSpacing> buildSourceSpacing(const SparseChart &chart)
{
  if (chart.sourceSpacing)
  {
    return chart.sourceSpacing; // already frozen upstream: never re-measure a chart that was changed
  }
  return std::make_shared<const SourceSpacing>(cdtInputFromChart(chart), quantizerFromChart(chart));
}

} // namespace leadline

#include <numeric>
#include <set>

#include "interpolate/chart_object_mesh.h"
#include "land_mask.h"
#include "tin_build.h"

namespace leadline
{

namespace
{

using EdgeKey = std::pair<int, int>;
using GridKey = std::pair<std::int64_t, std::int64_t>;

int findObjRoot(std::vector<int> &parent, int x)
{
  while (parent[static_cast<std::size_t>(x)] != x)
  {
    int &up = parent[static_cast<std::size_t>(x)];
    up = parent[static_cast<std::size_t>(up)];
    x = up;
  }
  return x;
}

void uniteObj(std::vector<int> &parent, int a, int b)
{
  const int ra = findObjRoot(parent, a);
  const int rb = findObjRoot(parent, b);
  if (ra != rb)
  {
    parent[static_cast<std::size_t>(rb)] = ra;
  }
}

bool sameObjectConstraint(const CdtInput &baseIn, const ConstraintSegment &seg)
{
  const auto u = static_cast<std::size_t>(seg.u);
  const auto v = static_cast<std::size_t>(seg.v);
  if (u >= baseIn.wallNode.size() || v >= baseIn.wallNode.size())
  {
    return false;
  }
  if (baseIn.wallNode[u] != baseIn.wallNode[v])
  {
    return false;
  }
  return seg.wall || std::abs(baseIn.depth[u] - baseIn.depth[v]) <= 1e-6;
}

std::set<EdgeKey> constraintEdgeSet(const std::vector<ConstraintSegment> &constraints)
{
  std::set<EdgeKey> out;
  for (const ConstraintSegment &seg : constraints)
  {
    out.insert(std::minmax(seg.u, seg.v));
  }
  return out;
}

std::vector<EdgeKey> uniqueWaterEdges(const TinField &tin, const std::vector<bool> &land)
{
  std::vector<EdgeKey> edges;
  const auto &tris = tin.ct.mesh.triangles;
  edges.reserve(tris.size() * 3);
  for (std::size_t f = 0; f < tris.size(); ++f)
  {
    if (f < land.size() && land[f])
    {
      continue;
    }
    const Triangle &t = tris[f];
    edges.push_back(std::minmax(t.a, t.b));
    edges.push_back(std::minmax(t.b, t.c));
    edges.push_back(std::minmax(t.c, t.a));
  }
  std::sort(edges.begin(), edges.end());
  edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
  return edges;
}

bool isCrossObjectEdge(const EdgeKey &e, int origN, const std::vector<int> &objId)
{
  return e.first >= 0 && e.second < origN &&
         objId[static_cast<std::size_t>(e.first)] != objId[static_cast<std::size_t>(e.second)];
}

std::set<GridKey> nodeKeys(const std::vector<Point> &nodes)
{
  std::set<GridKey> taken;
  for (const Point &p : nodes)
  {
    taken.insert({p.x, p.y});
  }
  return taken;
}

int insertEdgeMidpoints(const std::vector<EdgeKey> &toSplit, const Quantizer &q, std::set<GridKey> &taken, CdtInput &io)
{
  int added = 0;
  for (const EdgeKey &e : toSplit)
  {
    const auto u = static_cast<std::size_t>(e.first);
    const auto v = static_cast<std::size_t>(e.second);
    const double mx = 0.5 * (q.toWorldX(io.nodes[u].x) + q.toWorldX(io.nodes[v].x));
    const double my = 0.5 * (q.toWorldY(io.nodes[u].y) + q.toWorldY(io.nodes[v].y));
    const Point pt = q.toGrid(mx, my);
    if (pt == io.nodes[u] || pt == io.nodes[v] || !taken.insert({pt.x, pt.y}).second)
    {
      continue;
    }
    io.nodes.push_back(pt);
    io.depth.push_back(0.5 * (io.depth[u] + io.depth[v]));
    ++added;
  }
  return added;
}

std::vector<EdgeKey> collectSplittableEdges(const DirectEdgeCheckInput &in, const std::set<EdgeKey> &hard,
                                            int &constrainedCount)
{
  std::vector<EdgeKey> toSplit;
  constrainedCount = 0;
  for (const EdgeKey &e : uniqueWaterEdges(*in.tin, *in.land))
  {
    if (!isCrossObjectEdge(e, in.origN, *in.objId))
    {
      continue;
    }
    if (hard.count(e) != 0)
    {
      ++constrainedCount;
    }
    else
    {
      toSplit.push_back(e);
    }
  }
  return toSplit;
}

} // namespace

std::vector<int> labelChartObjects(const CdtInput &baseIn)
{
  const std::size_t n = baseIn.nodes.size();
  std::vector<int> parent(n);
  std::iota(parent.begin(), parent.end(), 0);
  for (const ConstraintSegment &seg : baseIn.constraints)
  {
    if (sameObjectConstraint(baseIn, seg))
    {
      uniteObj(parent, seg.u, seg.v);
    }
  }
  std::vector<int> ids(n, 0);
  for (std::size_t i = 0; i < n; ++i)
  {
    ids[i] = findObjRoot(parent, static_cast<int>(i));
  }
  return ids;
}

DirectObjectEdgeStats countDirectObjectEdges(const DirectEdgeCheckInput &in)
{
  DirectObjectEdgeStats stats;
  const std::set<EdgeKey> hard = constraintEdgeSet(*in.constraints);
  for (const EdgeKey &e : uniqueWaterEdges(*in.tin, *in.land))
  {
    if (!isCrossObjectEdge(e, in.origN, *in.objId))
    {
      continue;
    }
    if (hard.count(e) != 0)
    {
      ++stats.remainingConstrained;
    }
    else
    {
      ++stats.remainingSplittable;
    }
  }
  return stats;
}

DirectObjectEdgeStats splitDirectObjectEdges(const SparseChart &chart, const Quantizer &q,
                                             const std::vector<int> &objId, CdtInput &io)
{
  constexpr int kMaxRounds = 16;
  const int origN = static_cast<int>(objId.size());
  const std::set<EdgeKey> hard = constraintEdgeSet(io.constraints);
  std::set<GridKey> taken = nodeKeys(io.nodes);
  DirectObjectEdgeStats stats;
  for (int round = 0; round < kMaxRounds; ++round)
  {
    const TinField tin = buildTinField(delaunayConstrained(io.nodes, io.constraints), io.depth);
    const std::vector<bool> land = shoreFaceMask(tin, chart);
    const DirectEdgeCheckInput check{&tin, &land, &objId, &io.constraints, origN};
    const std::vector<EdgeKey> toSplit = collectSplittableEdges(check, hard, stats.remainingConstrained);
    stats.remainingSplittable = static_cast<int>(toSplit.size());
    if (toSplit.empty())
    {
      break;
    }
    const int added = insertEdgeMidpoints(toSplit, q, taken, io);
    stats.splitCount += added;
    stats.rounds = round + 1;
    if (added == 0)
    {
      break;
    }
  }
  return stats;
}

namespace
{

using AdjList = std::vector<std::vector<std::pair<int, double>>>;

using SpacingItem = std::pair<double, int>;

std::vector<SpacingItem> initSpacingHeap(const std::vector<double> &dist)
{
  std::vector<SpacingItem> heap;
  heap.reserve(dist.size());
  for (std::size_t i = 0; i < dist.size(); ++i)
  {
    if (std::isfinite(dist[i]))
    {
      heap.push_back({dist[i], static_cast<int>(i)});
    }
  }
  std::make_heap(heap.begin(), heap.end(), std::greater<SpacingItem>{});
  return heap;
}

void relaxObjectSpacing(const AdjList &adj, std::vector<double> &dist, double fallbackM)
{
  constexpr double kGradingSlope = 0.35; // dimensionless: M2 smooth grading (only makes finer)
  std::vector<SpacingItem> heap = initSpacingHeap(dist);
  while (!heap.empty())
  {
    std::pop_heap(heap.begin(), heap.end(), std::greater<SpacingItem>{});
    const auto [du, u] = heap.back();
    heap.pop_back();
    if (du > dist[static_cast<std::size_t>(u)] + 1e-12)
    {
      continue;
    }
    for (const auto &[v, len] : adj[static_cast<std::size_t>(u)])
    {
      const double cand = du + kGradingSlope * len;
      if (cand + 1e-12 < dist[static_cast<std::size_t>(v)])
      {
        dist[static_cast<std::size_t>(v)] = cand;
        heap.push_back({cand, v});
        std::push_heap(heap.begin(), heap.end(), std::greater<SpacingItem>{});
      }
    }
  }
  for (double &d : dist)
  {
    d = std::isfinite(d) ? d : fallbackM;
  }
}

std::vector<char> soundingVertexMask(const TinField &baseTin, const std::vector<int> &objId)
{
  std::vector<int> counts(objId.size(), 0);
  for (int id : objId)
  {
    if (id >= 0 && static_cast<std::size_t>(id) < counts.size())
    {
      ++counts[static_cast<std::size_t>(id)];
    }
  }
  std::vector<char> mask(baseTin.ct.mesh.vertices.size(), 0);
  for (std::size_t i = 0; i < objId.size(); ++i)
  {
    const int id = objId[i];
    if (id >= 0 && static_cast<std::size_t>(id) < counts.size() && counts[static_cast<std::size_t>(id)] == 1)
    {
      mask[i] = 1;
    }
  }
  return mask;
}

// The nearest object of a sounding says how fine the mesh is beside it; how coarse it may be farther off is for the
// median of its neighbours.
void fillWideSpacing(const AdjList &adj, ObjectSpacingField &out)
{
  out.wideSpacingM.assign(adj.size(), std::numeric_limits<double>::infinity());
  for (std::size_t i = 0; i < adj.size(); ++i)
  {
    if (out.isSounding[i] != 0 && !adj[i].empty())
    {
      std::vector<double> lens;
      for (const auto &[v, len] : adj[i])
      {
        lens.push_back(len);
      }
      out.wideSpacingM[i] = medianOf(lens);
    }
  }
  relaxObjectSpacing(adj, out.wideSpacingM, out.soundingFallbackM);
}

void fillSoundingSpacing(const TinField &baseTin, const std::vector<bool> &baseLand, const Quantizer &q,
                         ObjectSpacingField &out)
{
  const auto &verts = baseTin.ct.mesh.vertices;
  const std::size_t n = verts.size();
  out.soundingSpacingM.assign(n, std::numeric_limits<double>::infinity());
  std::vector<double> sndLens;
  AdjList adj(n);
  for (const EdgeKey &e : uniqueWaterEdges(baseTin, baseLand))
  {
    const auto u = static_cast<std::size_t>(e.first);
    const auto v = static_cast<std::size_t>(e.second);
    const double len = std::max(1e-3, strip_detail::worldLen(q, static_cast<double>(verts[u].x - verts[v].x),
                                                             static_cast<double>(verts[u].y - verts[v].y)));
    adj[u].push_back({e.second, len});
    adj[v].push_back({e.first, len});
    if (out.isSounding[u] != 0 || out.isSounding[v] != 0)
    {
      out.soundingSpacingM[u] = std::min(out.soundingSpacingM[u], len);
      out.soundingSpacingM[v] = std::min(out.soundingSpacingM[v], len);
      sndLens.push_back(len);
    }
  }
  out.soundingFallbackM = sndLens.empty() ? out.fallbackM : std::max(1e-3, medianOf(sndLens));
  relaxObjectSpacing(adj, out.soundingSpacingM, out.soundingFallbackM);
  fillWideSpacing(adj, out);
}

} // namespace

ObjectSpacingField buildObjectSpacingField(const TinField &baseTin, const std::vector<bool> &baseLand,
                                           const std::vector<int> &objId, const Quantizer &q)
{
  const auto &verts = baseTin.ct.mesh.vertices;
  const std::size_t n = verts.size();
  ObjectSpacingField out;
  out.nodeSpacingM.assign(n, std::numeric_limits<double>::infinity());
  out.isSounding = soundingVertexMask(baseTin, objId);
  AdjList adj(n);
  std::vector<double> crossLens;
  for (const EdgeKey &e : uniqueWaterEdges(baseTin, baseLand))
  {
    const auto u = static_cast<std::size_t>(e.first);
    const auto v = static_cast<std::size_t>(e.second);
    const double len = std::max(1e-3, strip_detail::worldLen(q, static_cast<double>(verts[u].x - verts[v].x),
                                                             static_cast<double>(verts[u].y - verts[v].y)));
    adj[u].push_back({e.second, len});
    adj[v].push_back({e.first, len});
    if (isCrossObjectEdge(e, static_cast<int>(objId.size()), objId))
    {
      out.nodeSpacingM[u] = std::min(out.nodeSpacingM[u], len);
      out.nodeSpacingM[v] = std::min(out.nodeSpacingM[v], len);
      crossLens.push_back(len);
    }
  }
  out.fallbackM = crossLens.empty() ? 1.0 : std::max(1e-3, medianOf(crossLens));
  relaxObjectSpacing(adj, out.nodeSpacingM, out.fallbackM);
  fillSoundingSpacing(baseTin, baseLand, q, out);
  return out;
}

} // namespace leadline
