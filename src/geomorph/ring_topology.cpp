#include "geomorph/ring_topology.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <utility>

#include "predicates.h"

namespace leadline
{

namespace
{

bool boxesTouch(Point a, Point b, Point c, Point d)
{
  return std::min(a.x, b.x) <= std::max(c.x, d.x) && std::min(c.x, d.x) <= std::max(a.x, b.x) &&
         std::min(a.y, b.y) <= std::max(c.y, d.y) && std::min(c.y, d.y) <= std::max(a.y, b.y);
}

bool onSegment(Point a, Point b, Point p) { return boxesTouch(a, b, p, p) && orient2d(a, b, p) == 0; }

Point doubled(Point p) { return {2 * p.x, 2 * p.y}; }

// Edges that meet at a ring vertex may share that vertex only.
bool neighbourEdgesSimple(Point a, Point shared, Point c)
{
  return a != shared && c != shared && !onSegment(a, shared, c) && !onSegment(shared, c, a);
}

Point transposed(Point p) { return {p.y, p.x}; }

// Parity of the boundary crossings of a +x ray that starts beside the midpoint of the non-horizontal edge a->b.
bool oddBesideEdge(const std::vector<Segment> &boundary, Point a, Point b, bool left, bool transpose)
{
  const Point twiceMid{a.x + b.x, a.y + b.y};
  bool odd = (b.y > a.y) == left;
  for (const Segment &s : boundary)
  {
    const Point c = doubled(transpose ? transposed(s.a) : s.a);
    const Point d = doubled(transpose ? transposed(s.b) : s.b);
    if ((c.y <= twiceMid.y) != (d.y <= twiceMid.y) && orient2d(c, d, twiceMid) != 0 &&
        (orient2d(c, d, twiceMid) > 0) == (d.y > c.y))
    {
      odd = !odd;
    }
  }
  return odd;
}

} // namespace

__int128 ringTwiceArea(const std::vector<Point> &ring)
{
  __int128 sum = 0;
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    const Point &a = ring[i];
    const Point &b = ring[(i + 1) % ring.size()];
    sum += static_cast<__int128>(a.x) * b.y - static_cast<__int128>(b.x) * a.y;
  }
  return sum;
}

bool segmentsTouch(Point a, Point b, Point c, Point d)
{
  return boxesTouch(a, b, c, d) && (segProperlyCross(a, b, c, d) || onSegment(a, b, c) || onSegment(a, b, d) ||
                                    onSegment(c, d, a) || onSegment(c, d, b));
}

bool ringIsSimple(const std::vector<Point> &ring)
{
  const std::size_t n = ring.size();
  if (n < 3)
  {
    return false;
  }
  for (std::size_t i = 0; i < n; ++i)
  {
    const Point a = ring[i];
    const Point b = ring[(i + 1) % n];
    if (!neighbourEdgesSimple(a, b, ring[(i + 2) % n]))
    {
      return false;
    }
    for (std::size_t j = i + 2; j < n; ++j)
    {
      const bool neighbour = i == 0 && j + 1 == n;
      if (!neighbour && segmentsTouch(a, b, ring[j], ring[(j + 1) % n]))
      {
        return false;
      }
    }
  }
  return true;
}

bool areaLeftOfEdge(const std::vector<Segment> &boundary, Point a, Point b)
{
  // A transposed plane is mirrored, so left and right swap for a horizontal edge.
  return a.y != b.y ? oddBesideEdge(boundary, a, b, true, false)
                    : oddBesideEdge(boundary, transposed(a), transposed(b), false, true);
}

RingRegion::RingRegion(const std::vector<Point> &ring)
{
  for (const Point &p : ring)
  {
    twice_.push_back(doubled(p));
    twiceMaxX_ = twice_.size() == 1 ? twice_.back().x : std::max(twiceMaxX_, twice_.back().x);
  }
  std::vector<std::pair<Point, Point>> edges;
  for (std::size_t i = 0; i < twice_.size(); ++i)
  {
    edges.push_back({twice_[i], twice_[(i + 1) % twice_.size()]});
  }
  index_.build(edges);
}

