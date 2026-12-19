#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "interpolate/c1_surface.h"
#include "interpolate/clough_tocher.h"
#include "interpolate/face_data.h"
#include "tin_face.h"

namespace leadline
{

namespace
{

constexpr double kTieRel = 1e-12;

int localCorner(const Triangle &t, int v) { return t.a == v ? 0 : (t.b == v ? 1 : 2); }

void collectOffLevelSides(const TinField &tin, double level, std::vector<char> &sides)
{
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    const std::array<int, 3> idx = {t.a, t.b, t.c};
    for (int k = 0; k < 3; ++k)
    {
      const int a = idx[static_cast<std::size_t>(k)];
      const int b = idx[static_cast<std::size_t>((k + 1) % 3)];
      const double za = tin.depth[static_cast<std::size_t>(a)];
      const double zb = tin.depth[static_cast<std::size_t>(b)];
      if (za == level && zb != level)
      {
        sides[static_cast<std::size_t>(a)] |= static_cast<char>(zb < level ? 1 : 2);
      }
      else if (zb == level && za != level)
      {
        sides[static_cast<std::size_t>(b)] |= static_cast<char>(za < level ? 1 : 2);
      }
    }
  }
}

std::vector<char> symbolicSides(const TinField &tin, double level)
{
  const std::size_t n = tin.depth.size();
  std::vector<char> sides(n, 0);
  collectOffLevelSides(tin, level, sides);
  std::vector<char> pinned(n, 0);
  for (const ConstraintSegment &c : tin.ct.constrained)
  {
    pinned[static_cast<std::size_t>(c.u)] = 1;
    pinned[static_cast<std::size_t>(c.v)] = 1;
  }
  std::vector<char> below(n, 0);
  for (std::size_t i = 0; i < n; ++i)
  {
    const bool touchesOnly = tin.depth[i] == level && pinned[i] == 0 && sides[i] == 1;
    below[i] = static_cast<char>(tin.depth[i] < level || touchesOnly);
  }
  return below;
}

double evalMicroCubic(const std::array<double, 10> &b, double u, double v, double w)
{
  return b[0] * u * u * u + b[1] * v * v * v + b[2] * w * w * w +
         3.0 * (b[3] * u * u * v + b[4] * u * u * w + b[5] * v * v * u + b[6] * v * v * w + b[7] * w * w * u +
                b[8] * w * w * v) +
         6.0 * b[9] * u * v * w;
}

double cubicValue(const std::array<double, 4> &c, double s)
{
  const double u = 1.0 - s;
  return c[0] * u * u * u + 3.0 * c[1] * u * u * s + 3.0 * c[2] * u * s * s + c[3] * s * s * s;
}

struct Poly3
{
  double a3 = 0.0, a2 = 0.0, a1 = 0.0, a0 = 0.0;

