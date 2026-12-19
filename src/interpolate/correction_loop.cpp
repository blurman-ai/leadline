#include "interpolate/correction_loop.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "cdt.h"
#include "contour_tin.h"
#include "interpolate/sample.h"
#include "predicates.h"
#include "quantizer.h"
#include "tin_face.h"

namespace leadline
{

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kThinMinDeg = 30.0;
constexpr double kThinMaxDeg = 120.0;
constexpr int kLattice = 10;

double worldAngleDeg(const Quantizer &q, const Point &a, const Point &b, const Point &c)
{
  const double ax = q.toWorldX(b.x) - q.toWorldX(a.x), ay = q.toWorldY(b.y) - q.toWorldY(a.y);
  const double bx = q.toWorldX(c.x) - q.toWorldX(a.x), by = q.toWorldY(c.y) - q.toWorldY(a.y);
  const double la = std::hypot(ax, ay), lb = std::hypot(bx, by);
  if (!(la > 0.0) || !(lb > 0.0))
  {
    return 0.0;
  }
  return std::acos(std::clamp((ax * bx + ay * by) / (la * lb), -1.0, 1.0)) * 180.0 / kPi;
}

struct Shape
{
  double minDeg = 0.0;
  double maxDeg = 0.0;
};

Shape shapeOf(const Quantizer &q, const Point &a, const Point &b, const Point &c)
{
  const double aa = worldAngleDeg(q, a, b, c), ab = worldAngleDeg(q, b, c, a), ac = worldAngleDeg(q, c, a, b);
  return Shape{std::min({aa, ab, ac}), std::max({aa, ab, ac})};
}

double narrowWeight(const Quantizer &q, const Point &a, const Point &b, const Point &c)
{
  const Shape s = shapeOf(q, a, b, c);
  return std::max(0.0, (s.maxDeg - 90.0) / 90.0) + std::max(0.0, 1.0 - s.minDeg / 60.0);
}

double edgeWorld(const Quantizer &q, const Point &a, const Point &b)
{
  return std::hypot(q.toWorldX(a.x) - q.toWorldX(b.x), q.toWorldY(a.y) - q.toWorldY(b.y));
}

double minEdgeWorld(const Quantizer &q, const Point &a, const Point &b, const Point &c)
{
  return std::min({edgeWorld(q, a, b), edgeWorld(q, b, c), edgeWorld(q, c, a)});
}

double medianConstrainedEdgeM(const LiveCdt &mesh, const Quantizer &q)
{
  std::vector<double> lens;
  std::set<std::pair<int, int>> seen;
  for (int f = 0; f < mesh.faceCount(); ++f)
  {
    const Triangle t = mesh.face(f);
    const int v[3] = {t.a, t.b, t.c};
    for (int k = 0; k < 3; ++k)
    {
      if (mesh.edgeFree(f, k))
      {
        continue;
      }
      const int u = v[(k + 1) % 3], w = v[(k + 2) % 3];
      if (seen.insert({std::min(u, w), std::max(u, w)}).second)
      {
        lens.push_back(edgeWorld(q, mesh.vertex(u), mesh.vertex(w)));
      }
    }
  }
  if (lens.empty())
  {
    return 0.0;
  }
  std::sort(lens.begin(), lens.end());
  return lens[lens.size() / 2];
}

bool constrainedThinOwned(const LiveCdt &mesh, int face)
{
  bool constrained = false;
  for (int k = 0; k < 3; ++k)
  {
    if (mesh.edgeFree(face, k))
    {
      continue;
    }
    if (mesh.edgeWall(face, k))
    {
      return false;
    }
    constrained = true;
  }
  return constrained;
}

struct SiteCand
{
  int face = -1;
  std::array<int, 3> verts{};
  double score = 0.0;
  double cx = 0.0;
  double cy = 0.0;
};

bool worseSite(const SiteCand &a, const SiteCand &b)
{
  if (a.score != b.score)
  {
    return a.score > b.score;
  }
  return a.face < b.face;
}

std::array<int, 3> sortedVerts(const Triangle &t)
{
  std::array<int, 3> v{t.a, t.b, t.c};
  std::sort(v.begin(), v.end());
  return v;
}

std::vector<SiteCand> collectSiteCandidates(const LiveCdt &mesh, const Quantizer &q)
{
  std::vector<SiteCand> out;
  for (int f = 0; f < mesh.faceCount(); ++f)
  {
    const Triangle t = mesh.face(f);
    if (!constrainedThinOwned(mesh, f))
    {
      continue;
    }
    const P1Triangle tri = mesh.faceP1(f);
    const Shape s = shapeOf(q, tri.a, tri.b, tri.c);
    if (!(s.minDeg < kThinMinDeg || s.maxDeg > kThinMaxDeg))
    {
      continue;
    }
    const double score = narrowWeight(q, tri.a, tri.b, tri.c) + std::max(0.0, (s.maxDeg - kThinMaxDeg) / 60.0) +
                         std::max(0.0, (kThinMinDeg - s.minDeg) / 30.0);
    out.push_back(SiteCand{f, sortedVerts(t), score,
                           (q.toWorldX(tri.a.x) + q.toWorldX(tri.b.x) + q.toWorldX(tri.c.x)) / 3.0,
                           (q.toWorldY(tri.a.y) + q.toWorldY(tri.b.y) + q.toWorldY(tri.c.y)) / 3.0});
  }
  return out;
}

struct CavityFace
{
  Point a;
  Point b;
  Point c;
  double weight = 0.0;
};

struct FanShape
{
  double minDeg = 180.0;
  double maxDeg = 0.0;
  bool any = false;
};

std::set<int> cavityVertices(const LiveCdt &mesh, int owner)
{
  const Triangle ot = mesh.face(owner);
  std::set<int> verts = {ot.a, ot.b, ot.c};
  for (int hop = 0; hop < 2; ++hop)
  {
    const std::vector<int> current(verts.begin(), verts.end());
    for (const int v : current)
    {
      for (const int w : mesh.ringVertices(v))
      {
        verts.insert(w);
      }
    }
  }
  return verts;
}

void collectCavityFaces(const LiveCdt &mesh, const Quantizer &q, int owner, std::vector<CavityFace> &out,
                        FanShape &neighbours)
{
  std::set<int> faces;
  for (const int v : cavityVertices(mesh, owner))
  {
    for (const int f : mesh.incidentFaces(v))
    {
      faces.insert(f);
    }
  }
  for (const int f : faces)
  {
    const P1Triangle t = mesh.faceP1(f);
    const double w = narrowWeight(q, t.a, t.b, t.c);
    if (w > 0.0)
    {
      out.push_back(CavityFace{t.a, t.b, t.c, w});
    }
    if (f != owner)
    {
      const Shape s = shapeOf(q, t.a, t.b, t.c);
      neighbours.minDeg = std::min(neighbours.minDeg, s.minDeg);
      neighbours.maxDeg = std::max(neighbours.maxDeg, s.maxDeg);
      neighbours.any = true;
    }
  }
}

bool insideCircum(const Point &a, const Point &b, const Point &c, const Point &p)
{
  const int o = orient2d(a, b, c);
  if (o > 0)
  {
    return inCircle(a, b, c, p) > 0;
  }
  if (o < 0)
  {
    return inCircle(b, a, c, p) > 0;
  }
  return false;
}

double destroyedWeight(const std::vector<CavityFace> &cav, const Point &p)
{
  double sum = 0.0;
  for (const CavityFace &cf : cav)
  {
    if (insideCircum(cf.a, cf.b, cf.c, p))
    {
      sum += cf.weight;
    }
  }
  return sum;
}

int childSliverCount(const Quantizer &q, const P1Triangle &t, const Point &p)
{
  const Shape s1 = shapeOf(q, p, t.b, t.c);
  const Shape s2 = shapeOf(q, t.a, p, t.c);
  const Shape s3 = shapeOf(q, t.a, t.b, p);
  return (s1.minDeg < kThinMinDeg ? 1 : 0) + (s2.minDeg < kThinMinDeg ? 1 : 0) + (s3.minDeg < kThinMinDeg ? 1 : 0);
}

Shape childShape(const Quantizer &q, const P1Triangle &t, const Point &p)
{
  const Shape s1 = shapeOf(q, p, t.b, t.c);
  const Shape s2 = shapeOf(q, t.a, p, t.c);
  const Shape s3 = shapeOf(q, t.a, t.b, p);
  return Shape{std::min({s1.minDeg, s2.minDeg, s3.minDeg}), std::max({s1.maxDeg, s2.maxDeg, s3.maxDeg})};
}

// Stated stop rule: the split may not create a worse angle than the local fan already contains
// (the owner is replaced, so its neighbours set the bound), may add at most two sliver children,
// and must destroy positive thin-circumcircle weight.
bool stopRuleHolds(const FanShape &fan, const Shape &child, double destroyed, int slivers)
{
  constexpr double eps = 1e-9;
  if (!fan.any || !(destroyed > 0.0) || slivers > 2)
  {
    return false;
  }
  return child.maxDeg <= fan.maxDeg + eps && child.minDeg >= fan.minDeg - eps;
}

bool sliceStopRuleHolds(const Shape &owner, const FanShape &fan, const Shape &child, double destroyed, int slivers)
{
  constexpr double eps = 1e-9;
  if (!fan.any || !(destroyed > 0.0) || slivers > 2)
  {
    return false;
  }
  const bool ownerThin = owner.minDeg < kThinMinDeg || owner.maxDeg > kThinMaxDeg;
  return ownerThin && child.maxDeg <= fan.maxDeg + eps && child.minDeg >= fan.minDeg - eps;
}

struct SearchScore
{
  double destroyed = -1.0;
  double childMax = 1e300;
  double childMin = -1e300;
  Point p{};
};

bool betterSearch(const SearchScore &a, const SearchScore &b)
{
  constexpr double eps = 1e-9;
  if (a.destroyed > b.destroyed + eps)
  {
    return true;
  }
  if (std::fabs(a.destroyed - b.destroyed) > eps)
  {
    return false;
  }
  if (a.childMax < b.childMax - eps)
  {
    return true;
  }
  if (std::fabs(a.childMax - b.childMax) > eps)
  {
    return false;
  }
  if (a.childMin > b.childMin + eps)
  {
    return true;
  }
  if (std::fabs(a.childMin - b.childMin) > eps)
  {
    return false;
  }
  return a.p.x < b.p.x || (a.p.x == b.p.x && a.p.y < b.p.y);
}

std::optional<Point> latticePoint(const P1Triangle &t, int n, int i, int j)
{
  const int k = n - i - j;
  const Point corners[3] = {t.a, t.b, t.c};
  const double x = (i * static_cast<double>(corners[0].x) + j * static_cast<double>(corners[1].x) +
                    k * static_cast<double>(corners[2].x)) /
                   n;
  const double y = (i * static_cast<double>(corners[0].y) + j * static_cast<double>(corners[1].y) +
                    k * static_cast<double>(corners[2].y)) /
                   n;
  return Point{static_cast<std::int64_t>(std::llround(x)), static_cast<std::int64_t>(std::llround(y))};
}

struct ForcedCtx
{
  const Quantizer &q;
  const P1Triangle &tri;
  FanShape neighbours;
  double spacingM = 0.0;
  const std::vector<CavityFace> *cav = nullptr;
  std::set<std::pair<std::int64_t, std::int64_t>> seen;
  bool sliceStop = false;
  Shape owner{};
  int lattice = kLattice;
};

bool evaluateLattice(ForcedCtx &ctx, int i, int j, SearchScore &out)
{
  const std::optional<Point> p = latticePoint(ctx.tri, ctx.lattice, i, j);
  if (!p.has_value() || !ctx.seen.insert({p->x, p->y}).second ||
      !strictlyInsideTriangle(ctx.tri.a, ctx.tri.b, ctx.tri.c, *p))
  {
    return false;
  }
  if (std::min({edgeWorld(ctx.q, *p, ctx.tri.a), edgeWorld(ctx.q, *p, ctx.tri.b), edgeWorld(ctx.q, *p, ctx.tri.c)}) <
      ctx.spacingM)
  {
    return false;
  }
  const Shape child = childShape(ctx.q, ctx.tri, *p);
  const double destroyed = destroyedWeight(*ctx.cav, *p);
  const int slivers = childSliverCount(ctx.q, ctx.tri, *p);
  const bool ok = ctx.sliceStop ? sliceStopRuleHolds(ctx.owner, ctx.neighbours, child, destroyed, slivers)
                                : stopRuleHolds(ctx.neighbours, child, destroyed, slivers);
  if (!ok)
  {
    return false;
  }
  out = SearchScore{destroyed, child.maxDeg, child.minDeg, *p};
  return true;
}

std::optional<SearchScore> searchLattice(ForcedCtx &ctx)
{
  std::optional<SearchScore> best;
  for (int i = 1; i < ctx.lattice; ++i)
  {
    for (int j = 1; j < ctx.lattice - i; ++j)
    {
      SearchScore s;
      if (evaluateLattice(ctx, i, j, s) && (!best.has_value() || betterSearch(s, *best)))
      {
        best = s;
      }
    }
  }
  return best;
}

bool nearAnyCentre(const Quantizer &q, const SiteCand &c, const std::vector<Point> &centres, double minSpacing)
{
  for (const Point &p : centres)
  {
    if (std::hypot(q.toWorldX(p.x) - c.cx, q.toWorldY(p.y) - c.cy) < minSpacing)
    {
      return true;
    }
  }
  return false;
}

std::optional<CorrectionForcedChoice> evaluateForcedPoint(const LiveCdt &mesh, const Quantizer &quant, int face,
                                                          bool sliceLattice)
{
  if (face < 0 || face >= mesh.faceCount())
  {
    return std::nullopt;
  }
  const P1Triangle tri = mesh.faceP1(face);
  const Shape owner = shapeOf(quant, tri.a, tri.b, tri.c);
  const double spacingM = std::max(0.05 * minEdgeWorld(quant, tri.a, tri.b, tri.c), 1e-3);
  std::vector<CavityFace> cav;
  FanShape neighbours;
  collectCavityFaces(mesh, quant, face, cav, neighbours);
  ForcedCtx ctx{quant, tri, neighbours, spacingM, &cav, {}, sliceLattice, owner, sliceLattice ? 20 : kLattice};
  const std::optional<SearchScore> best = searchLattice(ctx);
  if (!best.has_value())
  {
    return std::nullopt;
  }
  return CorrectionForcedChoice{best->p,      spacingM,       best->destroyed, owner.minDeg,
                                owner.maxDeg, best->childMin, best->childMax};
}

} // namespace

