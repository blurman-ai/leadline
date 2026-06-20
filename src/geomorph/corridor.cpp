#include "geomorph/corridor.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "geomorph/curvature.h"
#include "interpolate/sample.h"

namespace leadline
{

namespace
{

// Угол поперёк коридора в грани = доминанта structure tensor в её самой направленной вершине
// (макс. coherence; ties -> меньший индекс). theta доминирующего собств. вектора = поперёк изолиний.
double crossAngle(const TinField &tin, const AnisoField &af, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  int best = t.a;
  for (const int v : {t.b, t.c})
  {
    if (af.dirs[static_cast<std::size_t>(v)].coherence > af.dirs[static_cast<std::size_t>(best)].coherence)
    {
      best = v;
    }
  }
  return af.dirs[static_cast<std::size_t>(best)].theta;
}

// Глубина поверхности в точке q, смещённой на (dx,dy) grid-единиц; nullopt вне выпуклой оболочки.
std::optional<double> probeDepth(const TinField &tin, const Dcel &dcel, Point q, double dx, double dy)
{
  const Point p{q.x + static_cast<std::int64_t>(std::lround(dx)), q.y + static_cast<std::int64_t>(std::lround(dy))};
  return sampleDepth(tin, dcel, p, 0);
}

} // namespace

Corridor classifyCorridor(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q,
                          CorridorParams params)
{
  const double kc = planCurvatureAt(tin, dcel, af, face, q);
  if (std::fabs(kc) <= params.tau) // нет знаковой морфологии -> склон
  {
    return Corridor::Slope;
  }
  const double step = params.probe * faceMeanEdge(tin, face);
  const double angle = crossAngle(tin, af, face);
  const double dx = step * std::cos(angle);
  const double dy = step * std::sin(angle);
  const double zc = baryDepth(tin, face, q);
  const std::optional<double> zp = probeDepth(tin, dcel, q, dx, dy);
  const std::optional<double> zm = probeDepth(tin, dcel, q, -dx, -dy);
  if (!zp || !zm) // фланг вне оболочки -> пару линий не подтвердить
  {
    return Corridor::Slope;
  }
  if (kc < 0.0 && *zp < zc && *zm < zc) // обе стороны мелеют наружу
  {
    return Corridor::Channel;
  }
  if (kc > 0.0 && *zp > zc && *zm > zc) // обе стороны углубляются наружу
  {
    return Corridor::Ridge;
  }
  return Corridor::Slope; // знаки расходятся -> просто склон
}

} // namespace leadline
