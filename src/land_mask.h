#pragma once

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

private:
  const std::vector<LandArea> *land_ = nullptr;
  std::vector<Box> boxes_;
  std::vector<YSlabs> slabs_;
};

// Face mask for underwater isobath extraction: true = face overlaps charted LNDARE land and must
// not carry an L > 0 contour. A face is masked when its centroid, any vertex, or any edge midpoint
// lies on land (conservative: a face straddling the coastline is cut too, so isobaths terminate at
// the land boundary instead of spiking inside a land polygon). size == triangles.size().
[[nodiscard]] std::vector<bool> landFaceMask(const TinField &tin, const SparseChart &chart);

} // namespace leadline
