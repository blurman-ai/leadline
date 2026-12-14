#include "geomorph/contour_correspondence.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <utility>

#include "dcel_ops.h"

namespace leadline
{

namespace
{

using Vec2d = std::array<double, 2>;

Vec2d toD(const Point &p) { return {static_cast<double>(p.x), static_cast<double>(p.y)}; }
double d2(const Vec2d &a, const Vec2d &b) { return (a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]); }

// Nearest point of segment a-b to p (projection clamped to the segment) and its squared distance.
void nearestOnSeg(const Vec2d &p, const Vec2d &a, const Vec2d &b, Vec2d &q, double &best)
{
  const double ex = b[0] - a[0], ey = b[1] - a[1];
  const double len2 = ex * ex + ey * ey;
  double t = len2 > 0.0 ? ((p[0] - a[0]) * ex + (p[1] - a[1]) * ey) / len2 : 0.0;
  t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
  const Vec2d c{a[0] + t * ex, a[1] + t * ey};
  const double dd = d2(p, c);
  if (dd < best)
  {
    best = dd;
    q = c;
  }
}

bool nearestOverLines(const Vec2d &p, const std::vector<ContourLine> &lines, Vec2d &out)
{
  double best = std::numeric_limits<double>::max();
  for (const ContourLine &l : lines)
  {
    for (std::size_t i = 0; i + 1 < l.pts.size(); ++i)
    {
      nearestOnSeg(p, toD(l.pts[i]), toD(l.pts[i + 1]), out, best);
    }
    if (l.closed && l.pts.size() >= 3)
    {
      nearestOnSeg(p, toD(l.pts.back()), toD(l.pts.front()), out, best);
    }
  }
  return best < std::numeric_limits<double>::max();
}

// Nearest ray hit found so far: parametric distance t along the ray and the world point.
struct RayHit
{
  double t = std::numeric_limits<double>::max();
  Vec2d p{};
};

// First hit of ray o + t*dir (t > eps) with segment a-b; keeps the nearest across calls in `best`.
void raySegHit(const Vec2d &o, const Vec2d &dir, const Vec2d &a, const Vec2d &b, RayHit &best)
{
  const double ex = b[0] - a[0], ey = b[1] - a[1];
  const double det = ex * dir[1] - ey * dir[0];
  if (std::fabs(det) < 1e-12)
  {
    return; // parallel
  }
  const double rx = a[0] - o[0], ry = a[1] - o[1];
  const double t = (rx * (-ey) + ex * ry) / det;
  const double u = (dir[0] * ry - dir[1] * rx) / det;
  if (t > 1e-9 && u >= 0.0 && u <= 1.0 && t < best.t)
  {
    best.t = t;
    best.p = Vec2d{o[0] + t * dir[0], o[1] + t * dir[1]};
  }
}

// Unit normal to a line at vertex i (perpendicular to the local tangent from its neighbours).
Vec2d normalAt(const ContourLine &l, std::size_t i)
{
  const std::size_t n = l.pts.size();
  const Vec2d prev = toD(l.pts[i == 0 ? (l.closed ? n - 1 : 0) : i - 1]);
  const Vec2d next = toD(l.pts[i + 1 >= n ? (l.closed ? 0 : n - 1) : i + 1]);
  const double tx = next[0] - prev[0], ty = next[1] - prev[1];
  const double len = std::sqrt(tx * tx + ty * ty);
  return len > 0.0 ? Vec2d{-ty / len, tx / len} : Vec2d{0.0, 0.0};
}

void shootRay(const Vec2d &p, const Vec2d &dir, const std::vector<ContourLine> &target, RayHit &best)
{
  for (const ContourLine &l : target)
  {
    for (std::size_t i = 0; i + 1 < l.pts.size(); ++i)
    {
      raySegHit(p, dir, toD(l.pts[i]), toD(l.pts[i + 1]), best);
    }
    if (l.closed && l.pts.size() >= 3)
    {
      raySegHit(p, dir, toD(l.pts.back()), toD(l.pts.front()), best);
    }
  }
}

// Normal-ray correspondence. Chart polylines have no reliable winding, so the normal is oriented
// toward the nearest deep-rung point; shooting both sides is not a correspondence but an unbounded
// intersection search and visibly jumps across the strip. A hit farther than four times that local
// strip width is a miss, not a plausible morphological neighbour.
bool rayNearestHit(const Vec2d &p, const Vec2d &nrm, const std::vector<ContourLine> &target, Vec2d &out)
{
  Vec2d nearest{};
  if (!nearestOverLines(p, target, nearest))
  {
    return false;
  }
  const double side = nrm[0] * (nearest[0] - p[0]) + nrm[1] * (nearest[1] - p[1]);
  RayHit best;
  if (std::fabs(side) < 1e-12)
  {
    shootRay(p, Vec2d{nrm[0], nrm[1]}, target, best);
    shootRay(p, Vec2d{-nrm[0], -nrm[1]}, target, best);
  }
  else
  {
    const double sign = side > 0.0 ? 1.0 : -1.0;
    shootRay(p, Vec2d{nrm[0] * sign, nrm[1] * sign}, target, best);
  }
  out = best.p;
  const double nearD = std::sqrt(d2(p, nearest));
  return best.t < std::numeric_limits<double>::max() && best.t <= 4.0 * nearD;
}

std::vector<Vec2d> allVerts(const std::vector<ContourLine> &lines)
{
  std::vector<Vec2d> v;
  for (const ContourLine &l : lines)
  {
    for (const Point &p : l.pts)
    {
      v.push_back(toD(p));
    }
  }
  return v;
}

int nearestVert(const Vec2d &p, const std::vector<Vec2d> &verts)
{
  int best = -1;
  double bd = std::numeric_limits<double>::max();
  for (std::size_t j = 0; j < verts.size(); ++j)
  {
    const double dd = d2(p, verts[j]);
    if (dd < bd)
    {
      bd = dd;
      best = static_cast<int>(j);
    }
  }
  return best;
}

// Mutual nearest neighbours: vertex pairs that are each other's nearest — symmetric stable anchors.
std::vector<Corr> mutualPairs(const std::vector<ContourLine> &source, const std::vector<ContourLine> &target)
{
  std::vector<Corr> out;
  const std::vector<Vec2d> sv = allVerts(source), tv = allVerts(target);
  if (sv.empty() || tv.empty())
  {
    return out;
  }
  const double sl = source.front().level, tl = target.front().level;
  std::vector<int> sToT(sv.size());
  for (std::size_t i = 0; i < sv.size(); ++i)
  {
    sToT[i] = nearestVert(sv[i], tv);
  }
  for (std::size_t i = 0; i < sv.size(); ++i)
  {
    if (nearestVert(tv[static_cast<std::size_t>(sToT[i])], sv) == static_cast<int>(i))
    {
      out.push_back(Corr{sv[i], tv[static_cast<std::size_t>(sToT[i])], sl, tl, true});
    }
  }
  return out;
}

} // namespace

