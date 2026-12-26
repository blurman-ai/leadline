// product surface of a chart, in the format of expected_thalweg_probe --tin
#include <cstdio>
#include <fstream>
#include "chart_reader.h"
#include "densify.h"
using namespace leadline;
int main(int, char **argv)
{
  const SparseChart chart = readChart(argv[1]);
  const SurfaceBuild s = buildSurface(chart, surface::SurfaceMethod::Tension, SurfaceParams{});
  std::ofstream o(argv[2]); o.precision(12);
  const auto &m = s.tin.ct.mesh;
  o << m.vertices.size() << " " << m.triangles.size() << "\n";
  for (std::size_t v = 0; v < m.vertices.size(); ++v) o << m.vertices[v].x << " " << m.vertices[v].y << " " << s.tin.depth[v] << "\n";
  for (const Triangle &t : m.triangles) o << t.a << " " << t.b << " " << t.c << "\n";
  for (const auto &c : s.tin.ct.constrained) o << c.u << " " << c.v << " " << (c.wall ? 1 : 0) << "\n";
}
