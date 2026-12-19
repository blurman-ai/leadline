#include "interpolate/c1_surface.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <utility>
#include <vector>

#include "dcel_ops.h"
#include "geomorph/slope.h"
#include "interpolate/clough_tocher.h"
#include "interpolate/face_data.h"
#include "tin_face.h"

namespace leadline
{

namespace
{

struct Dsu
{
  std::vector<int> p;

  explicit Dsu(std::size_t n) : p(n)
  {
    for (std::size_t i = 0; i < n; ++i)
    {
      p[i] = static_cast<int>(i);
    }
  }

  int find(int x)
  {
    while (p[static_cast<std::size_t>(x)] != x)
    {
      const int parent = p[static_cast<std::size_t>(x)];
      p[static_cast<std::size_t>(x)] = p[static_cast<std::size_t>(parent)];
      x = parent;
    }
    return x;
  }

  void unite(int a, int b)
  {
    a = find(a);
    b = find(b);
    if (a != b)
    {
      p[static_cast<std::size_t>(std::max(a, b))] = std::min(a, b);
    }
  }
};

int localCorner(const Triangle &t, int v) { return t.a == v ? 0 : (t.b == v ? 1 : 2); }

int cornerVertex(const Triangle &t, int k) { return k == 0 ? t.a : (k == 1 ? t.b : t.c); }

struct NormalAcc
{
  double a11 = 0.0, a12 = 0.0, a22 = 0.0, b1 = 0.0, b2 = 0.0;
  int n = 0;
};

struct Direction
{
  std::int64_t dx = 0;
  std::int64_t dy = 0;
};

struct Sector
{
  int vertex = -1;
  std::vector<int> corners;
  NormalAcc normal;
  std::array<double, 2> grad{0.0, 0.0};
  std::vector<Direction> contourDirs;
};

void unionFreeEdges(const TinField &tin, const Dcel &dcel, Dsu &dsu, bool bridgeConstrained)
{
  for (int h = 0; h < static_cast<int>(dcel.halfEdges.size()); ++h)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(h)];
    const bool equalDepthContour = e.constrained && tin.depth[static_cast<std::size_t>(e.origin)] ==
                                                        tin.depth[static_cast<std::size_t>(halfEdgeDest(dcel, h))];
    if (e.twin < 0 || h > e.twin || e.wall || (e.constrained && (!bridgeConstrained || equalDepthContour)))
    {
      continue;
    }
    const int f2 = dcel.halfEdges[static_cast<std::size_t>(e.twin)].face;
    const Triangle &t1 = tin.ct.mesh.triangles[static_cast<std::size_t>(e.face)];
    const Triangle &t2 = tin.ct.mesh.triangles[static_cast<std::size_t>(f2)];
    for (const int v : {e.origin, halfEdgeDest(dcel, h)})
    {
      dsu.unite(e.face * 3 + localCorner(t1, v), f2 * 3 + localCorner(t2, v));
    }
  }
}

std::set<std::pair<int, int>> wallEdges(const Dcel &dcel)
{
  std::set<std::pair<int, int>> out;
  for (int h = 0; h < static_cast<int>(dcel.halfEdges.size()); ++h)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(h)];
    if (e.wall)
    {
      const int d = halfEdgeDest(dcel, h);
      out.emplace(std::min(e.origin, d), std::max(e.origin, d));
    }
  }
  return out;
}

struct NormalCtx
{
  const TinField &tin;
  const std::set<std::pair<int, int>> &walls;
  const std::vector<int> &cornerSector;
  std::vector<Sector> &sectors;
};

void accumulateCornerNormal(const NormalCtx &c, const Triangle &t, int face, int k)
{
  const int v = cornerVertex(t, k);
  const Point &pv = c.tin.ct.mesh.vertices[static_cast<std::size_t>(v)];
  const double zv = c.tin.depth[static_cast<std::size_t>(v)];
  NormalAcc &acc = c.sectors[static_cast<std::size_t>(c.cornerSector[static_cast<std::size_t>(3 * face + k)])].normal;
  for (int j = 1; j <= 2; ++j)
  {
    const int w = cornerVertex(t, (k + j) % 3);
    if (c.walls.count({std::min(v, w), std::max(v, w)}) != 0)
    {
      continue;
    }
    const Point &pw = c.tin.ct.mesh.vertices[static_cast<std::size_t>(w)];
    const double dx = static_cast<double>(pw.x - pv.x);
    const double dy = static_cast<double>(pw.y - pv.y);
    const double dz = c.tin.depth[static_cast<std::size_t>(w)] - zv;
    acc.a11 += dx * dx;
    acc.a12 += dx * dy;
    acc.a22 += dy * dy;
    acc.b1 += dx * dz;
    acc.b2 += dy * dz;
    ++acc.n;
  }
}