std::vector<CorrectionSite> selectCorrectionSites(const LiveCdt &mesh, const Quantizer &quant, std::size_t maxSites)
{
  if (maxSites == 0)
  {
    return {};
  }
  std::vector<SiteCand> cands = collectSiteCandidates(mesh, quant);
  std::sort(cands.begin(), cands.end(), worseSite);
  const double minSpacing = medianConstrainedEdgeM(mesh, quant);
  std::vector<CorrectionSite> out;
  std::vector<Point> centres;
  for (const SiteCand &c : cands)
  {
    if (nearAnyCentre(quant, c, centres, minSpacing) || !chooseCorrectionForcedPoint(mesh, quant, c.face).has_value())
    {
      continue;
    }
    out.push_back(CorrectionSite{c.face, c.verts});
    centres.push_back(quant.toGrid(c.cx, c.cy));
    if (out.size() >= maxSites)
    {
      break;
    }
  }
  return out;
}

std::optional<CorrectionForcedChoice> chooseCorrectionForcedPoint(const LiveCdt &mesh, const Quantizer &quant, int face)
{
  return evaluateForcedPoint(mesh, quant, face, false);
}

std::optional<CorrectionForcedChoice> chooseSliceForcedPoint(const LiveCdt &mesh, const Quantizer &quant, int face)
{
  return evaluateForcedPoint(mesh, quant, face, true);
}

