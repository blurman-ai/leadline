#include "geomorph/corridor.h"

#include <algorithm>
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

constexpr double kPi = 3.14159265358979323846;

// Глубина поверхности в точке q, смещённой на (dx,dy) grid-единиц; nullopt вне выпуклой оболочки.
std::optional<double> probeDepth(const TinField &tin, const Dcel &dcel, Point q, double dx, double dy)
{
  const Point p{q.x + static_cast<std::int64_t>(std::lround(dx)), q.y + static_cast<std::int64_t>(std::lround(dy))};
  return sampleDepth(tin, dcel, p, 0);
}

// Решение по уже снятым измерениям (чистая функция — здесь и итерируется правило формы).
Corridor decideCorridor(const CorridorProbe &p, const CorridorParams &params)
{
  if (std::fabs(p.kc) <= params.tau) // нет знаковой морфологии -> склон
  {
    return Corridor::Slope;
  }
  const ClosureStats s = closureStats(p, params.closeFrac);
  if (s.nPairs < params.minPairsJudge || s.nClosedPairs == 0) // мало осей в оболочке / не замыкается -> склон
  {
    return Corridor::Slope; // у границы/в разреженной зоне зонд уходит за оболочку: 1/1 != «замкнуто во все стороны»
  }
  const bool closed = s.nClosedPairs == s.nPairs && s.nClosedPairs >= params.minPairsClosed &&
                      s.aniso >= params.roundness; // замкнуто во все стороны (≥3 из 4 пар, изотропно)
  if (p.kc < 0.0)                                  // вогнуто
  {
    return closed ? Corridor::Pit : Corridor::Channel;
  }
  return closed ? Corridor::Bank : Corridor::Ridge; // выпукло
}

} // namespace

ClosureStats closureStats(const CorridorProbe &p, double closeFrac)
{
  ClosureStats s{0, 0, 0, 0.0, 0.0, 0.0};
  bool first = true;
  for (const double d : p.drop)
  {
    if (!std::isfinite(d))
    {
      continue;
    }
    ++s.nValid;
    s.minDrop = first ? d : std::min(s.minDrop, d);
    s.maxDrop = first ? d : std::max(s.maxDrop, d);
    first = false;
  }
  const double thr = closeFrac * std::max(s.maxDrop, 0.0);
  for (int k = 0; k < kCorridorDirs / 2; ++k)
  {
    const double a = p.drop[static_cast<std::size_t>(k)];
    const double b = p.drop[static_cast<std::size_t>(k + kCorridorDirs / 2)];
    if (std::isfinite(a) && std::isfinite(b))
    {
      ++s.nPairs;
      s.nClosedPairs += (a > thr && b > thr) ? 1 : 0;
    }
  }
  s.aniso = s.maxDrop > 1e-9 ? s.minDrop / s.maxDrop : 0.0;
  return s;
}

CorridorProbe classifyCorridorProbe(const CorridorView &view, int face, Point q, const CorridorParams &params)
{
  const TinField &tin = view.tin;
  CorridorProbe p{};
  p.kc = planCurvatureAt(tin, view.dcel, view.af, face, q);
  p.zc = baryDepth(tin, face, q);
  p.step = params.probe * faceMeanEdge(tin, face);
  const double sgn = p.kc < 0.0 ? 1.0 : -1.0; // вогнуто -> закрытие = мелеет; выпукло -> углубляется
  for (int k = 0; k < kCorridorDirs; ++k)
  {
    const double a = 2.0 * kPi * k / kCorridorDirs;
    const std::optional<double> z = probeDepth(tin, view.dcel, q, p.step * std::cos(a), p.step * std::sin(a));
    p.drop[static_cast<std::size_t>(k)] = z ? sgn * (p.zc - *z) : NAN;
  }
  p.label = decideCorridor(p, params);
  return p;
}

Corridor classifyCorridor(const CorridorView &view, int face, Point q, const CorridorParams &params)
{
  return classifyCorridorProbe(view, face, q, params).label;
}

} // namespace leadline