void gatherSectorNormals(const TinField &tin, const std::set<std::pair<int, int>> &walls,
                         const std::vector<int> &cornerSector, std::vector<Sector> &sectors)
{
  const NormalCtx ctx{tin, walls, cornerSector, sectors};
  for (int f = 0; f < static_cast<int>(tin.ct.mesh.triangles.size()); ++f)
  {
    const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    for (int k = 0; k < 3; ++k)
    {
      accumulateCornerNormal(ctx, t, f, k);
    }
  }
}

std::array<double, 2> fallbackFaceAverage(const TinField &tin, const Sector &s)
{
  double sx = 0.0;
  double sy = 0.0;
  for (const int c : s.corners)
  {
    const FaceSlope fs = faceSlope(tin, c / 3);
    sx += fs.dzdx;
    sy += fs.dzdy;
  }
  const double w = s.corners.empty() ? 1.0 : static_cast<double>(s.corners.size());
  return {sx / w, sy / w};
}

void solveSectorGradients(const TinField &tin, std::vector<Sector> &sectors)
{
  for (Sector &s : sectors)
  {
    const NormalAcc &e = s.normal;
    const double det = e.a11 * e.a22 - e.a12 * e.a12;
    s.grad = (e.n >= 2 && det != 0.0)
                 ? std::array<double, 2>{(e.b1 * e.a22 - e.b2 * e.a12) / det, (e.a11 * e.b2 - e.a12 * e.b1) / det}
                 : fallbackFaceAverage(tin, s);
  }
}

void addEdgeDirections(const TinField &tin, const Dcel &dcel, int h, const std::vector<int> &cornerSector,
                       std::vector<Sector> &sectors)
{
  const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(h)];
  if (!e.constrained || e.wall)
  {
    return;
  }
  const int u = e.origin;
  const int v = halfEdgeDest(dcel, h);
  if (tin.depth[static_cast<std::size_t>(u)] != tin.depth[static_cast<std::size_t>(v)])
  {
    return;
  }
  const Point &pu = tin.ct.mesh.vertices[static_cast<std::size_t>(u)];
  const Point &pv = tin.ct.mesh.vertices[static_cast<std::size_t>(v)];
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(e.face)];
  const int secU = cornerSector[static_cast<std::size_t>(3 * e.face + localCorner(t, u))];
  const int secV = cornerSector[static_cast<std::size_t>(3 * e.face + localCorner(t, v))];
  sectors[static_cast<std::size_t>(secU)].contourDirs.push_back(Direction{pv.x - pu.x, pv.y - pu.y});
  sectors[static_cast<std::size_t>(secV)].contourDirs.push_back(Direction{pu.x - pv.x, pu.y - pv.y});
}

void addContourDirections(const TinField &tin, const Dcel &dcel, const std::vector<int> &cornerSector,
                          std::vector<Sector> &sectors)
{
  for (int h = 0; h < static_cast<int>(dcel.halfEdges.size()); ++h)
  {
    addEdgeDirections(tin, dcel, h, cornerSector, sectors);
  }
}

bool allCollinear(const std::vector<Direction> &dirs)
{
  const Direction d0 = dirs.front();
  for (const Direction &d : dirs)
  {
    const __int128 cross = static_cast<__int128>(d0.dx) * static_cast<__int128>(d.dy) -
                           static_cast<__int128>(d0.dy) * static_cast<__int128>(d.dx);
    if (cross != 0)
    {
      return false;
    }
  }
  return true;
}