namespace
{

constexpr double kSliceBreakDeg = 50.0;
constexpr double kSliceBreakStepM = 10.0;
constexpr int kSliceFractions = 9;

struct WorldPoint
{
  double x = 0.0;
  double y = 0.0;
};

struct WorldSeg
{
  WorldPoint a{};
  WorldPoint b{};
};

struct SliceBreak
{
  double x = 0.0;
  double y = 0.0;
  double level = 0.0;
  double turn = 0.0;
  int strip = 0;
};

struct SliceChain
{
  std::vector<WorldPoint> pts;
  std::vector<double> cum;
  double length = 0.0;
  bool closed = false;
};

struct SliceGraph
{
  std::vector<WorldPoint> coords;
  std::vector<std::vector<std::pair<int, int>>> adj;
  std::vector<std::pair<int, int>> edges;
};

int worldNode(std::map<std::pair<double, double>, int> &idx, std::vector<WorldPoint> &coords, const WorldPoint &p)
{
  const std::pair<double, double> key{p.x, p.y};
  const auto it = idx.find(key);
  if (it != idx.end())
  {
    return it->second;
  }
  const int id = static_cast<int>(coords.size());
  idx.emplace(key, id);
  coords.push_back(p);
  return id;
}

SliceGraph buildSliceGraph(const std::vector<WorldSeg> &segs)
{
  SliceGraph g;
  std::map<std::pair<double, double>, int> idx;
  for (const WorldSeg &s : segs)
  {
    const int u = worldNode(idx, g.coords, s.a);
    const int v = worldNode(idx, g.coords, s.b);
    if (u != v)
    {
      g.edges.push_back({u, v});
    }
  }
  g.adj.assign(g.coords.size(), {});
  for (int e = 0; e < static_cast<int>(g.edges.size()); ++e)
  {
    const int u = g.edges[static_cast<std::size_t>(e)].first;
    const int v = g.edges[static_cast<std::size_t>(e)].second;
    g.adj[static_cast<std::size_t>(u)].push_back({v, e});
    g.adj[static_cast<std::size_t>(v)].push_back({u, e});
  }
  for (auto &nbrs : g.adj)
  {
    std::sort(nbrs.begin(), nbrs.end());
  }
  return g;
}

WorldPoint arcPoint(const SliceChain &c, double s)
{
  const double sc = std::clamp(s, 0.0, c.length);
  const auto it = std::lower_bound(c.cum.begin(), c.cum.end(), sc);
  const std::size_t n = c.pts.size();
  const std::size_t k = static_cast<std::size_t>(
      std::max<std::ptrdiff_t>(1, std::min<std::ptrdiff_t>(static_cast<std::ptrdiff_t>(c.cum.size()) - 1,
                                                           static_cast<std::ptrdiff_t>(it - c.cum.begin()))));
  const std::size_t i1 = c.closed ? k % n : k;
  const WorldPoint &p0 = c.pts[k - 1];
  const WorldPoint &p1 = c.pts[i1];
  const double seg = c.cum[k] - c.cum[k - 1];
  const double t = seg > 0.0 ? (sc - c.cum[k - 1]) / seg : 0.0;
  return WorldPoint{p0.x + t * (p1.x - p0.x), p0.y + t * (p1.y - p0.y)};
}

double turnDegAt(const WorldPoint &a, const WorldPoint &b, const WorldPoint &c)
{
  const double ax = b.x - a.x, ay = b.y - a.y;
  const double bx = c.x - b.x, by = c.y - b.y;
  const double la = std::hypot(ax, ay), lb = std::hypot(bx, by);
  if (!(la > 1e-12) || !(lb > 1e-12))
  {
    return 0.0;
  }
  return std::acos(std::clamp((ax * bx + ay * by) / (la * lb), -1.0, 1.0)) * 180.0 / kPi;
}

void pushBreak(const WorldPoint &p, double level, int strip, double turn, std::vector<SliceBreak> &out)
{
  if (turn > kSliceBreakDeg)
  {
    out.push_back(SliceBreak{p.x, p.y, level, turn, strip});
  }
}

void sampleOpenBreaks(const SliceChain &c, double level, int strip, std::vector<SliceBreak> &out)
{
  if (c.length < kSliceBreakStepM - 1e-9)
  {
    return;
  }
  const int n = static_cast<int>(std::floor(c.length / kSliceBreakStepM + 1e-9));
  const double s0 = 0.5 * (c.length - static_cast<double>(n) * kSliceBreakStepM);
  std::vector<WorldPoint> pts;
  pts.reserve(static_cast<std::size_t>(n) + 1);
  for (int k = 0; k <= n; ++k)
  {
    pts.push_back(arcPoint(c, s0 + static_cast<double>(k) * kSliceBreakStepM));
  }
  for (int k = 1; k < n; ++k)
  {
    const auto &b = pts[static_cast<std::size_t>(k)];
    pushBreak(b, level, strip, turnDegAt(pts[static_cast<std::size_t>(k - 1)], b, pts[static_cast<std::size_t>(k + 1)]),
              out);
  }
}

void sampleClosedBreaks(const SliceChain &c, double level, int strip, std::vector<SliceBreak> &out)
{
  if (c.length < 3.0 * kSliceBreakStepM - 1e-9)
  {
    return;
  }
  const int n = std::max(3, static_cast<int>(std::llround(c.length / kSliceBreakStepM)));
  std::vector<WorldPoint> pts;
  pts.reserve(static_cast<std::size_t>(n));
  for (int k = 0; k < n; ++k)
  {
    pts.push_back(arcPoint(c, static_cast<double>(k) * (c.length / static_cast<double>(n))));
  }
  for (int k = 0; k < n; ++k)
  {
    const auto &a = pts[static_cast<std::size_t>((k + n - 1) % n)];
    const auto &b = pts[static_cast<std::size_t>(k)];
    const auto &d = pts[static_cast<std::size_t>((k + 1) % n)];
    pushBreak(b, level, strip, turnDegAt(a, b, d), out);
  }
}

SliceChain makeSliceChain(std::vector<WorldPoint> pts)
{
  SliceChain c;
  c.pts = std::move(pts);
  c.closed = c.pts.size() >= 4 && c.pts.front().x == c.pts.back().x && c.pts.front().y == c.pts.back().y;
  if (c.closed)
  {
    c.pts.pop_back();
  }
  c.cum.reserve(c.pts.size() + 1);
  c.cum.push_back(0.0);
  for (std::size_t k = 1; k < c.pts.size(); ++k)
  {
    c.cum.push_back(c.cum.back() + std::hypot(c.pts[k].x - c.pts[k - 1].x, c.pts[k].y - c.pts[k - 1].y));
  }
  if (c.closed)
  {
    c.cum.push_back(c.cum.back() + std::hypot(c.pts.front().x - c.pts.back().x, c.pts.front().y - c.pts.back().y));
  }
  c.length = c.cum.back();
  return c;
}

class SliceWalker
{
public:
  SliceWalker(const SliceGraph &g, double level, int strip, std::vector<SliceBreak> &out)
      : g_(g), used_(g.edges.size(), 0), level_(level), strip_(strip), out_(out)
  {
  }

