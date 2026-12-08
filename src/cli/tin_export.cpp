#include "cli/tin_export.h"

#include <fstream>

namespace leadline::cli
{

// Text TIN: vertices with depth + triangles + constrained-edges (wall=0/1). Depth and flags are for
// gate render; geometry is integers (exact), depth is render-only.
void writeTin(const std::string &path, const leadline::Triangulation &tin, const std::vector<double> &depth,
              const std::vector<leadline::ConstraintSegment> &constrained, const leadline::SparseChart &chart)
{
  std::ofstream out(path);
  out << "TIN " << chart.scaleX << ' ' << chart.originX << ' ' << chart.originY << '\n';
  out << "V " << tin.vertices.size() << '\n';
  for (std::size_t i = 0; i < tin.vertices.size(); ++i)
  {
    out << tin.vertices[i].x << ' ' << tin.vertices[i].y << ' ' << depth[i] << '\n';
  }
  out << "T " << tin.triangles.size() << '\n';
  for (const leadline::Triangle &t : tin.triangles)
  {
    out << t.a << ' ' << t.b << ' ' << t.c << '\n';
  }
  out << "E " << constrained.size() << '\n';
  for (const leadline::ConstraintSegment &c : constrained)
  {
    out << c.u << ' ' << c.v << ' ' << (c.wall ? 1 : 0) << '\n';
  }
}

} // namespace leadline::cli
