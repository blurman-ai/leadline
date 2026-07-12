#include "interpolate/hormann_profile.h"

#include <cmath>
#include <cstddef>

#include "geomorph/contour_correspondence.h"

namespace leadline
{

LevelLines buildLevelLines(const SparseChart &chart)
{
  LevelLines out;
  const ContourGraph g = buildContourGraph(chart);
  out.levels = g.levels;
  out.byLevel.resize(g.levels.size());
  for (const ContourLine &l : g.lines)
  {
    for (std::size_t i = 0; i < g.levels.size(); ++i)
    {
      if (l.level == g.levels[i])
      {
        out.byLevel[i].push_back(l);
      }
    }
  }
  return out;
}

namespace
{

int levelIndex(const LevelLines &ll, double level)
{
  for (std::size_t i = 0; i < ll.levels.size(); ++i)
  {
    if (ll.levels[i] == level)
    {
      return static_cast<int>(i);
    }
  }
  return -1;
}

bool distToRung(const LevelLines &ll, int i, const std::array<double, 2> &p, double &d, std::array<double, 2> &q)
{
  if (i < 0 || i >= static_cast<int>(ll.byLevel.size()) || ll.byLevel[static_cast<std::size_t>(i)].empty())
  {
    return false;
  }
  if (!nearestPointOnLines(ll.byLevel[static_cast<std::size_t>(i)], p, q))
  {
    return false;
  }
  d = std::hypot(q[0] - p[0], q[1] - p[1]);
  return true;
}

// Slope of the surface AT a bounding contour, evaluated at its nearest point q (eq. 5): the level
// gap between the NEXT rungs over the sum of distances to them; one-sided at ladder ends.
double contourSlope(const LevelLines &ll, int idx, const std::array<double, 2> &q)
{
  double dUp = 0.0;
  double dDn = 0.0;
  std::array<double, 2> tmp{};
  const bool haveUp = distToRung(ll, idx - 1, q, dUp, tmp);
  const bool haveDn = distToRung(ll, idx + 1, q, dDn, tmp);
  if (haveUp && haveDn && dUp + dDn > 0.0)
  {
    return (ll.levels[static_cast<std::size_t>(idx + 1)] - ll.levels[static_cast<std::size_t>(idx - 1)]) / (dUp + dDn);
  }
  if (haveDn && dDn > 0.0)
  {
    return (ll.levels[static_cast<std::size_t>(idx + 1)] - ll.levels[static_cast<std::size_t>(idx)]) / dDn;
  }
  if (haveUp && dUp > 0.0)
  {
    return (ll.levels[static_cast<std::size_t>(idx)] - ll.levels[static_cast<std::size_t>(idx - 1)]) / dUp;
  }
  return 0.0;
}

} // namespace

HormannSample hormannAt(const LevelLines &ll, const std::array<double, 2> &p, double l1, double l2)
{
  HormannSample out;
  const int i1 = levelIndex(ll, l1);
  const int i2 = levelIndex(ll, l2);
  double d1 = 0.0;
  double d2 = 0.0;
  std::array<double, 2> q1{};
  std::array<double, 2> q2{};
  if (i1 < 0 || i2 < 0 || !distToRung(ll, i1, p, d1, q1) || !distToRung(ll, i2, p, d2, q2) || d1 + d2 <= 0.0)
  {
    return out;
  }
  out.l1 = l1;
  out.l2 = l2;
  out.d1 = d1;
  out.d2 = d2;
  out.lin = (l2 * d1 + d2 * l1) / (d1 + d2);
  const double t1 = contourSlope(ll, i1, q1) * (d1 + d2) / (l2 - l1);
  const double t2 = contourSlope(ll, i2, q2) * (d1 + d2) / (l2 - l1);
  const double u1 = d1 + t1 * d2;
  const double u2 = d2 + t2 * d1;
  const double den = d1 * u1 + u2 * d2;
  out.c1 = den > 0.0 ? (l2 * d1 * u1 + u2 * d2 * l1) / den : out.lin;
  out.ok = true;
  return out;
}

HormannSample hormannAtDepth(const LevelLines &ll, const std::array<double, 2> &p, double zRef)
{
  for (std::size_t i = 0; i + 1 < ll.levels.size(); ++i)
  {
    if (zRef >= ll.levels[i] && zRef <= ll.levels[i + 1])
    {
      return hormannAt(ll, p, ll.levels[i], ll.levels[i + 1]);
    }
  }
  return HormannSample{};
}

} // namespace leadline