  void run()
  {
    for (int start = 0; start < static_cast<int>(g_.coords.size()); ++start)
    {
      for (const auto &first : g_.adj[static_cast<std::size_t>(start)])
      {
        if (used_[static_cast<std::size_t>(first.second)] == 0)
        {
          walkFrom(start, first);
        }
      }
    }
  }

private:
  void walkFrom(int start, const std::pair<int, int> &first)
  {
    used_[static_cast<std::size_t>(first.second)] = 1;
    int cur = first.first;
    std::vector<WorldPoint> pts{g_.coords[static_cast<std::size_t>(start)], g_.coords[static_cast<std::size_t>(cur)]};
    while (cur != start && takeNext(cur, pts))
    {
    }
    const SliceChain chain = makeSliceChain(std::move(pts));
    if (chain.closed)
    {
      sampleClosedBreaks(chain, level_, strip_, out_);
    }
    else
    {
      sampleOpenBreaks(chain, level_, strip_, out_);
    }
  }

  bool takeNext(int &cur, std::vector<WorldPoint> &pts)
  {
    for (const auto &nb : g_.adj[static_cast<std::size_t>(cur)])
    {
      if (used_[static_cast<std::size_t>(nb.second)] == 0)
      {
        used_[static_cast<std::size_t>(nb.second)] = 1;
        pts.push_back(g_.coords[static_cast<std::size_t>(nb.first)]);
        cur = nb.first;
        return true;
      }
    }
    return false;
  }

