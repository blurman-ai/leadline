#include "cli/demo_tin_json.h"

#include <algorithm>
#include <set>
#include <utility>

namespace leadline::cli
{

std::array<double, 6> bboxOf(const std::vector<leadline::Point> &v, const std::vector<double> &depth,
                             const leadline::Quantizer &q)
{
  std::array<double, 6> b = {1e300, -1e300, 1e300, -1e300, 1e300, -1e300};
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    const double x = q.toWorldX(v[i].x);
    const double y = q.toWorldY(v[i].y);
    b[0] = std::min(b[0], x);
    b[1] = std::max(b[1], x);
    b[2] = std::min(b[2], y);
    b[3] = std::max(b[3], y);
    b[4] = std::min(b[4], depth[i]);
    b[5] = std::max(b[5], depth[i]);
  }
  return b;
}

// TIN as {nodes:[[x,y,z]], edges:[[i,j]]} (edges deduplicated). Pure serialization for viewer.
void emitTinJson(std::ofstream &o, const char *key, const leadline::ConstrainedTriangulation &ct,
                 const std::vector<double> &depth, const leadline::Quantizer &q)
{
  o << '"' << key << "\":{\"nodes\":[";
  const std::vector<leadline::Point> &v = ct.mesh.vertices;
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    o << (i ? "," : "") << '[' << q.toWorldX(v[i].x) << ',' << q.toWorldY(v[i].y) << ',' << depth[i] << ']';
  }
  o << "],\"edges\":[";
  std::set<std::pair<int, int>> seen;
  bool first = true;
  for (const leadline::Triangle &t : ct.mesh.triangles)
  {
    const std::array<std::array<int, 2>, 3> es = {{{t.a, t.b}, {t.b, t.c}, {t.c, t.a}}};
    for (const std::array<int, 2> &e : es)
    {
      const std::pair<int, int> k{std::min(e[0], e[1]), std::max(e[0], e[1])};
      if (seen.insert(k).second)
      {
        o << (first ? "" : ",") << '[' << k.first << ',' << k.second << ']';
        first = false;
      }
    }
  }
  o << "]}";
}

} // namespace leadline::cli
