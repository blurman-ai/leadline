#include "geomorph/contour_slope_line.h"

#include <cstddef>
#include <optional>
#include <vector>

#include "dcel_ops.h"
#include "geomorph/flow_direction.h"

namespace leadline
{

namespace
{

Point midpoint(const Point &a, const Point &b) { return Point{(a.x + b.x) / 2, (a.y + b.y) / 2}; }

double depthAt(const TinField &tin, int vertex) { return tin.depth[static_cast<std::size_t>(vertex)]; }

} // namespace

SlopeLine traceSlopeLine(const TinField &tin, const Dcel &dcel, int startFace, Point startPoint, double stopLevel)
{
  SlopeLine sl;
  sl.pts.push_back(startPoint);
  sl.end = SlopeLineEnd::Barrier; // default: descent stops here unless we cross into stopLevel
  std::vector<bool> seen(tin.ct.mesh.triangles.size(), false);
  int face = startFace;
  while (face >= 0 && !seen[static_cast<std::size_t>(face)]) // revisit or invalid face → stop (Barrier)
  {
    seen[static_cast<std::size_t>(face)] = true;
    const std::optional<int> he = downstreamEdge(tin, dcel, face);
    if (!he) // flat / pit / wall / hull
    {
      return sl;
    }
    const int a = dcel.halfEdges[static_cast<std::size_t>(*he)].origin;
    const int b = halfEdgeDest(dcel, *he);
    sl.pts.push_back(midpoint(dcel.vertices[static_cast<std::size_t>(a)], dcel.vertices[static_cast<std::size_t>(b)]));
    if (0.5 * (depthAt(tin, a) + depthAt(tin, b)) >= stopLevel)
    {
      sl.end = SlopeLineEnd::Arrived; // crossed into the deeper contour's level
      return sl;
    }
    face = neighborFace(dcel, *he); // >= 0: downstreamEdge already rejected wall/hull exits
  }
  return sl;
}

} // namespace leadline