  const SliceGraph &g_;
  std::vector<char> used_;
  double level_ = 0.0;
  int strip_ = 0;
  std::vector<SliceBreak> &out_;
};

double pointSegDist(const WorldPoint &p, const WorldPoint &a, const WorldPoint &b)
{
  const double dx = b.x - a.x, dy = b.y - a.y;
  const double l2 = dx * dx + dy * dy;
  const double t = l2 > 0.0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / l2, 0.0, 1.0) : 0.0;
  return std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
}

double pointTriDistWorld(const Quantizer &q, const P1Triangle &t, double x, double y)
{
  const WorldPoint p{x, y};
  const WorldPoint a{q.toWorldX(t.a.x), q.toWorldY(t.a.y)};
  const WorldPoint b{q.toWorldX(t.b.x), q.toWorldY(t.b.y)};
  const WorldPoint c{q.toWorldX(t.c.x), q.toWorldY(t.c.y)};
  const double s = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
  const double s1 = (b.x - x) * (c.y - y) - (b.y - y) * (c.x - x);
  const double s2 = (c.x - x) * (a.y - y) - (c.y - y) * (a.x - x);
  const double s3 = (a.x - x) * (b.y - y) - (a.y - y) * (b.x - x);
  if (s != 0.0 && ((s1 >= 0.0 && s2 >= 0.0 && s3 >= 0.0) || (s1 <= 0.0 && s2 <= 0.0 && s3 <= 0.0)))
  {
    return 0.0;
  }
  return std::min({pointSegDist(p, a, b), pointSegDist(p, b, c), pointSegDist(p, c, a)});
}

