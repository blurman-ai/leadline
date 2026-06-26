#include "validate/surface_diag.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

#include "geomorph/slope.h"
#include "interpolate/sample.h"

namespace leadline
{

namespace
{

constexpr double kDeg = 57.29577951308232; // 180/pi

double vlen(double x, double y) { return std::sqrt(x * x + y * y); }

// Угол при вершине p между рёбрами на q и r (градусы).
double angleAt(const Point &p, const Point &q, const Point &r)
{
  const double e1x = static_cast<double>(q.x - p.x);
  const double e1y = static_cast<double>(q.y - p.y);
  const double e2x = static_cast<double>(r.x - p.x);
  const double e2y = static_cast<double>(r.y - p.y);
  const double c = (e1x * e2x + e1y * e2y) / (vlen(e1x, e1y) * vlen(e2x, e2y));
  return std::acos(std::max(-1.0, std::min(1.0, c))) * kDeg;
}

double minAngleDeg(const Point &a, const Point &b, const Point &c)
{
  return std::min({angleAt(a, b, c), angleAt(b, c, a), angleAt(c, a, b)});
}

Point edgeMid(const Point &a, const Point &b) { return Point{(a.x + b.x) / 2, (a.y + b.y) / 2}; }

// Скачок geomorph-поверхности gj на ребре: constrained/wall -> ожидаемый (ok), wall -> ещё и
// «высота стенки» (worstWallJump); свободное ребро -> морщина (bad).
void classifyGeomorphFold(const HalfEdge &e, double gj, double foldEps, SurfaceDiag &d)
{
  if (gj <= foldEps)
  {
    return;
  }
  if (e.constrained || e.wall)
  {
    ++d.geomorphOkFolds;
    if (e.wall)
    {
      ++d.wallFaultFolds;
      d.worstWallJump = std::max(d.worstWallJump, gj);
    }
  }
  else
  {
    ++d.geomorphBadFolds;
    d.worstGeomorphBadFold = std::max(d.worstGeomorphBadFold, gj);
  }
}

// Скачок поверхности между двумя гранями внутреннего ребра h в середине ребра: классифицировать
// (geomorph: свободное ребро → bad/морщина, constrained/wall → ok; наив C0 → контроль).
void classifyEdge(const Stage4Mesh &mesh, const WallField &wf, int h, double foldEps, SurfaceDiag &d)
{
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  const HalfEdge &e = mesh.dcel.halfEdges[static_cast<std::size_t>(h)];
  const int dst = halfEdgeDest(mesh.dcel, h);
  const int f2 = mesh.dcel.halfEdges[static_cast<std::size_t>(e.twin)].face;
  const Point mid = edgeMid(v[static_cast<std::size_t>(e.origin)], v[static_cast<std::size_t>(dst)]);
  const double gj = std::fabs(geomorphDepthAt(mesh, wf, e.face, mid) - geomorphDepthAt(mesh, wf, f2, mid));
  const double nj = std::fabs(baryDepth(mesh.tin, e.face, mid) - baryDepth(mesh.tin, f2, mid));
  if (nj > foldEps)
  {
    ++d.naiveBadFolds;
  }
  classifyGeomorphFold(e, gj, foldEps, d);
}

// --- C1-линейка: двугранный угол между поверхностями двух граней на ребре ---

struct Grad
{
  double gx;
  double gy;
};

Point lerpI(const Point &a, const Point &b, double k)
{
  return Point{a.x + static_cast<std::int64_t>(std::llround(k * static_cast<double>(b.x - a.x))),
               a.y + static_cast<std::int64_t>(std::llround(k * static_cast<double>(b.y - a.y)))};
}

int thirdVertex(const Triangle &t, int o, int dst)
{
  if (t.a != o && t.a != dst)
  {
    return t.a;
  }
  if (t.b != o && t.b != dst)
  {
    return t.b;
  }
  return t.c;
}

// Угол между нормалями (-gx,-gy,1) двух мировых градиентов (градусы).
double dihedralDeg(const Grad &a, const Grad &b)
{
  const double dot = a.gx * b.gx + a.gy * b.gy + 1.0;
  const double na = std::sqrt(a.gx * a.gx + a.gy * a.gy + 1.0);
  const double nb = std::sqrt(b.gx * b.gx + b.gy * b.gy + 1.0);
  return std::acos(std::max(-1.0, std::min(1.0, dot / (na * nb)))) * kDeg;
}

// Наив P1: постоянный градиент грани (мировой = grid×scale, как в emitFaceSlope).
Grad faceGradWorld(const Stage4Mesh &mesh, int face)
{
  const FaceSlope fs = faceSlope(mesh.tin, face);
  const double s = mesh.quant.scale();
  return Grad{fs.dzdx * s, fs.dzdy * s};
}

// Мировой градиент плоскости через 3 (позиция, z); nullopt если probe коллинеарен (сливер).
std::optional<Grad> planeGrad(const std::array<Point, 3> &p, const std::array<double, 3> &z, double scale)
{
  const double x1 = static_cast<double>(p[1].x - p[0].x);
  const double y1 = static_cast<double>(p[1].y - p[0].y);
  const double x2 = static_cast<double>(p[2].x - p[0].x);
  const double y2 = static_cast<double>(p[2].y - p[0].y);
  const double det = x1 * y2 - y1 * x2;
  if (det == 0.0)
  {
    return std::nullopt;
  }
  const double d1 = z[1] - z[0];
  const double d2 = z[2] - z[0];
  return Grad{((d1 * y2 - d2 * y1) / det) * scale, ((x1 * d2 - x2 * d1) / det) * scale};
}

std::optional<Grad> geomorphSideGrad(const Stage4Mesh &mesh, const WallField &wf, int face,
                                     const std::array<Point, 3> &p, double scale)
{
  const std::array<double, 3> z = {geomorphDepthAt(mesh, wf, face, p[0]), geomorphDepthAt(mesh, wf, face, p[1]),
                                   geomorphDepthAt(mesh, wf, face, p[2])};
  return planeGrad(p, z, scale);
}

double faceMinAngleDeg(const Stage4Mesh &mesh, int face)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  return minAngleDeg(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                     v[static_cast<std::size_t>(t.c)]);
}

// Probe-треугольник у середины ребра, вдвинутый внутрь грани к третьей вершине c (для side-градиента).
std::array<Point, 3> probePoints(const Point &a, const Point &b, const Point &m, const Point &c)
{
  return {lerpI(a, c, 0.25), lerpI(b, c, 0.25), lerpI(m, c, 0.5)};
}

// Двугранный угол {geomorph, наив} на ребре h: односторонние градиенты у середины (probe-треугольник
// вдвинут внутрь грани к её третьей вершине). nullopt на игле/вырождении.
std::optional<std::pair<double, double>> edgeDihedral(const Stage4Mesh &mesh, const WallField &wf, int h, double scale,
                                                      double minAngle)
{
  const Dcel &dc = mesh.dcel;
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = mesh.tin.ct.mesh.triangles;
  const HalfEdge &e = dc.halfEdges[static_cast<std::size_t>(h)];
  const int f2 = dc.halfEdges[static_cast<std::size_t>(e.twin)].face;
  if (faceMinAngleDeg(mesh, e.face) < minAngle || faceMinAngleDeg(mesh, f2) < minAngle)
  {
    return std::nullopt; // конечная разность на игле недостоверна — не мерим
  }
  const int dst = halfEdgeDest(dc, h);
  const Point a = v[static_cast<std::size_t>(e.origin)];
  const Point b = v[static_cast<std::size_t>(dst)];
  const Point m = edgeMid(a, b);
  const Point c1 = v[static_cast<std::size_t>(thirdVertex(tris[static_cast<std::size_t>(e.face)], e.origin, dst))];
  const Point c2 = v[static_cast<std::size_t>(thirdVertex(tris[static_cast<std::size_t>(f2)], e.origin, dst))];
  const std::optional<Grad> g1 = geomorphSideGrad(mesh, wf, e.face, probePoints(a, b, m, c1), scale);
  const std::optional<Grad> g2 = geomorphSideGrad(mesh, wf, f2, probePoints(a, b, m, c2), scale);
  if (!g1 || !g2)
  {
    return std::nullopt;
  }
  return std::make_pair(dihedralDeg(*g1, *g2), dihedralDeg(faceGradWorld(mesh, e.face), faceGradWorld(mesh, f2)));
}

// Средний/худший двугранный угол geomorph и средний наив-baseline по СВОБОДНЫМ внутренним рёбрам.
void accumulateFreeDihedrals(const Stage4Mesh &mesh, const WallField &wf, double minAngle, SurfaceDiag &d)
{
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  const double scale = mesh.quant.scale();
  double freeSum = 0.0;
  double naiveSum = 0.0;
  int freeN = 0;
  for (int h = 0; h < static_cast<int>(he.size()); ++h)
  {
    const HalfEdge &e = he[static_cast<std::size_t>(h)];
    if (e.twin < 0 || e.origin > halfEdgeDest(mesh.dcel, h) || e.constrained || e.wall)
    {
      continue; // свободное внутреннее ребро, один раз
    }
    const std::optional<std::pair<double, double>> dih = edgeDihedral(mesh, wf, h, scale, minAngle);
    if (dih)
    {
      freeSum += dih->first;
      naiveSum += dih->second;
      d.geomorphFreeDihedralWorstDeg = std::max(d.geomorphFreeDihedralWorstDeg, dih->first);
      ++freeN;
    }
  }
  if (freeN > 0)
  {
    d.geomorphFreeDihedralMeanDeg = freeSum / static_cast<double>(freeN);
    d.naiveFreeDihedralMeanDeg = naiveSum / static_cast<double>(freeN);
  }
}

} // namespace

