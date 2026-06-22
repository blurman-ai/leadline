#include "geomorph/flow_direction.h"

#include <cmath>
#include <cstddef>

#include "geomorph/slope.h"
#include "predicates.h"

namespace leadline
{

FaceFlow faceFlowDirection(const TinField &tin, int face)
{
  const FaceSlope fs = faceSlope(tin, face);
  const double rise = std::hypot(fs.dzdx, fs.dzdy);
  FaceFlow ff;
  ff.face = face;
  ff.slope = rise;
  if (fs.aspect < 0.0 || rise == 0.0) // faceSlope: aspect<0 ⇒ плоская грань (направления нет)
  {
    ff.isFlat = true;
    return ff;
  }
  ff.dirX = fs.dzdx / rise; // антиградиент глубины = downslope (вода течёт в сторону большей глубины)
  ff.dirY = fs.dzdy / rise;
  return ff;
}

std::vector<FaceFlow> faceFlowDirections(const TinField &tin)
{
  const int nf = static_cast<int>(tin.ct.mesh.triangles.size());
  std::vector<FaceFlow> out;
  out.reserve(static_cast<std::size_t>(nf));
  for (int f = 0; f < nf; ++f)
  {
    out.push_back(faceFlowDirection(tin, f));
  }
  return out;
}

namespace
{

// Внешняя нормаль ребра a→b грани (c — третья вершина, внутри): правая (dy,−dx), если c СЛЕВА (orient2d>0),
// иначе левая. Сторона (знак) — ТОЧНЫЙ orient2d на целых вершинах, не float/epsilon.
void outwardNormal(const Point &a, const Point &b, const Point &c, double &nx, double &ny)
{
  nx = static_cast<double>(b.y - a.y);
  ny = -static_cast<double>(b.x - a.x);
  if (orient2d(a, b, c) > 0) // c слева от a→b ⇒ внешняя = правая нормаль
  {
    return;
  }
  nx = -nx; // c справа ⇒ внешняя = левая нормаль
  ny = -ny;
}

// Полуребро грани с наибольшим положительным dot(внешняя нормаль, dir): то, наружу которого «смотрит» сток.
// −1, если ни одно ребро не имеет положительного dot (pit — антиградиент сходится внутрь).
int bestExitEdge(const Dcel &dcel, int face, double dirX, double dirY)
{
  const std::vector<Point> &v = dcel.vertices;
  int best = -1;
  double bestDot = 0.0;
  for (int k = 0; k < 3; ++k)
  {
    const int he = 3 * face + k;
    const Point &a = v[static_cast<std::size_t>(dcel.halfEdges[static_cast<std::size_t>(he)].origin)];
    const Point &b = v[static_cast<std::size_t>(halfEdgeDest(dcel, he))];
    const Point &c = v[static_cast<std::size_t>(halfEdgeDest(dcel, dcel.halfEdges[static_cast<std::size_t>(he)].next))];
    double nx = 0.0;
    double ny = 0.0;
    outwardNormal(a, b, c, nx, ny);
    const double dot = nx * dirX + ny * dirY;
    if (dot > bestDot)
    {
      bestDot = dot;
      best = he;
    }
  }
  return best;
}

} // namespace

std::optional<int> downstreamEdge(const TinField &tin, const Dcel &dcel, int face)
{
  const FaceFlow ff = faceFlowDirection(tin, face);
  if (ff.isFlat)
  {
    return std::nullopt;
  }
  const int best = bestExitEdge(dcel, face, ff.dirX, ff.dirY);
  if (best < 0)
  {
    return std::nullopt; // pit: антиградиент не выходит наружу ни через одно ребро
  }
  if (neighborFace(dcel, best) < 0)
  {
    return std::nullopt; // стена (break-edge) или граница оболочки = барьер для стока
  }
  return best;
}

} // namespace leadline