void projectContourTangents(std::vector<Sector> &sectors, C1Surface &out)
{
  for (Sector &s : sectors)
  {
    if (s.contourDirs.empty())
    {
      continue;
    }
    if (!allCollinear(s.contourDirs))
    {
      s.grad = {0.0, 0.0};
      ++out.contourSectorsZeroed;
      continue;
    }
    const double dx = static_cast<double>(s.contourDirs.front().dx);
    const double dy = static_cast<double>(s.contourDirs.front().dy);
    const double len2 = dx * dx + dy * dy;
    if (len2 > 0.0)
    {
      const double dot = (s.grad[0] * dx + s.grad[1] * dy) / len2;
      s.grad[0] -= dot * dx;
      s.grad[1] -= dot * dy;
    }
  }
}

void fillCornerGrad(const std::vector<Sector> &sectors, const std::vector<int> &cornerSector,
                    std::vector<std::array<double, 2>> &cornerGrad)
{
  for (std::size_t c = 0; c < cornerSector.size(); ++c)
  {
    cornerGrad[c] = sectors[static_cast<std::size_t>(cornerSector[c])].grad;
  }
}

struct FaceRangeModel
{
  std::array<double, 30> base{};
  std::array<std::array<double, 6>, 30> coef{};
};

struct FaceInput
{
  std::array<V2, 3> u{};
  std::array<double, 3> f{};
};

FaceInput faceInput(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> idx = {t.a, t.b, t.c};
  FaceInput out;
  for (std::size_t i = 0; i < 3; ++i)
  {
    const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(idx[i])];
    out.u[i] = {static_cast<double>(p.x), static_cast<double>(p.y)};
    out.f[i] = tin.depth[static_cast<std::size_t>(idx[i])];
  }
  return out;
}

void flattenMicros(const std::array<CloughTocherMicro, 3> &micros, std::array<double, 30> &out)
{
  for (int k = 0; k < 3; ++k)
  {
    for (int j = 0; j < 10; ++j)
    {
      out[static_cast<std::size_t>(10 * k + j)] = micros[static_cast<std::size_t>(k)].ord[static_cast<std::size_t>(j)];
    }
  }
}

std::array<double, 30> controlsForBasis(const FaceInput &fi, int basis)
{
  std::array<std::array<double, 2>, 3> g{};
  if (basis >= 0)
  {
    g[static_cast<std::size_t>(basis / 2)][static_cast<std::size_t>(basis % 2)] = 1.0;
  }
  std::array<double, 30> out{};
  flattenMicros(cloughTocherMicros(fi.u, fi.f, g), out);
  return out;
}

FaceRangeModel faceRangeModel(const TinField &tin, int face)
{
  const FaceInput fi = faceInput(tin, face);
  FaceRangeModel m;
  m.base = controlsForBasis(fi, -1);
  for (int a = 0; a < 6; ++a)
  {
    const std::array<double, 30> vals = controlsForBasis(fi, a);
    for (int j = 0; j < 30; ++j)
    {
      m.coef[static_cast<std::size_t>(j)][static_cast<std::size_t>(a)] =
          vals[static_cast<std::size_t>(j)] - m.base[static_cast<std::size_t>(j)];
    }
  }
  return m;
}

double faceRangeValue(const FaceRangeModel &m, int control, const std::array<std::array<double, 2>, 3> &g)
{
  double val = m.base[static_cast<std::size_t>(control)];
  for (int k = 0; k < 3; ++k)
  {
    val +=
        m.coef[static_cast<std::size_t>(control)][static_cast<std::size_t>(2 * k)] * g[static_cast<std::size_t>(k)][0] +
        m.coef[static_cast<std::size_t>(control)][static_cast<std::size_t>(2 * k + 1)] *
            g[static_cast<std::size_t>(k)][1];
  }
  return val;
}

std::array<std::array<double, 2>, 3> faceGradients(const std::vector<std::array<double, 2>> &cornerGrad, int face)
{
  return {cornerGrad[static_cast<std::size_t>(3 * face)], cornerGrad[static_cast<std::size_t>(3 * face + 1)],
          cornerGrad[static_cast<std::size_t>(3 * face + 2)]};
}

struct RangeBand
{
  double lo = 0.0;
  double hi = 0.0;
  double tol = 0.0;
};

RangeBand bandOf(const TinField &tin, int face)
{
  const std::array<double, 3> z = faceDepths(tin, face);
  RangeBand b;
  b.lo = std::min({z[0], z[1], z[2]});
  b.hi = std::max({z[0], z[1], z[2]});
  b.tol = 1e-12 * (1.0 + std::max(std::fabs(b.lo), std::fabs(b.hi)));
  return b;
}