std::vector<Corr> correspondByLines(const std::vector<ContourLine> &source, const std::vector<ContourLine> &target,
                                    CorrMethod method)
{
  if (method == CorrMethod::Mutual)
  {
    return mutualPairs(source, target);
  }
  const double tl = target.empty() ? 0.0 : target.front().level;
  std::vector<Corr> out;
  for (const ContourLine &s : source)
  {
    for (std::size_t i = 0; i < s.pts.size(); ++i)
    {
      Corr c{toD(s.pts[i]), {0.0, 0.0}, s.level, tl, false};
      if (method == CorrMethod::Nearest)
      {
        c.valid = nearestOverLines(c.from, target, c.to);
      }
      else
      {
        c.valid = rayNearestHit(c.from, normalAt(s, i), target, c.to);
      }
      out.push_back(c);
    }
  }
  return out;
}

std::vector<Corr> correspond(const ContourGraph &g, double sourceLevel, double targetLevel, CorrMethod method)
{
  const std::vector<double> nb = neighborLevels(g, sourceLevel);
  bool adjacent = false;
  for (double v : nb)
  {
    adjacent = adjacent || v == targetLevel;
  }
  if (!adjacent)
  {
    return {};
  }
  std::vector<ContourLine> source, target;
  for (const ContourLine &l : g.lines)
  {
    if (l.level == sourceLevel)
    {
      source.push_back(l);
    }
    else if (l.level == targetLevel)
    {
      target.push_back(l);
    }
  }
  return correspondByLines(source, target, method);
}

bool nearestPointOnLines(const std::vector<ContourLine> &lines, const std::array<double, 2> &p,
                         std::array<double, 2> &out)
{
  return nearestOverLines(p, lines, out);
}

std::vector<double> hLocalFromCorrespondence(const SparseChart &chart, const Dcel &dcel)
{
  const ContourGraph g = buildContourGraph(chart);
  const std::map<std::pair<std::int64_t, std::int64_t>, int> vidx = vertexIndex(dcel);
  std::vector<double> h(dcel.vertices.size(), 0.0);
  for (const double level : g.levels)
  {
    for (const double nb : neighborLevels(g, level))
    {
      for (const Corr &c : correspond(g, level, nb, CorrMethod::Nearest))
      {
        if (!c.valid)
        {
          continue;
        }
        const auto it = vidx.find({std::llround(c.from[0]), std::llround(c.from[1])});
        if (it == vidx.end())
        {
          continue; // contour vertex not a mesh node (e.g. generalized away) — no bandwidth pin
        }
        const double s = std::hypot(c.to[0] - c.from[0], c.to[1] - c.from[1]);
        double &hv = h[static_cast<std::size_t>(it->second)];
        hv = (hv <= 0.0 || s < hv) ? s : hv; // min over adjacent contours = the narrowest strip
      }
    }
  }
  return h;
}

} // namespace leadline
