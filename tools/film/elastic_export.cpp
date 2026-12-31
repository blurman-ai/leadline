// The two surfaces of a small chart for the film (#259): the plain triangles between its soundings and the elastic
// sheet, both from the engine. The one thing that differs from the product is the size of the cells (#288).
// elastic_export CHART CELLS_PER_SPACING OUT [TENSION_SCALE]
// Writes OUT.flat and OUT.sheet, lines "v x y depth" and "f a b c".
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>

#include "chart_reader.h"
#include "geomorph/chart_forms.h"
#include "interpolate/curved_tin.h"
#include "interpolate/tension_surface.h"
#include "tin_build.h"

namespace
{

void write(const leadline::TinField &tin, const leadline::SparseChart &chart, const std::string &path)
{
  std::ofstream out(path);
  out << std::setprecision(12);
  const auto &mesh = tin.ct.mesh;
  for (std::size_t i = 0; i < mesh.vertices.size(); ++i)
    out << "v " << mesh.vertices[i].x / chart.scaleX << ' ' << mesh.vertices[i].y / chart.scaleY << ' ' << tin.depth[i]
        << '\n';
  for (const auto &t : mesh.triangles)
    out << "f " << t.a << ' ' << t.b << ' ' << t.c << '\n';
}

} // namespace

int main(int argc, char **argv)
{
  using namespace leadline;
  if (argc < 4 || argc > 5)
    return 2;
  const SparseChart chart = readChart(argv[1]);
  const CdtInput in = cdtInputFromChart(chart);
  const TinField base = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  TensionSurfaceParams params;
  params.cellsPerSpacing = std::atof(argv[2]);
  params.minSpacingM = 0.0; // the chart is 1 km wide: the floor of 50 m would undo the line above
  if (argc == 5)
  {
    char *end = nullptr;
    params.tensionScale = std::strtod(argv[4], &end);
    if (*end != '\0' || !std::isfinite(params.tensionScale) || params.tensionScale <= 0.0)
      return 2;
  }
  const auto solved = buildTensionSurface(base, in, chart, classifyChart(base, chart), params);
  if (solved.stats.pcgHitCap)
    return 3;
  const std::string prefix = argv[3];
  write(base, chart, prefix + ".flat");
  write(drawTin(solved.tin).tin, chart, prefix + ".sheet");
  std::cout << prefix << ": " << solved.stats.fixedNodes << " charted, " << solved.stats.freeNodes << " free nodes\n";
}
