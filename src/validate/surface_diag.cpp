#include "validate/surface_diag.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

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
  if (gj > foldEps)
  {
    if (e.constrained || e.wall)
    {
      ++d.geomorphOkFolds;
    }
    else
    {
      ++d.geomorphBadFolds;
      d.worstGeomorphBadFold = std::max(d.worstGeomorphBadFold, gj);
    }
  }
}

} // namespace

SurfaceDiag surfaceDiagnostics(const Stage4Mesh &mesh, const WallField &wf, double minAngle, double foldEps)
{
  SurfaceDiag d;
  const std::vector<Triangle> &tris = mesh.tin.ct.mesh.triangles;
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  d.faces = static_cast<int>(tris.size());
  for (const Triangle &t : tris)
  {
    if (minAngleDeg(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                    v[static_cast<std::size_t>(t.c)]) < minAngle)
    {
      ++d.slivers;
    }
  }
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  for (int h = 0; h < static_cast<int>(he.size()); ++h)
  {
    const HalfEdge &e = he[static_cast<std::size_t>(h)];
    if (e.twin < 0 || e.origin > halfEdgeDest(mesh.dcel, h))
    {
      continue; // внутреннее ребро, один раз (по меньшему origin)
    }
    ++d.interiorEdges;
    classifyEdge(mesh, wf, h, foldEps, d);
  }
  return d;
}

} // namespace leadline