double rangeCensus(const TinField &tin, const std::vector<std::array<double, 2>> &cornerGrad, int &ringing)
{
  double worst = 0.0;
  ringing = 0;
  for (int f = 0; f < static_cast<int>(tin.ct.mesh.triangles.size()); ++f)
  {
    const RangeBand b = bandOf(tin, f);
    const std::array<double, 2> span = cloughTocherPatchControlSpan(tin, cornerGrad, f);
    const double over = std::max({0.0, b.lo - span[0], span[1] - b.hi});
    worst = std::max(worst, over);
    ringing += over > b.tol ? 1 : 0;
  }
  return worst;
}

bool clampEdge(Sector &s, const Point &pv, const Point &pw, double fv, double fw)
{
  const double dx = static_cast<double>(pw.x - pv.x);
  const double dy = static_cast<double>(pw.y - pv.y);
  const double len2 = dx * dx + dy * dy;
  if (!(len2 > 0.0))
  {
    return false;
  }
  const double dot = s.grad[0] * dx + s.grad[1] * dy;
  const double target = std::clamp(dot, 3.0 * (std::min(fv, fw) - fv), 3.0 * (std::max(fv, fw) - fv));
  if (target == dot)
  {
    return false;
  }
  const double scale = (target - dot) / len2;
  s.grad[0] += scale * dx;
  s.grad[1] += scale * dy;
  return true;
}

void clampCornerEdges(const TinField &tin, Sector &s, int corner, bool &changed)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(corner / 3)];
  const std::size_t v = static_cast<std::size_t>(s.vertex);
  for (int k = 0; k < 3; ++k)
  {
    const int w = cornerVertex(t, k);
    if (w != s.vertex)
    {
      changed = clampEdge(s, tin.ct.mesh.vertices[v], tin.ct.mesh.vertices[static_cast<std::size_t>(w)], tin.depth[v],
                          tin.depth[static_cast<std::size_t>(w)]) ||
                changed;
    }
  }
}

void clampSectorTangents(const TinField &tin, Sector &s)
{
  for (int it = 0; it < 12; ++it)
  {
    bool changed = false;
    for (const int c : s.corners)
    {
      clampCornerEdges(tin, s, c, changed);
    }
    if (!changed)
    {
      break;
    }
  }
}

void clampTangentBounds(const TinField &tin, std::vector<Sector> &sectors,
                        std::vector<std::array<double, 2>> &cornerGrad)
{
  for (Sector &s : sectors)
  {
    clampSectorTangents(tin, s);
    for (const int c : s.corners)
    {
      cornerGrad[static_cast<std::size_t>(c)] = s.grad;
    }
  }
}

double faceContractionFactor(const FaceRangeModel &m, const TinField &tin, int face,
                             const std::array<std::array<double, 2>, 3> &g, bool &violates)
{
  const RangeBand b = bandOf(tin, face);
  double alpha = 1.0;
  violates = false;
  for (int j = 0; j < 30; ++j)
  {
    const double val = faceRangeValue(m, j, g);
    const double base = m.base[static_cast<std::size_t>(j)];
    if (val > b.hi + b.tol && val > base)
    {
      violates = true;
      alpha = std::min(alpha, std::max(0.0, (b.hi - base) / (val - base)));
    }
    else if (val < b.lo - b.tol && val < base)
    {
      violates = true;
      alpha = std::min(alpha, std::max(0.0, (b.lo - base) / (val - base)));
    }
    else if (val > b.hi + b.tol || val < b.lo - b.tol)
    {
      violates = true;
    }
  }
  return std::clamp(alpha, 0.0, 1.0);
}

struct RangeCtx
{
  const TinField &tin;
  std::vector<Sector> &sectors;
  const std::vector<int> &cornerSector;
  std::vector<std::array<double, 2>> &cornerGrad;
  std::vector<std::unique_ptr<FaceRangeModel>> &models;
};

FaceRangeModel &faceModel(RangeCtx &ctx, int face)
{
  std::unique_ptr<FaceRangeModel> &slot = ctx.models[static_cast<std::size_t>(face)];
  if (slot == nullptr)
  {
    slot = std::make_unique<FaceRangeModel>(faceRangeModel(ctx.tin, face));
  }
  return *slot;
}

