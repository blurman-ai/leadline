#include "interpolate/correction_loop.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

#include "cdt.h"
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

std::optional<Point> latticePoint(const P1Triangle &t, int i, int j)
{
  const int k = kLattice - i - j;
  const Point corners[3] = {t.a, t.b, t.c};
  const double x = (i * static_cast<double>(corners[0].x) + j * static_cast<double>(corners[1].x) +
                    k * static_cast<double>(corners[2].x)) /
                   kLattice;
  const double y = (i * static_cast<double>(corners[0].y) + j * static_cast<double>(corners[1].y) +
                    k * static_cast<double>(corners[2].y)) /
                   kLattice;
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
};

bool evaluateLattice(ForcedCtx &ctx, int i, int j, SearchScore &out)
{
  const std::optional<Point> p = latticePoint(ctx.tri, i, j);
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
  if (!stopRuleHolds(ctx.neighbours, child, destroyed, childSliverCount(ctx.q, ctx.tri, *p)))
  {
    return false;
  }
  out = SearchScore{destroyed, child.maxDeg, child.minDeg, *p};
  return true;
}

std::optional<SearchScore> searchLattice(ForcedCtx &ctx)
{
  std::optional<SearchScore> best;
  for (int i = 1; i < kLattice; ++i)
  {
    for (int j = 1; j < kLattice - i; ++j)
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
  ForcedCtx ctx{quant, tri, neighbours, spacingM, &cav, {}};
  const std::optional<SearchScore> best = searchLattice(ctx);
  if (!best.has_value())
  {
    return std::nullopt;
  }
  return CorrectionForcedChoice{best->p,      spacingM,       best->destroyed, owner.minDeg,
                                owner.maxDeg, best->childMin, best->childMax};
}

} // namespace leadline