  double at(double t) const { return ((a3 * t + a2) * t + a1) * t + a0; }
};

Poly3 polyFromControls(const std::array<double, 4> &c, double level)
{
  const double d0 = c[0] - level;
  const double d1 = c[1] - level;
  const double d2 = c[2] - level;
  const double d3 = c[3] - level;
  return Poly3{-d0 + 3.0 * d1 - 3.0 * d2 + d3, 3.0 * d0 - 6.0 * d1 + 3.0 * d2, -3.0 * d0 + 3.0 * d1, d0};
}

std::vector<double> quadraticRootsInUnit(const Poly3 &p)
{
  std::vector<double> out;
  const double a = 3.0 * p.a3;
  const double b = 2.0 * p.a2;
  const double c = p.a1;
  if (std::fabs(a) <= 1e-14 * (std::fabs(b) + std::fabs(c) + 1.0))
  {
    if (b != 0.0 && -c / b > 0.0 && -c / b < 1.0)
    {
      out.push_back(-c / b);
    }
    return out;
  }
  const double disc = b * b - 4.0 * a * c;
  if (disc < 0.0)
  {
    return out;
  }
  const double sq = std::sqrt(disc);
  for (const double r : {(-b - sq) / (2.0 * a), (-b + sq) / (2.0 * a)})
  {
    if (r > 0.0 && r < 1.0)
    {
      out.push_back(r);
    }
  }
  std::sort(out.begin(), out.end());
  return out;
}

void bisectRoot(const Poly3 &p, double lo, double hi, std::vector<double> &roots)
{
  double flo = p.at(lo);
  for (int it = 0; it < 64; ++it)
  {
    const double mid = 0.5 * (lo + hi);
    const double fm = p.at(mid);
    if (fm == 0.0)
    {
      roots.push_back(mid);
      return;
    }
    if ((flo < 0.0) != (fm < 0.0))
    {
      hi = mid;
    }
    else
    {
      lo = mid;
      flo = fm;
    }
  }
  roots.push_back(0.5 * (lo + hi));
}

void addIntervalRoot(const Poly3 &p, double lo, double hi, double zero, std::vector<double> &raw)
{
  const double flo = p.at(lo);
  const double fhi = p.at(hi);
  if (std::fabs(flo) <= zero && raw.empty())
  {
    raw.push_back(lo);
  }
  if ((flo < 0.0) != (fhi < 0.0))
  {
    bisectRoot(p, lo, hi, raw);
  }
}

std::vector<double> dedupRoots(std::vector<double> raw)
{
  std::sort(raw.begin(), raw.end());
  std::vector<double> out;
  for (const double r : raw)
  {
    if (r >= 0.0 && r <= 1.0 && (out.empty() || r - out.back() > 1e-11))
    {
      out.push_back(r);
    }
  }
  return out;
}

std::vector<double> cubicRoots(const std::array<double, 4> &c, double level)
{
  const Poly3 p = polyFromControls(c, level);
  std::vector<double> knots = {0.0};
  for (const double r : quadraticRootsInUnit(p))
  {
    knots.push_back(r);
  }
  knots.push_back(1.0);
  const double zero =
      1e-13 * (std::fabs(c[0]) + std::fabs(c[1]) + std::fabs(c[2]) + std::fabs(c[3]) + std::fabs(level) + 1.0);
  std::vector<double> raw;
  for (std::size_t i = 0; i + 1 < knots.size(); ++i)
  {
    addIntervalRoot(p, knots[i], knots[i + 1], zero, raw);
  }
  if (raw.empty() && std::fabs(p.at(1.0)) <= zero)
  {
    raw.push_back(1.0);
  }
  return dedupRoots(std::move(raw));
}

struct EndSide
{
  bool exact = false;
  bool below = false;
};

std::vector<double> interiorRoots(const std::array<double, 4> &c, double level)
{
  std::vector<double> interior;
  for (const double r : cubicRoots(c, level))
  {
    if (r > 1e-12 && r < 1.0 - 1e-12)
    {
      interior.push_back(r);
    }
  }
  return interior;
}

void addEndpointTie(std::vector<double> &roots, EndSide s0, EndSide s1)
{
  constexpr double kTie = 1e-9;
  if (s0.exact && s0.below != s1.below)
  {
    roots.push_back(kTie);
  }
  if (s1.exact && s1.below != s0.below)
  {
    roots.push_back(1.0 - kTie);
  }
}

std::vector<double> edgeRoots(const std::array<double, 4> &c, double level, EndSide s0, EndSide s1)
{
  if (c[0] == level && c[1] == level && c[2] == level && c[3] == level)
  {
    return {};
  }
  if (s0.exact && s1.exact && s0.below != s1.below)
  {
    return {s0.below ? 1.0 - 1e-9 : 1e-9};
  }
  std::vector<double> roots = interiorRoots(c, level);
  if (!(s0.exact && s1.exact))
  {
    addEndpointTie(roots, s0, s1);
  }
  return dedupRoots(std::move(roots));
}

struct EdgeEnd
{
  double x = 0.0;
  double y = 0.0;
  double f = 0.0;
  std::array<double, 2> g{};
};

std::array<double, 4> edgeControls(const EdgeEnd &a, const EdgeEnd &b)
{
  const double ex = b.x - a.x;
  const double ey = b.y - a.y;
  return {a.f, a.f + (a.g[0] * ex + a.g[1] * ey) / 3.0, b.f - (b.g[0] * ex + b.g[1] * ey) / 3.0, b.f};
}

struct CrossingPoint
{
  double x = 0.0;
  double y = 0.0;
  double s = 0.0; // perimeter coordinate in [0, 3)
};

struct ContourCtx
{
  const TinField &tin;
  const C1Surface &surface;
  const std::vector<char> &below;
  double level = 0.0;
  bool exactOppositeCubic = false;
  bool microPairFix = false;
  std::map<std::pair<int, int>, std::vector<double>> macroRoots;
  std::vector<bool> skip;
  std::vector<char> faceExact;
  std::set<std::pair<int, int>> p1Edges;
};

std::pair<int, int> edgeKey(int u, int v) { return {std::min(u, v), std::max(u, v)}; }

std::vector<double> p1Roots(const ContourCtx &ctx, int cu, int cv)
{
  if (ctx.below[static_cast<std::size_t>(cu)] == ctx.below[static_cast<std::size_t>(cv)])
  {
    return {};
  }
  constexpr double kTieOffset = 1e-9;
  const double zu = ctx.tin.depth[static_cast<std::size_t>(cu)];
  const double zv = ctx.tin.depth[static_cast<std::size_t>(cv)];
  double t = 0.0;
  if (zu == zv)
  {
    t = ctx.below[static_cast<std::size_t>(cu)] != 0 ? 1.0 - kTieOffset : kTieOffset;
  }
  else
  {
    t = std::clamp((ctx.level - zu) / (zv - zu), kTieOffset, 1.0 - kTieOffset);
  }
  return {t};
}

void markExactFaces(ContourCtx &ctx, const std::vector<double> &depths)
{
  const std::size_t nf = ctx.tin.ct.mesh.triangles.size();
  ctx.faceExact.assign(nf, 0);
  for (std::size_t f = 0; f < nf; ++f)
  {
    const Triangle &t = ctx.tin.ct.mesh.triangles[f];
    bool exact = false;
    for (const int v : {t.a, t.b, t.c})
    {
      exact = exact || depths[static_cast<std::size_t>(v)] == ctx.level;
    }
    ctx.faceExact[f] = exact ? 1 : 0;
  }
}

void collectEdgeFaces(const TinField &tin, std::map<std::pair<int, int>, std::vector<int>> &edgeFaces)
{
  for (std::size_t f = 0; f < tin.ct.mesh.triangles.size(); ++f)
  {
    const Triangle &t = tin.ct.mesh.triangles[f];
    edgeFaces[edgeKey(t.a, t.b)].push_back(static_cast<int>(f));
    edgeFaces[edgeKey(t.b, t.c)].push_back(static_cast<int>(f));
    edgeFaces[edgeKey(t.c, t.a)].push_back(static_cast<int>(f));
  }
}

std::vector<int> exactFrontier(const ContourCtx &ctx)
{
  std::vector<int> frontier;
  for (std::size_t f = 0; f < ctx.faceExact.size(); ++f)
  {
    if (ctx.faceExact[f] != 0)
    {
      frontier.push_back(static_cast<int>(f));
    }
  }
  return frontier;
}

std::vector<int> growHaloOnce(ContourCtx &ctx, const std::map<std::pair<int, int>, std::vector<int>> &edgeFaces,
                              const std::vector<int> &frontier)
{
  std::vector<int> next;
  for (const int f : frontier)
  {
    const Triangle &t = ctx.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    const std::pair<int, int> keys[3] = {edgeKey(t.a, t.b), edgeKey(t.b, t.c), edgeKey(t.c, t.a)};
    for (const auto &key : keys)
    {
      for (const int g : edgeFaces.at(key))
      {
        if (ctx.faceExact[static_cast<std::size_t>(g)] == 0)
        {
          ctx.faceExact[static_cast<std::size_t>(g)] = 1;
          next.push_back(g);
        }
      }
    }
  }
  return next;
}

void expandExactHalo(ContourCtx &ctx, int rings)
{
  if (rings <= 0 || ctx.tin.ct.mesh.triangles.empty())
  {
    return;
  }
  std::map<std::pair<int, int>, std::vector<int>> edgeFaces;
  collectEdgeFaces(ctx.tin, edgeFaces);
  std::vector<int> frontier = exactFrontier(ctx);
  for (int ring = 0; ring < rings && !frontier.empty(); ++ring)
  {
    frontier = growHaloOnce(ctx, edgeFaces, frontier);
  }
}

void collectP1Edges(ContourCtx &ctx)
{
  for (std::size_t f = 0; f < ctx.tin.ct.mesh.triangles.size(); ++f)
  {
    if (ctx.faceExact[f] == 0)
    {
      continue;
    }
    const Triangle &t = ctx.tin.ct.mesh.triangles[f];
    const std::array<int, 3> edgesU = {t.a, t.b, t.c};
    const std::array<int, 3> edgesV = {t.b, t.c, t.a};
    const bool exactVertex = ctx.tin.depth[static_cast<std::size_t>(t.a)] == ctx.level ||
                             ctx.tin.depth[static_cast<std::size_t>(t.b)] == ctx.level ||
                             ctx.tin.depth[static_cast<std::size_t>(t.c)] == ctx.level;
    for (int k = 0; k < 3; ++k)
    {
      const int u = edgesU[static_cast<std::size_t>(k)];
      const int v = edgesV[static_cast<std::size_t>(k)];
      if (!ctx.exactOppositeCubic || !exactVertex || ctx.tin.depth[static_cast<std::size_t>(u)] == ctx.level ||
          ctx.tin.depth[static_cast<std::size_t>(v)] == ctx.level)
      {
        ctx.p1Edges.insert(edgeKey(u, v));
      }
    }
  }
}

void buildExactFaces(ContourCtx &ctx, const std::vector<double> &depths)
{
  markExactFaces(ctx, depths);
  if (ctx.surface.exactHaloDepth > 0)
  {
    expandExactHalo(ctx, ctx.surface.exactHaloDepth);
  }
  collectP1Edges(ctx);
}

const std::vector<double> &macroEdgeRoots(ContourCtx &ctx, int face, int u, int v)
{
  const std::pair<int, int> key = edgeKey(u, v);
  const auto it = ctx.macroRoots.find(key);
  if (it != ctx.macroRoots.end())
  {
    return it->second;
  }
  const int cu = key.first;
  const int cv = key.second;
  if (ctx.p1Edges.count(key) != 0)
  {
    return ctx.macroRoots.emplace(key, p1Roots(ctx, cu, cv)).first->second;
  }
  const Triangle &t = ctx.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const Point &pu = ctx.tin.ct.mesh.vertices[static_cast<std::size_t>(cu)];
  const Point &pv = ctx.tin.ct.mesh.vertices[static_cast<std::size_t>(cv)];
  const double zu = ctx.tin.depth[static_cast<std::size_t>(cu)];
  const double zv = ctx.tin.depth[static_cast<std::size_t>(cv)];
  const EdgeEnd a{static_cast<double>(pu.x), static_cast<double>(pu.y), zu,
                  ctx.surface.cornerGrad[static_cast<std::size_t>(face) * 3 + localCorner(t, cu)]};
  const EdgeEnd b{static_cast<double>(pv.x), static_cast<double>(pv.y), zv,
                  ctx.surface.cornerGrad[static_cast<std::size_t>(face) * 3 + localCorner(t, cv)]};
  const EndSide s0{zu == ctx.level, ctx.below[static_cast<std::size_t>(cu)] != 0};
  const EndSide s1{zv == ctx.level, ctx.below[static_cast<std::size_t>(cv)] != 0};
  return ctx.macroRoots.emplace(key, edgeRoots(edgeControls(a, b), ctx.level, s0, s1)).first->second;
}

struct CrossingSink
{
  std::vector<CrossingPoint> &out;
  double sBase = 0.0;
};

void appendMacroCrossings(const ContourCtx &ctx, int u, int v, const std::vector<double> &roots, CrossingSink &sink)
{
  const int cu = std::min(u, v);
  const int cv = std::max(u, v);
  const Point &pu = ctx.tin.ct.mesh.vertices[static_cast<std::size_t>(cu)];
  const Point &pv = ctx.tin.ct.mesh.vertices[static_cast<std::size_t>(cv)];
  for (const double tCanon : roots)
  {
    const double tLocal = u == cu ? tCanon : 1.0 - tCanon;
    const double x = static_cast<double>(pu.x) + tCanon * static_cast<double>(pv.x - pu.x);
    const double y = static_cast<double>(pu.y) + tCanon * static_cast<double>(pv.y - pu.y);
    sink.out.push_back(CrossingPoint{x, y, sink.sBase + tLocal});
  }
}

void appendSpokeCrossings(const std::array<CloughTocherMicro, 3> &micros, const std::vector<double> &roots,
                          int vertexLocal, bool reverse, CrossingSink &sink)
{
  const CloughTocherMicro &m = micros[static_cast<std::size_t>(vertexLocal)];
  for (std::size_t idx = 0; idx < roots.size(); ++idx)
  {
    const double sCanon = roots[reverse ? roots.size() - 1 - idx : idx];
    const double tLocal = reverse ? 1.0 - sCanon : sCanon;
    const double x = m.ax + sCanon * (m.cx - m.ax);
    const double y = m.ay + sCanon * (m.cy - m.ay);
    sink.out.push_back(CrossingPoint{x, y, sink.sBase + tLocal});
  }
}

std::array<std::array<double, 4>, 3> microEdgeControls(const CloughTocherMicro &m)
{
  return {{{m.ord[0], m.ord[3], m.ord[5], m.ord[1]},
           {m.ord[1], m.ord[6], m.ord[8], m.ord[2]},
           {m.ord[2], m.ord[7], m.ord[4], m.ord[0]}}};
}

double boundaryValueAt(const CloughTocherMicro &m, double perimeterS, double level)
{
  double s = perimeterS;
  while (s >= 3.0)
  {
    s -= 3.0;
  }
  while (s < 0.0)
  {
    s += 3.0;
  }
  const int edge = std::min(2, static_cast<int>(std::floor(s)));
  const double t = s - static_cast<double>(edge);
  return cubicValue(microEdgeControls(m)[static_cast<std::size_t>(edge)], t) - level;
}

std::vector<CrossingPoint> transverseCrossings(const CloughTocherMicro &m, const std::vector<CrossingPoint> &cross,
                                               double level)
{
  std::vector<CrossingPoint> ordered = cross;
  std::sort(ordered.begin(), ordered.end(), [](const CrossingPoint &a, const CrossingPoint &b) { return a.s < b.s; });
  std::vector<CrossingPoint> out;
  const std::size_t count = ordered.size();
  for (std::size_t i = 0; i < count; ++i)
  {
    const double s = ordered[i].s;
    const double prevS = i == 0 ? ordered[count - 1].s - 3.0 : ordered[i - 1].s;
    const double nextS = i + 1 == count ? ordered[0].s + 3.0 : ordered[i + 1].s;
    const double before = boundaryValueAt(m, 0.5 * (prevS + s), level);
    const double after = boundaryValueAt(m, 0.5 * (s + nextS), level);
    if ((before < 0.0) != (after < 0.0))
    {
      out.push_back(ordered[i]);
    }
  }
  return out;
}

struct MicroEmitCtx
{
  const CloughTocherMicro &micro;
  double level = 0.0;
  bool microPairFix = false;
};

void emitMicroPairs(const MicroEmitCtx &ctx, bool centerAbove, const std::vector<CrossingPoint> &pts,
                    std::vector<IsoSeg> &out, int face)
{
  const std::size_t n = pts.size();
  for (std::size_t i = 0; i < n; ++i)
  {
    const CrossingPoint &a = pts[i];
    const CrossingPoint &b = pts[(i + 1) % n];
    double delta = b.s - a.s;
    if (delta <= 0.0)
    {
      delta += 3.0;
    }
    if ((boundaryValueAt(ctx.micro, a.s + 0.5 * delta, ctx.level) >= 0.0) == centerAbove)
    {
      continue;
    }
    out.push_back(IsoSeg{a.x, a.y, b.x, b.y, face});
  }
}

void emitMicroSegments(const MicroEmitCtx &ctx, const std::vector<CrossingPoint> &cross, std::vector<IsoSeg> &out,
                       int face)
{
  if (!ctx.microPairFix && (cross.size() < 2 || cross.size() % 2 != 0))
  {
    return;
  }
  const bool centerAbove = evalMicroCubic(ctx.micro.ord, 1.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0) - ctx.level >= 0.0;
  const std::vector<CrossingPoint> ordered =
      ctx.microPairFix ? transverseCrossings(ctx.micro, cross, ctx.level) : cross;
  if (ctx.microPairFix && ordered.size() % 2 != 0)
  {
    return;
  }
  if (ordered.size() < 2)
  {
    return;
  }
  if (ctx.microPairFix && ordered.size() == 2)
  {
    out.push_back(IsoSeg{ordered[0].x, ordered[0].y, ordered[1].x, ordered[1].y, face});
    return;
  }
  emitMicroPairs(ctx, centerAbove, ordered, out, face);
}

std::vector<double> spokeRootValues(const CloughTocherMicro &micro, double level, EndSide startSide)
{
  const std::array<double, 4> controls = {micro.ord[0], micro.ord[4], micro.ord[7], micro.ord[2]};
  const double endValue = micro.ord[2];
  EndSide endSide{endValue == level, endValue == level ? startSide.below : endValue < level};
  return edgeRoots(controls, level, startSide, endSide);
}

struct FaceWork
{
  std::array<CloughTocherMicro, 3> micros{};
  std::array<std::vector<double>, 3> spokeRoots{};
  std::array<int, 3> idx{};
};

FaceWork prepareFace(const ContourCtx &ctx, int face)
{
  const Triangle &t = ctx.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  FaceWork work;
  work.idx = {t.a, t.b, t.c};
  std::array<V2, 3> u{};
  std::array<double, 3> f{};
  std::array<std::array<double, 2>, 3> g{};
  for (std::size_t i = 0; i < 3; ++i)
  {
    const Point &p = ctx.tin.ct.mesh.vertices[static_cast<std::size_t>(work.idx[i])];
    u[i] = {static_cast<double>(p.x), static_cast<double>(p.y)};
    f[i] = ctx.tin.depth[static_cast<std::size_t>(work.idx[i])];
    g[i] = ctx.surface.cornerGrad[static_cast<std::size_t>(face) * 3 + static_cast<int>(i)];
  }
  work.micros = cloughTocherMicros(u, f, g);
  for (int j = 0; j < 3; ++j)
  {
    const std::size_t v = static_cast<std::size_t>(work.idx[static_cast<std::size_t>(j)]);
    const EndSide start{ctx.tin.depth[v] == ctx.level, ctx.below[v] != 0};
    work.spokeRoots[static_cast<std::size_t>(j)] =
        spokeRootValues(work.micros[static_cast<std::size_t>(j)], ctx.level, start);
  }
  return work;
}

bool faceStraddlesLevel(const ContourCtx &ctx, const Triangle &t)
{
  const double lo =
      std::min({ctx.tin.depth[static_cast<std::size_t>(t.a)], ctx.tin.depth[static_cast<std::size_t>(t.b)],
                ctx.tin.depth[static_cast<std::size_t>(t.c)]});
  const double hi =
      std::max({ctx.tin.depth[static_cast<std::size_t>(t.a)], ctx.tin.depth[static_cast<std::size_t>(t.b)],
                ctx.tin.depth[static_cast<std::size_t>(t.c)]});
  return ctx.level >= lo && ctx.level <= hi;
}

std::vector<CrossingPoint> collectMicroCrossings(ContourCtx &ctx, int face, const FaceWork &work, int k)
{
  std::vector<CrossingPoint> cross;
  const int va = work.idx[static_cast<std::size_t>(k)];
  const int vb = work.idx[static_cast<std::size_t>((k + 1) % 3)];
  CrossingSink macroSink{cross, 0.0};
  appendMacroCrossings(ctx, va, vb, macroEdgeRoots(ctx, face, va, vb), macroSink);
  const int spokeNext = (k + 1) % 3;
  const int spokeCur = k;
  CrossingSink nextSink{cross, 1.0};
  appendSpokeCrossings(work.micros, work.spokeRoots[static_cast<std::size_t>(spokeNext)], spokeNext, false, nextSink);
  CrossingSink curSink{cross, 2.0};
  appendSpokeCrossings(work.micros, work.spokeRoots[static_cast<std::size_t>(spokeCur)], spokeCur, true, curSink);
  return cross;
}

std::array<double, 2> canonicalPoint(const TinField &tin, int u, int v, double t)
{
  const Point &pu = tin.ct.mesh.vertices[static_cast<std::size_t>(u)];
  const Point &pv = tin.ct.mesh.vertices[static_cast<std::size_t>(v)];
  return {static_cast<double>(pu.x) + t * static_cast<double>(pv.x - pu.x),
          static_cast<double>(pu.y) + t * static_cast<double>(pv.y - pu.y)};
}

void contourExactFace(ContourCtx &ctx, int face, std::vector<IsoSeg> &out)
{
  const Triangle &t = ctx.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> idx = {t.a, t.b, t.c};
  std::vector<std::array<double, 2>> pts;
  for (int k = 0; k < 3; ++k)
  {
    const int u = idx[static_cast<std::size_t>(k)];
    const int v = idx[static_cast<std::size_t>((k + 1) % 3)];
    const int cu = std::min(u, v);
    const int cv = std::max(u, v);
    const std::pair<int, int> key = edgeKey(cu, cv);
    const std::vector<double> roots = (ctx.p1Edges.count(key) != 0 || !ctx.exactOppositeCubic)
                                          ? p1Roots(ctx, cu, cv)
                                          : macroEdgeRoots(ctx, face, u, v);
    for (const double r : roots)
    {
      pts.push_back(canonicalPoint(ctx.tin, cu, cv, r));
    }
  }
  if (pts.size() == 2 && (pts[0][0] != pts[1][0] || pts[0][1] != pts[1][1]))
  {
    out.push_back(IsoSeg{pts[0][0], pts[0][1], pts[1][0], pts[1][1], face});
  }
}

void contourFace(ContourCtx &ctx, int face, std::vector<IsoSeg> &out)
{
  if (static_cast<std::size_t>(face) < ctx.skip.size() && ctx.skip[static_cast<std::size_t>(face)])
  {
    return;
  }
  if (ctx.faceExact[static_cast<std::size_t>(face)] != 0)
  {
    contourExactFace(ctx, face, out);
    return;
  }
  const Triangle &t = ctx.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  if (!faceStraddlesLevel(ctx, t))
  {
    return;
  }
  const FaceWork work = prepareFace(ctx, face);
  for (int k = 0; k < 3; ++k)
  {
    const std::vector<CrossingPoint> cross = collectMicroCrossings(ctx, face, work, k);
    emitMicroSegments(MicroEmitCtx{work.micros[static_cast<std::size_t>(k)], ctx.level, ctx.microPairFix}, cross, out,
                      face);
  }
}

} // namespace

IsoLevel contourLevelC1(const TinField &tin, const C1Surface &surface, double level)
{
  return contourLevelC1(tin, surface, level, {});
}

IsoLevel contourLevelC1(const TinField &tin, const C1Surface &surface, double level, const std::vector<bool> &skipFace)
{
  IsoLevel out;
  out.level = level;
  if (tin.ct.mesh.triangles.empty())
  {
    return out;
  }
  const std::vector<char> below = symbolicSides(tin, level);
  ContourCtx ctx{tin, surface, below, level, surface.exactOppositeCubic, surface.microPairFix, {}, skipFace, {}, {}};
  buildExactFaces(ctx, tin.depth);
  out.segs.reserve(tin.ct.mesh.triangles.size() / 8 + 1);
  for (int f = 0; f < static_cast<int>(tin.ct.mesh.triangles.size()); ++f)
  {
    contourFace(ctx, f, out.segs);
  }
  return out;
}

} // namespace leadline