bool faceHasWall(const LiveCdt &mesh, int face)
{
  for (int k = 0; k < 3; ++k)
  {
    if (mesh.edgeWall(face, k))
    {
      return true;
    }
  }
  return false;
}

bool betterBreak(const SliceBreak &a, const SliceBreak &b)
{
  if (a.turn != b.turn)
  {
    return a.turn > b.turn;
  }
  if (a.x != b.x)
  {
    return a.x < b.x;
  }
  if (a.y != b.y)
  {
    return a.y < b.y;
  }
  return a.level < b.level;
}

void collectBreaksAtLevel(const TinField &tin, const SliceSiteQuery &query, std::size_t strip, double level,
                          std::vector<SliceBreak> &out)
{
  const IsoLevel iso = contourLevel(tin, level, query.skipFace);
  std::vector<WorldSeg> segs;
  segs.reserve(iso.segs.size());
  for (const IsoSeg &s : iso.segs)
  {
    segs.push_back(WorldSeg{{query.quant.toWorldX(s.ax), query.quant.toWorldY(s.ay)},
                            {query.quant.toWorldX(s.bx), query.quant.toWorldY(s.by)}});
  }
  const SliceGraph g = buildSliceGraph(segs);
  SliceWalker walker(g, level, static_cast<int>(strip), out);
  walker.run();
}

