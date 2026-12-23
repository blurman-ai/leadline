#pragma once

#include <cstdint>
#include <vector>

#include "contour_types.h"
#include "geomorph/segment_index.h"
#include "point.h"

namespace leadline
{

// Exact topology of integer-grid rings (#119). A ring is a vertex list without a duplicated closing
// point. Every answer is a sign of an integer determinant; nothing here rounds or uses a tolerance.

enum class RingSide : std::uint8_t
{
  Outside = 0,
  Boundary = 1,
  Inside = 2,
};

// Twice the signed area in grid units; positive for a counter-clockwise ring.
[[nodiscard]] __int128 ringTwiceArea(const std::vector<Point> &ring);

// Closed segments share at least one point (touching and collinear overlap included).
[[nodiscard]] bool segmentsTouch(Point a, Point b, Point c, Point d);

// No repeated vertex, zero-length edge, overlap or contact between edges other than the shared ring vertex.
[[nodiscard]] bool ringIsSimple(const std::vector<Point> &ring);

// The even-odd area bounded by `boundary` lies directly to the left of its own edge a->b.
[[nodiscard]] bool areaLeftOfEdge(const std::vector<Segment> &boundary, Point a, Point b);

// Closed region of one simple ring with indexed exact queries, so that a coastline of tens of thousands
// of vertices can be tested against the whole chart.
class RingRegion
{
public:
  explicit RingRegion(const std::vector<Point> &ring);

  [[nodiscard]] RingSide side(Point p) const { return sideOfTwice({2 * p.x, 2 * p.y}); }

  // Some point of the closed segment lies strictly inside / strictly outside the ring.
  [[nodiscard]] bool entered(Point a, Point b) const { return reaches(a, b, RingSide::Inside); }
  [[nodiscard]] bool left(Point a, Point b) const { return reaches(a, b, RingSide::Outside); }

  // The region of the simple ring `inner` is a subset of this closed region.
  [[nodiscard]] bool contains(const std::vector<Point> &inner) const;

  // The two boundaries share at least one point.
  [[nodiscard]] bool boundaryTouches(const std::vector<Point> &other) const;

private:
  [[nodiscard]] RingSide sideOfTwice(Point twice) const;
  [[nodiscard]] bool reaches(Point a, Point b, RingSide side) const;

  // Doubled coordinates keep the midpoint of any two grid points on the integer grid.
  std::vector<Point> twice_;
  std::int64_t twiceMaxX_ = 0;
  SegmentIndex index_;
};

// Areas given as loose boundary edges, queried for the centroid of a grid triangle (#119). Coordinates are
// tripled inside, so the centroid is a grid point and the even-odd answer is exact.
class AreaIndex
{
public:
  struct Edge
  {
    Point a;
    Point b;
    int area = 0;
  };

  explicit AreaIndex(const std::vector<Edge> &edges);

  [[nodiscard]] bool empty() const { return edges_.empty(); }

  // The centroid of the triangle lies inside at least one area. It must not lie on an area boundary.
  [[nodiscard]] bool holdsCentroid(Point a, Point b, Point c) const;

private:
  std::vector<Edge> edges_; // tripled coordinates
  std::int64_t maxX_ = 0;
  SegmentIndex index_;
};

} // namespace leadline