void scaleFaceSectors(int face, double alpha, RangeCtx &ctx, std::set<int> &active)
{
  active.insert(face);
  for (int k = 0; k < 3; ++k)
  {
    Sector &s = ctx.sectors[static_cast<std::size_t>(ctx.cornerSector[static_cast<std::size_t>(3 * face + k)])];
    s.grad[0] *= alpha;
    s.grad[1] *= alpha;
    for (const int c : s.corners)
    {
      ctx.cornerGrad[static_cast<std::size_t>(c)] = s.grad;
      active.insert(c / 3);
    }
  }
}

bool projectFaceOnce(int face, RangeCtx &ctx, C1Surface &out, std::set<int> &active)
{
  const FaceRangeModel &model = faceModel(ctx, face);
  const std::array<std::array<double, 2>, 3> g = faceGradients(ctx.cornerGrad, face);
  bool violates = false;
  double alpha = faceContractionFactor(model, ctx.tin, face, g, violates);
  if (!violates)
  {
    return false;
  }
  if (alpha >= 1.0)
  {
    alpha = 0.5;
  }
  scaleFaceSectors(face, alpha, ctx, active);
  ++out.rangeIterations;
  return true;
}

void fillInitialActive(const TinField &tin, const std::vector<std::array<double, 2>> &cornerGrad, std::set<int> &active)
{
  for (int f = 0; f < static_cast<int>(tin.ct.mesh.triangles.size()); ++f)
  {
    const RangeBand b = bandOf(tin, f);
    const std::array<double, 2> span = cloughTocherPatchControlSpan(tin, cornerGrad, f);
    if (span[0] < b.lo - b.tol || span[1] > b.hi + b.tol)
    {
      active.insert(f);
    }
  }
}

struct EdgeBound
{
  double nx = 0.0;
  double ny = 0.0;
  double b = 0.0; // n . g <= b, always b >= 0 since zero gradient is feasible
};

void addEdgeBounds(const TinField &tin, const Sector &s, std::vector<EdgeBound> &bounds)
{
  const std::size_t v = static_cast<std::size_t>(s.vertex);
  const Point &pv = tin.ct.mesh.vertices[v];
  const double fv = tin.depth[v];
  for (const int c : s.corners)
  {
    const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(c / 3)];
    for (int k = 0; k < 3; ++k)
    {
      const int w = cornerVertex(t, k);
      if (w == s.vertex)
      {
        continue;
      }
      const Point &pw = tin.ct.mesh.vertices[static_cast<std::size_t>(w)];
      const double dx = static_cast<double>(pw.x - pv.x);
      const double dy = static_cast<double>(pw.y - pv.y);
      if (dx == 0.0 && dy == 0.0)
      {
        continue;
      }
      const double fw = tin.depth[static_cast<std::size_t>(w)];
      const double lower = 3.0 * (std::min(fv, fw) - fv);
      const double upper = 3.0 * (std::max(fv, fw) - fv);
      bounds.push_back(EdgeBound{dx, dy, upper});
      bounds.push_back(EdgeBound{-dx, -dy, -lower});
    }
  }
}

bool edgeBoundsFeasible(const std::vector<EdgeBound> &bounds, double x, double y)
{
  for (const EdgeBound &e : bounds)
  {
    const double violation = e.nx * x + e.ny * y - e.b;
    if (violation > 1e-13 * (1.0 + std::fabs(e.b)))
    {
      return false;
    }
  }
  return true;
}

struct GradientCandidate
{
  bool have = false;
  std::array<double, 2> point{0.0, 0.0};
  double dist = 0.0;
};

void considerGradient(const std::vector<EdgeBound> &bounds, const std::array<double, 2> &g, double x, double y,
                      GradientCandidate &best)
{
  if (!edgeBoundsFeasible(bounds, x, y))
  {
    return;
  }
  const double dx = x - g[0];
  const double dy = y - g[1];
  const double d = dx * dx + dy * dy;
  if (!best.have || d < best.dist)
  {
    best = GradientCandidate{true, {x, y}, d};
  }
}

void considerProjectedBounds(const std::vector<EdgeBound> &bounds, const std::array<double, 2> &g,
                             GradientCandidate &best)
{
  for (const EdgeBound &e : bounds)
  {
    const double n2 = e.nx * e.nx + e.ny * e.ny;
    if (n2 > 0.0)
    {
      const double s = (e.nx * g[0] + e.ny * g[1] - e.b) / n2;
      considerGradient(bounds, g, g[0] - s * e.nx, g[1] - s * e.ny, best);
    }
  }
}