void collectSliceBreaks(const TinField &tin, const SliceSiteQuery &query, std::vector<SliceBreak> &out)
{
  std::vector<double> levels = query.levels;
  std::sort(levels.begin(), levels.end());
  levels.erase(std::unique(levels.begin(), levels.end()), levels.end());
  for (std::size_t i = 0; i + 1 < levels.size(); ++i)
  {
    const double gap = levels[i + 1] - levels[i];
    if (!(gap > 1e-9))
    {
      continue;
    }
    for (int k = 1; k < kSliceFractions; ++k)
    {
      const double level = levels[i] + gap * static_cast<double>(k) / static_cast<double>(kSliceFractions);
      if (level > 0.0)
      {
        collectBreaksAtLevel(tin, query, i, level, out);
      }
    }
  }
}

class BreakPicker
{
public:
  BreakPicker(const SliceSiteQuery &query, const std::vector<SliceBreak> &breaks, std::size_t maxSites)
      : query_(query), breaks_(breaks), maxSites_(maxSites),
        spacing_(2.0 * medianConstrainedEdgeM(query.mesh, query.quant)),
        strips_(query.levels.size() > 1 ? query.levels.size() - 1 : 1),
        quota_(std::max<std::size_t>(1, (maxSites + strips_ - 1) / strips_)), perStrip_(strips_, 0)
  {
  }

