#include "geomorph/hard_lines.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <utility>

#include "geomorph/ring_topology.h"

namespace leadline
{

namespace
{

bool touchesClosureEndpoint(const Segment &s, Point a, Point b) { return s.a == a || s.b == a || s.a == b || s.b == b; }

} // namespace

bool blocksClosure(const Segment &s, Point a, Point b)
{
  if (!segmentsTouch(a, b, s.a, s.b))
  {
    return false;
  }
  if (!touchesClosureEndpoint(s, a, b))
  {
    return true;
  }
  const Point shared = s.a == a || s.b == a ? a : b;
  const Point farSeg = s.a == shared ? s.b : s.a;
  const Point farClosure = shared == a ? b : a;
  return segmentsTouch(a, b, farSeg, farSeg) || segmentsTouch(s.a, s.b, farClosure, farClosure);
}

HardLines indexHardLines(std::vector<Segment> segs)
{
  HardLines out;
  out.segs = std::move(segs);
  std::vector<std::pair<Point, Point>> ends;
  std::transform(out.segs.begin(), out.segs.end(), std::back_inserter(ends),
                 [](const Segment &s) { return std::make_pair(s.a, s.b); });
  out.index.build(ends);
  return out;
}

bool closureClear(Point a, Point b, const HardLines &hard)
{
  return !hard.index.anyAlong(a, b, [&](std::size_t i) { return blocksClosure(hard.segs[i], a, b); });
}

} // namespace leadline