void considerBoundIntersections(const std::vector<EdgeBound> &bounds, const std::array<double, 2> &g,
                                GradientCandidate &best)
{
  for (std::size_t i = 0; i < bounds.size(); ++i)
  {
    for (std::size_t j = i + 1; j < bounds.size(); ++j)
    {
      const EdgeBound &a = bounds[i];
      const EdgeBound &b = bounds[j];
      const double det = a.nx * b.ny - a.ny * b.nx;
      if (det != 0.0)
      {
        considerGradient(bounds, g, (a.b * b.ny - a.ny * b.b) / det, (a.nx * b.b - a.b * b.nx) / det, best);
      }
    }
  }
}

std::array<double, 2> projectGradientToEdgeBounds(const std::vector<EdgeBound> &bounds, std::array<double, 2> g)
{
  if (edgeBoundsFeasible(bounds, g[0], g[1]))
  {
    return g;
  }
  GradientCandidate best;
  considerGradient(bounds, g, 0.0, 0.0, best);
  considerProjectedBounds(bounds, g, best);
  considerBoundIntersections(bounds, g, best);
  return best.have ? best.point : g;
}

void exactClampSectorTangents(const TinField &tin, std::vector<Sector> &sectors)
{
  for (Sector &s : sectors)
  {
    std::vector<EdgeBound> bounds;
    addEdgeBounds(tin, s, bounds);
    s.grad = projectGradientToEdgeBounds(bounds, s.grad);
  }
}

void scaleCornerSector(int face, int k, double alpha, RangeCtx &ctx, std::set<int> &active)
{
  Sector &s = ctx.sectors[static_cast<std::size_t>(ctx.cornerSector[static_cast<std::size_t>(3 * face + k)])];
  s.grad[0] *= alpha;
  s.grad[1] *= alpha;
  active.insert(face);
  for (const int c : s.corners)
  {
    ctx.cornerGrad[static_cast<std::size_t>(c)] = s.grad;
    active.insert(c / 3);
  }
}

using CornerGradients = std::array<std::array<double, 2>, 3>;

struct FaceExcess
{
  int control = -1;
  bool upper = true;
  double excess = 0.0;
};

FaceExcess worstFaceExcess(const FaceRangeModel &model, const CornerGradients &g, const RangeBand &band)
{
  FaceExcess worst;
  for (int j = 0; j < 30; ++j)
  {
    const double val = faceRangeValue(model, j, g);
    const double excess = val > band.hi + band.tol ? val - band.hi : (val < band.lo - band.tol ? band.lo - val : 0.0);
    if (excess > worst.excess)
    {
      worst = FaceExcess{j, val > band.hi + band.tol, excess};
    }
  }
  return worst;
}

struct ControlDelta
{
  std::array<double, 3> value{};
  double positive = 0.0;
  double negative = 0.0;
};

ControlDelta controlDelta(const FaceRangeModel &model, int control, const CornerGradients &g)
{
  ControlDelta out;
  for (int k = 0; k < 3; ++k)
  {
    const double d = model.coef[static_cast<std::size_t>(control)][static_cast<std::size_t>(2 * k)] *
                         g[static_cast<std::size_t>(k)][0] +
                     model.coef[static_cast<std::size_t>(control)][static_cast<std::size_t>(2 * k + 1)] *
                         g[static_cast<std::size_t>(k)][1];
    out.value[static_cast<std::size_t>(k)] = d;
    (d > 0.0 ? out.positive : out.negative) += d;
  }
  return out;
}

double targetedFactor(bool upper, double base, const RangeBand &band, const ControlDelta &d)
{
  if (upper && d.positive > 0.0)
  {
    return std::clamp((band.hi - base - d.negative) / d.positive, 0.0, 1.0);
  }
  if (!upper && d.negative < 0.0)
  {
    return std::clamp((band.lo - base - d.positive) / d.negative, 0.0, 1.0);
  }
  return 1.0;
}