  std::vector<CorrectionSite> run()
  {
    for (int pass = 0; pass < 2 && sites_.size() < maxSites_; ++pass)
    {
      for (const SliceBreak &b : breaks_)
      {
        if (sites_.size() >= maxSites_)
        {
          break;
        }
        consider(b, pass);
      }
    }
    return std::move(sites_);
  }

private:
  void consider(const SliceBreak &b, int pass)
  {
    const std::size_t si = static_cast<std::size_t>(std::max(0, b.strip));
    if (si >= strips_ || (pass == 0 && perStrip_[si] >= quota_))
    {
      return;
    }
    for (const auto &c : centres_)
    {
      if (std::hypot(c.first - b.x, c.second - b.y) < spacing_)
      {
        return;
      }
    }
    sites_.push_back(CorrectionSite{-1, {}, b.x, b.y, b.level, b.turn});
    centres_.push_back({b.x, b.y});
    ++perStrip_[si];
  }

  const SliceSiteQuery &query_;
  const std::vector<SliceBreak> &breaks_;
  std::size_t maxSites_ = 0;
  double spacing_ = 0.0;
  std::size_t strips_ = 1;
  std::size_t quota_ = 1;
  std::vector<std::size_t> perStrip_;
  std::vector<CorrectionSite> sites_;
  std::vector<std::pair<double, double>> centres_;
};

} // namespace

std::vector<CorrectionSite> selectSliceCorrectionSites(const SliceSiteQuery &query, std::size_t maxSites)
{
  if (maxSites == 0 || query.levels.size() < 2)
  {
    return {};
  }
  const TinField tin = query.mesh.snapshot();
  std::vector<SliceBreak> breaks;
  collectSliceBreaks(tin, query, breaks);
  std::sort(breaks.begin(), breaks.end(), betterBreak);
  BreakPicker picker(query, breaks, maxSites);
  return picker.run();
}

int findCorrectionSliceOwner(const LiveCdt &mesh, const Quantizer &quant, const CorrectionSite &site)
{
  double bestDist = 1e300;
  double bestNarrow = -1.0;
  int bestFace = -1;
  for (int f = 0; f < mesh.faceCount(); ++f)
  {
    const P1Triangle t = mesh.faceP1(f);
    const double zmin = std::min({t.za, t.zb, t.zc});
    const double zmax = std::max({t.za, t.zb, t.zc});
    if (site.level < zmin - 1e-9 || site.level > zmax + 1e-9 || !(zmax > zmin) || faceHasWall(mesh, f))
    {
      continue;
    }
    const double d = pointTriDistWorld(quant, t, site.x, site.y);
    const Shape sh = shapeOf(quant, t.a, t.b, t.c);
    const double narrow = std::max(0.0, (sh.maxDeg - 90.0) / 90.0) + std::max(0.0, 1.0 - sh.minDeg / 60.0);
    if (d < bestDist - 1e-6 || (std::fabs(d - bestDist) <= 1e-6 && narrow > bestNarrow))
    {
      bestDist = d;
      bestNarrow = narrow;
      bestFace = f;
    }
  }
  return bestFace;
}

} // namespace leadline
