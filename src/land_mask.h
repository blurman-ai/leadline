#pragma once

#include <array>
#include <limits>
#include <vector>

#include "chart.h"
#include "tin_field.h"

namespace leadline
{

// Even-odd ray-cast over the boundary segments of one LandArea; inside ANY area → land.
// The segment list may hold an exterior ring plus interior holes: even-odd excludes the holes.
[[nodiscard]] bool pointInLand(const std::vector<LandArea> &land, Point q);
[[nodiscard]] bool pointInLand(const std::vector<LandArea> &land, double x, double y);

// Many point-in-land queries over one chart: the answer of pointInLand(), with a bounding box per
// area, so an area whose box excludes the point is skipped without its ray-cast. Build once, query
// freely. Keeps a reference to `land`, which must outlive it.
class LandQuery
{
public:
  struct Box
  {
    double minx = std::numeric_limits<double>::max();
    double miny = std::numeric_limits<double>::max();
    double maxx = std::numeric_limits<double>::lowest();
    double maxy = std::numeric_limits<double>::lowest();
  };

  struct YSlabs
  {
    double miny = 0.0;
    double slabH = 1.0;
    std::vector<std::vector<Segment>> slabs;
  };

  explicit LandQuery(const std::vector<LandArea> &land);
  [[nodiscard]] bool contains(double x, double y) const;
  [[nodiscard]] bool contains(Point q) const;
  // The centroid of a triangle, exact; it must not lie on the boundary itself.
  [[nodiscard]] bool containsCentroid(const std::array<Point, 3> &t) const;

  // A grid point inside an area or on its boundary, exact.
  [[nodiscard]] bool covers(Point q) const;

private:
  // The part of the boundary a ray along `y` can meet.
  [[nodiscard]] const std::vector<Segment> &boundaryAt(std::size_t area, double y) const;

  const std::vector<LandArea> *land_ = nullptr;
  std::vector<Box> boxes_;
  std::vector<YSlabs> slabs_;
};

// true = some of the face's interior is charted LNDARE land, so no L > 0 isobath may cross it. A face that only
// shares a corner or an edge with the shore is water (#261). Exact. size == triangles.size().
[[nodiscard]] std::vector<bool> landFaceMask(const TinField &tin, const SparseChart &chart);

// true = no L > 0 isobath may be drawn on the face: land, a corner on a quay, or beyond the end of the data.
// The corner of a quay holds the height of its top, so the slope from there to the first sounding is nobody's bottom.
// Depth and land areas together cover all data of an ENC (S-57 App. B.1, group 1). That is taken from a chart only if
// each of its soundings lies in such an area, and only from the rim inwards: a gap amid the data is water.
[[nodiscard]] std::vector<bool> isobathFaceMask(const TinField &tin, const SparseChart &chart);

// By vertex: on a quay, where the triangulation holds the height of its top and not a depth.
[[nodiscard]] std::vector<bool> quayVertices(const TinField &tin, const SparseChart &chart);

// True if a split quay has a corner with no depth evidence.
[[nodiscard]] bool unknownQuaySide(const TinField &tin, const QuayPanel &panel);
[[nodiscard]] bool unknownQuayFace(const TinField &tin, int face);

// Land and unknown quay faces are outside the depth model. Unsplit comparison TINs keep the legacy quay mask.
[[nodiscard]] std::vector<bool> unsolvedFaceMask(const TinField &tin, const SparseChart &chart);

// true = the face is land or touches it, if only at one corner. Only for a ship, which keeps off the shore
// (routing/passability). A surface built without these faces has no water between the shore and the first sounding.
[[nodiscard]] std::vector<bool> shoreFaceMask(const TinField &tin, const SparseChart &chart);

} // namespace leadline
