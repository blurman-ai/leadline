#include "geomorph/quay_depths.h"

#include <algorithm>
#include <cmath>

#include "dcel_ops.h"
#include "predicates.h"

namespace leadline
{
namespace
{

auto key(Point p) { return std::pair{p.x, p.y}; }

bool within(Point a, Point b, Point p)
{
  return std::min(a.x, b.x) <= p.x && p.x <= std::max(a.x, b.x) && std::min(a.y, b.y) <= p.y &&
         p.y <= std::max(a.y, b.y);
}

bool covers(const Segment &s, Point a, Point b)
{
  return within(s.a, s.b, a) && within(s.a, s.b, b) && orient2d(s.a, s.b, a) == 0 && orient2d(s.a, s.b, b) == 0;
}

void offer(std::optional<double> &out, double depth)
{
  if (!out || depth < *out)
    out = depth;
}

} // namespace
} // namespace leadline
