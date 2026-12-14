#include <cstdio>
#include <vector>

#include "cdt.h"
#include "chart_reader.h"
#include "cli/tin_export.h"
#include "point.h"

namespace leadline::cli
{

int cmdTriangulate(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "triangulate: usage: triangulate <chart> <out.tin>\n");
    return 2;
  }
  const leadline::SparseChart chart = leadline::readChart(argv[2]);
  std::vector<leadline::Point> nodes;
  std::vector<double> depth;
  for (const leadline::Sounding &s : chart.soundings)
  {
    nodes.push_back(s.pos);
    depth.push_back(s.depth);
  }
  const leadline::Triangulation tin = leadline::delaunay(nodes);
  writeTin(argv[3], tin, depth, {}, chart);
  std::printf("triangulate: %zu nodes -> %zu triangles, wrote %s\n", tin.vertices.size(), tin.triangles.size(),
              argv[3]);
  return 0;
}

} // namespace leadline::cli
