#include "land_mask.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>

namespace leadline
{

namespace
{

struct Bbox
{
  double minx = std::numeric_limits<double>::max();
  double miny = std::numeric_limits<double>::max();
  double maxx = std::numeric_limits<double>::lowest();
  double maxy = std::numeric_limits<double>::lowest();
};

Bbox areaBbox(const LandArea &area)
{
  Bbox b;
  for (const Segment &s : area.boundary)
  {
    b.minx = std::min(b.minx, static_cast<double>(std::min(s.a.x, s.b.x)));
    b.miny = std::min(b.miny, static_cast<double>(std::min(s.a.y, s.b.y)));
    b.maxx = std::max(b.maxx, static_cast<double>(std::max(s.a.x, s.b.x)));
    b.maxy = std::max(b.maxy, static_cast<double>(std::max(s.a.y, s.b.y)));
  }
  return b;
}

// Point inside a bbox (inclusive, tiny pad for points exactly on a ring edge).
bool inBbox(const Bbox &b, double x, double y)
{
  constexpr double kPad = 1e-6;
  return x >= b.minx - kPad && x <= b.maxx + kPad && y >= b.miny - kPad && y <= b.maxy + kPad;
}

// Even-odd ray-cast for one LandArea (exterior + hole segments in one list).
bool insideArea(const LandArea &area, double qx, double qy)
{
  bool inside = false;
  for (const Segment &s : area.boundary)
  {
    const double ay = static_cast<double>(s.a.y);
    const double by = static_cast<double>(s.b.y);
    if ((ay > qy) == (by > qy))
    {
      continue;
    }
    const double ax = static_cast<double>(s.a.x);
    const double bx = static_cast<double>(s.b.x);
    const double xCross = ax + (qy - ay) / (by - ay) * (bx - ax);
    if (xCross > qx)
    {
      inside = !inside;
    }
  }
  return inside;
}

class LandIndex
{
public:
  explicit LandIndex(const std::vector<LandArea> &land) : land_(land)
  {
    boxes_.reserve(land.size());
    for (const LandArea &a : land)
    {
      boxes_.push_back(areaBbox(a));
    }
  }

  [[nodiscard]] bool contains(double x, double y) const
  {
    for (std::size_t i = 0; i < land_.size(); ++i)
    {
      if (inBbox(boxes_[i], x, y) && insideArea(land_[i], x, y))
      {
        return true;
      }
    }
    return false;
  }

private:
  const std::vector<LandArea> &land_;
  std::vector<Bbox> boxes_;
};

bool faceOnLand(const LandIndex &index, const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const Point a = v[static_cast<std::size_t>(t.a)];
  const Point b = v[static_cast<std::size_t>(t.b)];
  const Point c = v[static_cast<std::size_t>(t.c)];
  const std::array<Point, 3> pts = {a, b, c};
  for (const Point &p : pts)
  {
    if (index.contains(static_cast<double>(p.x), static_cast<double>(p.y)))
    {
      return true;
    }
  }
  const std::array<std::array<double, 2>, 4> mids = {{{0.5 * (a.x + b.x), 0.5 * (a.y + b.y)},
                                                      {0.5 * (b.x + c.x), 0.5 * (b.y + c.y)},
                                                      {0.5 * (c.x + a.x), 0.5 * (c.y + a.y)},
                                                      {(a.x + b.x + c.x) / 3.0, (a.y + b.y + c.y) / 3.0}}};
  for (const std::array<double, 2> &m : mids)
  {
    if (index.contains(m[0], m[1]))
    {
      return true;
    }
  }
  return false;
}

} // namespace

bool pointInLand(const std::vector<LandArea> &land, Point q)
{
  return pointInLand(land, static_cast<double>(q.x), static_cast<double>(q.y));
}

bool pointInLand(const std::vector<LandArea> &land, double x, double y)
{
  for (const LandArea &a : land)
  {
    if (insideArea(a, x, y))
    {
      return true;
    }
  }
  return false;
}

std::vector<bool> landFaceMask(const TinField &tin, const SparseChart &chart)
{
  std::vector<bool> mask(tin.ct.mesh.triangles.size(), false);
  if (chart.land.empty())
  {
    return mask;
  }
  const LandIndex index(chart.land);
  for (int f = 0; f < static_cast<int>(mask.size()); ++f)
  {
    mask[static_cast<std::size_t>(f)] = faceOnLand(index, tin, f);
  }
  return mask;
}

} // namespace leadline
