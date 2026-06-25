#include "validate/section_probe.h"

#include <algorithm>
#include <cmath>

namespace leadline
{

namespace
{

double dist2(double ax, double ay, double bx, double by)
{
  const double dx = ax - bx;
  const double dy = ay - by;
  return dx * dx + dy * dy;
}

double distPointSeg2(double px, double py, const Segment &s)
{
  const double ax = static_cast<double>(s.a.x), ay = static_cast<double>(s.a.y);
  const double vx = static_cast<double>(s.b.x - s.a.x), vy = static_cast<double>(s.b.y - s.a.y);
  const double len2 = vx * vx + vy * vy;
  if (len2 == 0.0)
  {
    return dist2(px, py, ax, ay);
  }
  double t = ((px - ax) * vx + (py - ay) * vy) / len2;
  t = std::max(0.0, std::min(1.0, t));
  return dist2(px, py, ax + t * vx, ay + t * vy);
}

// Nearest source contour to (cx,cy): sets dc (distance) and sLen (that segment's length); false if none.
bool nearestContour(const SparseChart &chart, double cx, double cy, double &dc, double &sLen)
{
  double best2 = 1e300;
  bool have = false;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      const double d2 = distPointSeg2(cx, cy, s);
      if (d2 < best2)
      {
        best2 = d2;
        sLen = std::sqrt(dist2(static_cast<double>(s.a.x), static_cast<double>(s.a.y), static_cast<double>(s.b.x),
                               static_cast<double>(s.b.y)));
        have = true;
      }
    }
  }
  dc = have ? std::sqrt(best2) : 1e300;
  return have;
}

// Distance to nearest source datum: contour vertex or Cartographic sounding (NeatlineSupport excluded, 095).
double nearestDatum(const SparseChart &chart, double cx, double cy)
{
  double best2 = 1e300;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      best2 = std::min(best2, std::min(dist2(cx, cy, static_cast<double>(s.a.x), static_cast<double>(s.a.y)),
                                       dist2(cx, cy, static_cast<double>(s.b.x), static_cast<double>(s.b.y))));
    }
  }
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::NeatlineSupport)
    {
      best2 = std::min(best2, dist2(cx, cy, static_cast<double>(s.pos.x), static_cast<double>(s.pos.y)));
    }
  }
  return std::sqrt(best2);
}

} // namespace

ProbeRegion probeRegion(const SparseChart &chart, Point center)
{
  const double cx = static_cast<double>(center.x);
  const double cy = static_cast<double>(center.y);
  ProbeRegion r;
  const bool haveContour = nearestContour(chart, cx, cy, r.dcGrid, r.sGrid);
  r.dGrid = nearestDatum(chart, cx, cy);
  // Source-isobath step `s` is the chart's density measure (∝ scale) everywhere contours exist, so use
  // it whenever ANY contour is present; the nearest-datum fallback `d` is only for contour-free charts.
  // (An earlier "contour within s of centre" gate suppressed 4*s almost always → collapsed/blew up the
  // window off a single sounding; removed — #103 region notes.)
  r.contourMode = haveContour;
  r.charLen = r.contourMode ? r.sGrid : r.dGrid;
  r.side = 4.0 * r.charLen;
  return r;
}

Grad2 centralGradient(const GridView &v, int i, int j)
{
  const auto at = [&](int a, int b) { return v.z[static_cast<std::size_t>(b * v.n + a)]; };
  const auto ok = [&](int a, int b) { return v.valid[static_cast<std::size_t>(b * v.n + a)] != 0; };
  const int il = std::max(0, i - 1), ir = std::min(v.n - 1, i + 1);
  const int jd = std::max(0, j - 1), ju = std::min(v.n - 1, j + 1);
  if (!ok(il, j) || !ok(ir, j) || !ok(i, jd) || !ok(i, ju) || v.wx[ir] == v.wx[il] || v.wy[ju] == v.wy[jd])
  {
    return {};
  }
  return {true, (at(ir, j) - at(il, j)) / (v.wx[ir] - v.wx[il]), (at(i, ju) - at(i, jd)) / (v.wy[ju] - v.wy[jd])};
}

ProbeTrust probeTrust(int gridValid, int gridTotal, int measuredEdges, int totalEdges, bool geoSectionsFull)
{
  constexpr double kOnMeshWeak = 0.60; // < 60% узлов on-mesh -> окну верить нельзя
  constexpr double kOnMeshFull = 0.95; // >= 95% on-mesh -> покрытие полное
  constexpr double kMeasuredFull = 0.50; // >= 50% рёбер измеримы (не sliver) -> гладкость измерима
  ProbeTrust t{gridValid, gridTotal, measuredEdges, totalEdges, geoSectionsFull, ProbeCoverage::Partial};
  const double onMesh = gridTotal > 0 ? static_cast<double>(gridValid) / gridTotal : 0.0;
  const double measured = totalEdges > 0 ? static_cast<double>(measuredEdges) / totalEdges : 1.0;
  if (onMesh < kOnMeshWeak || (totalEdges > 0 && measuredEdges == 0))
  {
    t.coverage = ProbeCoverage::Weak; // мало накрытия ИЛИ все рёбра sliver -> измерять нечем
  }
  else if (onMesh >= kOnMeshFull && geoSectionsFull && measured >= kMeasuredFull)
  {
    t.coverage = ProbeCoverage::Full;
  }
  return t; // иначе Partial (дефолт)
}

} // namespace leadline