bool projectFaceTargeted(int face, RangeCtx &ctx, C1Surface &out, std::set<int> &active)
{
  const FaceRangeModel &model = faceModel(ctx, face);
  const CornerGradients g = faceGradients(ctx.cornerGrad, face);
  const RangeBand band = bandOf(ctx.tin, face);
  const FaceExcess worst = worstFaceExcess(model, g, band);
  if (worst.control < 0)
  {
    return false;
  }
  const ControlDelta d = controlDelta(model, worst.control, g);
  const double t = targetedFactor(worst.upper, model.base[static_cast<std::size_t>(worst.control)], band, d);
  bool changed = false;
  for (int k = 0; k < 3; ++k)
  {
    const double delta = d.value[static_cast<std::size_t>(k)];
    if (t < 1.0 && (worst.upper ? delta > 0.0 : delta < 0.0))
    {
      scaleCornerSector(face, k, t, ctx, active);
      changed = true;
    }
  }
  if (!changed)
  {
    return projectFaceOnce(face, ctx, out, active);
  }
  ++out.rangeIterations;
  return true;
}

void runRangeProjects(RangeCtx &ctx, C1Surface &out, std::set<int> &active, bool targeted)
{
  const int maxProjects = std::max(200000, static_cast<int>(ctx.tin.ct.mesh.triangles.size()) * 200);
  while (!active.empty() && out.rangeIterations < maxProjects)
  {
    const int f = *active.begin();
    active.erase(active.begin());
    if (targeted)
    {
      projectFaceTargeted(f, ctx, out, active);
    }
    else
    {
      projectFaceOnce(f, ctx, out, active);
    }
  }
}

void rangeRestrictVariant(const TinField &tin, std::vector<Sector> &sectors, const std::vector<int> &cornerSector,
                          C1Surface &out, int variant)
{
  if (variant == 3)
  {
    clampTangentBounds(tin, sectors, out.cornerGrad);
    projectContourTangents(sectors, out);
  }
  else
  {
    projectContourTangents(sectors, out);
    exactClampSectorTangents(tin, sectors);
  }
  fillCornerGrad(sectors, cornerSector, out.cornerGrad);
  out.initialWorstOvershootM = rangeCensus(tin, out.cornerGrad, out.initialRingingFaces);
  std::set<int> active;
  fillInitialActive(tin, out.cornerGrad, active);
  std::vector<std::unique_ptr<FaceRangeModel>> models(tin.ct.mesh.triangles.size());
  RangeCtx ctx{tin, sectors, cornerSector, out.cornerGrad, models};
  runRangeProjects(ctx, out, active, variant == 1 || variant == 3);
  int dummy = 0;
  out.finalWorstOvershootM = rangeCensus(tin, out.cornerGrad, dummy);
}

void rangeRestrict(const TinField &tin, std::vector<Sector> &sectors, const std::vector<int> &cornerSector,
                   std::vector<std::array<double, 2>> &cornerGrad, C1Surface &out)
{
  clampTangentBounds(tin, sectors, cornerGrad);
  projectContourTangents(sectors, out);
  fillCornerGrad(sectors, cornerSector, cornerGrad);
  out.initialWorstOvershootM = rangeCensus(tin, cornerGrad, out.initialRingingFaces);
  std::set<int> active;
  fillInitialActive(tin, cornerGrad, active);
  const int faces = static_cast<int>(tin.ct.mesh.triangles.size());
  std::vector<std::unique_ptr<FaceRangeModel>> models(static_cast<std::size_t>(faces));
  RangeCtx ctx{tin, sectors, cornerSector, cornerGrad, models};
  const int maxProjects = std::max(200000, faces * 200);
  while (!active.empty() && out.rangeIterations < maxProjects)
  {
    const int f = *active.begin();
    active.erase(active.begin());
    projectFaceOnce(f, ctx, out, active);
  }
  int dummy = 0;
  out.finalWorstOvershootM = rangeCensus(tin, cornerGrad, dummy);
}