RingSide RingRegion::sideOfTwice(Point twice) const
{
  bool inside = false;
  const auto visit = [&](std::size_t i)
  {
    const Point a = twice_[i];
    const Point b = twice_[(i + 1) % twice_.size()];
    if (onSegment(a, b, twice))
    {
      return true;
    }
    if ((a.y <= twice.y) != (b.y <= twice.y) && (orient2d(a, b, twice) > 0) == (b.y > a.y))
    {
      inside = !inside;
    }
    return false;
  };
  if (index_.anyAlong(twice, {std::max(twice.x, twiceMaxX_), twice.y}, visit))
  {
    return RingSide::Boundary;
  }
  return inside ? RingSide::Inside : RingSide::Outside;
}

// Without a proper crossing, the contacts that split the segment into pieces of constant side are ring
// vertices on the segment, so the midpoint of every piece stays exact in doubled coordinates.
bool RingRegion::reaches(Point a, Point b, RingSide side) const
{
  const Point ta = doubled(a);
  const Point tb = doubled(b);
  std::vector<Point> cuts{ta, tb};
  const auto visit = [&](std::size_t i)
  {
    const Point c = twice_[i];
    if (onSegment(ta, tb, c))
    {
      cuts.push_back(c);
    }
    return segProperlyCross(ta, tb, c, twice_[(i + 1) % twice_.size()]);
  };
  if (index_.anyAlong(ta, tb, visit))
  {
    return true;
  }
  std::sort(cuts.begin(), cuts.end(), [](Point p, Point q) { return p.x != q.x ? p.x < q.x : p.y < q.y; });
  for (std::size_t i = 0; i + 1 < cuts.size(); ++i)
  {
    if (sideOfTwice({(cuts[i].x + cuts[i + 1].x) / 2, (cuts[i].y + cuts[i + 1].y) / 2}) == side)
    {
      return true;
    }
  }
  return false;
}

bool RingRegion::contains(const std::vector<Point> &inner) const
{
  for (std::size_t i = 0; i < inner.size(); ++i)
  {
    if (left(inner[i], inner[(i + 1) % inner.size()]))
    {
      return false;
    }
  }
  return !inner.empty();
}

bool RingRegion::boundaryTouches(const std::vector<Point> &other) const
{
  for (std::size_t i = 0; i < other.size(); ++i)
  {
    const Point a = doubled(other[i]);
    const Point b = doubled(other[(i + 1) % other.size()]);
    if (index_.anyAlong(a, b,
                        [&](std::size_t k) { return segmentsTouch(a, b, twice_[k], twice_[(k + 1) % twice_.size()]); }))
    {
      return true;
    }
  }
  return false;
}

AreaIndex::AreaIndex(const std::vector<Edge> &edges)
{
  std::vector<std::pair<Point, Point>> segs;
  for (const Edge &e : edges)
  {
    edges_.push_back({{3 * e.a.x, 3 * e.a.y}, {3 * e.b.x, 3 * e.b.y}, e.area});
    const std::int64_t right = std::max(edges_.back().a.x, edges_.back().b.x);
    maxX_ = segs.empty() ? right : std::max(maxX_, right);
    segs.push_back({edges_.back().a, edges_.back().b});
  }
  index_.build(segs);
}

bool AreaIndex::holdsCentroid(Point a, Point b, Point c) const
{
  const Point centroid{a.x + b.x + c.x, a.y + b.y + c.y};
  std::map<int, bool> odd;
  const auto visit = [&](std::size_t i)
  {
    const Edge &e = edges_[i];
    if ((e.a.y <= centroid.y) != (e.b.y <= centroid.y) && (orient2d(e.a, e.b, centroid) > 0) == (e.b.y > e.a.y))
    {
      odd[e.area] = !odd[e.area];
    }
    return false;
  };
  static_cast<void>(index_.anyAlong(centroid, {std::max(centroid.x, maxX_), centroid.y}, visit));
  return std::any_of(odd.begin(), odd.end(), [](const auto &entry) { return entry.second; });
}

} // namespace leadline