std::optional<std::pair<double, double>> edgeDihedral(const Stage4Mesh &mesh, const WallField &wf, int h,
                                                      double minAngle)
{
  return edgeDihedral(mesh, wf, h, mesh.quant.scale(), minAngle);
}

int countSlivers(const Stage4Mesh &mesh, double minAngle)
{
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  int n = 0;
  for (const Triangle &t : mesh.tin.ct.mesh.triangles)
  {
    n += minAngleDeg(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                     v[static_cast<std::size_t>(t.c)]) < minAngle
             ? 1
             : 0;
  }
  return n;
}

SurfaceDiag surfaceDiagnostics(const Stage4Mesh &mesh, const WallField &wf, double minAngle, double foldEps)
{
  SurfaceDiag d;
  const std::vector<Triangle> &tris = mesh.tin.ct.mesh.triangles;
  d.faces = static_cast<int>(tris.size());
  d.slivers = countSlivers(mesh, minAngle);
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  for (int h = 0; h < static_cast<int>(he.size()); ++h)
  {
    const HalfEdge &e = he[static_cast<std::size_t>(h)];
    if (e.twin < 0 || e.origin > halfEdgeDest(mesh.dcel, h))
    {
      continue; // внутреннее ребро, один раз (по меньшему origin)
    }
    ++d.interiorEdges;
    // На sliver-грани конечная разность C0 в (целочисленной) середине ребра съезжает с ребра и ловит
    // экстраполяцию CT, а не разрыв (как и в edgeDihedral «на игле недостоверна»). CT C0 по построению —
    // мерим складку только на НЕвырожденных гранях, иначе это артефакт линейки, не морщина (JOURNEY 35).
    const int f2 = he[static_cast<std::size_t>(e.twin)].face;
    if (faceMinAngleDeg(mesh, e.face) >= minAngle && faceMinAngleDeg(mesh, f2) >= minAngle)
    {
      classifyEdge(mesh, wf, h, foldEps, d);
    }
  }
  accumulateFreeDihedrals(mesh, wf, minAngle, d);
  return d;
}

} // namespace leadline