void assignCornerSectors(const TinField &tin, const Dcel &dcel, std::vector<int> &cornerVert,
                         std::vector<int> &cornerSector, bool bridgeConstrained)
{
  const std::size_t faces = tin.ct.mesh.triangles.size();
  Dsu dsu(faces * 3);
  unionFreeEdges(tin, dcel, dsu, bridgeConstrained);
  for (std::size_t f = 0; f < faces; ++f)
  {
    const Triangle &t = tin.ct.mesh.triangles[f];
    cornerVert[3 * f] = t.a;
    cornerVert[3 * f + 1] = t.b;
    cornerVert[3 * f + 2] = t.c;
  }
  std::map<int, int> rootToSector;
  for (std::size_t c = 0; c < faces * 3; ++c)
  {
    const int root = dsu.find(static_cast<int>(c));
    auto it = rootToSector.find(root);
    if (it == rootToSector.end())
    {
      const int id = static_cast<int>(rootToSector.size());
      rootToSector.emplace(root, id);
      cornerSector[c] = id;
    }
    else
    {
      cornerSector[c] = it->second;
    }
  }
}

std::vector<Sector> makeSectors(const std::vector<int> &cornerVert, const std::vector<int> &cornerSector, int count)
{
  std::vector<Sector> sectors(static_cast<std::size_t>(count));
  for (std::size_t c = 0; c < cornerSector.size(); ++c)
  {
    Sector &s = sectors[static_cast<std::size_t>(cornerSector[c])];
    s.vertex = cornerVert[c];
    s.corners.push_back(static_cast<int>(c));
  }
  return sectors;
}

int countContourEdges(const TinField &tin)
{
  int n = 0;
  for (const ConstraintSegment &c : tin.ct.constrained)
  {
    if (!c.wall && tin.depth[static_cast<std::size_t>(c.u)] == tin.depth[static_cast<std::size_t>(c.v)])
    {
      ++n;
    }
  }
  return n;
}

} // namespace

std::vector<Sector> buildSectors(const TinField &tin, const Dcel &dcel, std::vector<int> &cornerSector,
                                 bool bridgeConstrained)
{
  const std::size_t faces = tin.ct.mesh.triangles.size();
  std::vector<int> cornerVert(faces * 3);
  assignCornerSectors(tin, dcel, cornerVert, cornerSector, bridgeConstrained);
  const int maxSector = *std::max_element(cornerSector.begin(), cornerSector.end()) + 1;
  std::vector<Sector> sectors = makeSectors(cornerVert, cornerSector, maxSector);
  const std::set<std::pair<int, int>> walls = wallEdges(dcel);
  gatherSectorNormals(tin, walls, cornerSector, sectors);
  solveSectorGradients(tin, sectors);
  addContourDirections(tin, dcel, cornerSector, sectors);
  return sectors;
}

C1Surface buildC1Surface(const TinField &tin, const C1SurfaceOptions &options)
{
  const int variant = options.variant;
  const bool bridgeConstrained = options.bridgeConstrained;
  C1Surface out;
  out.exactHaloDepth = options.exactHaloDepth;
  out.exactOppositeCubic = options.exactOppositeCubic;
  out.microPairFix = options.microPairFix;
  const std::size_t faces = tin.ct.mesh.triangles.size();
  if (faces == 0 || tin.ct.mesh.vertices.empty())
  {
    out.cornerGrad.assign(faces * 3, {0.0, 0.0});
    return out;
  }
  const Dcel dcel = buildDcel(tin.ct);
  std::vector<int> cornerSector(faces * 3);
  std::vector<Sector> sectors = buildSectors(tin, dcel, cornerSector, bridgeConstrained);
  out.cornerGrad.assign(faces * 3, {0.0, 0.0});
  if (variant == 0)
  {
    rangeRestrict(tin, sectors, cornerSector, out.cornerGrad, out);
  }
  else
  {
    rangeRestrictVariant(tin, sectors, cornerSector, out, variant);
  }
  out.contourEdges = countContourEdges(tin);
  return out;
}

C1Surface buildC1Surface(const TinField &tin, int variant, bool exactOppositeCubic, bool microPairFix,
                         bool bridgeConstrained)
{
  return buildC1Surface(tin, C1SurfaceOptions{variant, exactOppositeCubic, microPairFix, bridgeConstrained, 0});
}

double cloughTocherSurfaceAt(const TinField &tin, const C1Surface &surface, int face, Point q)
{
  return cloughTocherPatchAt(tin, surface.cornerGrad, face, q);
}

std::array<double, 2> cloughTocherSurfaceGradAt(const TinField &tin, const C1Surface &surface, int face, Point q)
{
  return cloughTocherPatchGradAt(tin, surface.cornerGrad, face, q);
}

} // namespace leadline
