// Гейт коррекции плоских треугольников (041, Ware 1998): TIN до/после edge-swap. Плоская грань
// (3 вершины с равной глубиной) рисует ложную террасу/плато; flip к соседней изобате её убирает.
// Экспортит две триангуляции (XY вершин в мире + грани с флагом «плоская») для plot_flat.py.
// ТОЛЬКО логика — рисует Python. По умолчанию реальный чарт US3CT1AA (компактный, плоских видно);
// argv[1] — путь к другому .chart.
#include <cstdio>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/flat_correct.h"
#include "point.h"
#include "tin_field.h"

using namespace leadline;

namespace
{

// Печать одной триангуляции: 'TAG nv nf flat', nv строк "x y depth", nf строк "a b c isFlat".
void emit(const char *tag, const TinField &tin, const SparseChart &chart)
{
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const std::vector<Triangle> &t = tin.ct.mesh.triangles;
  std::printf("%s %zu %zu %d\n", tag, v.size(), t.size(), flatFaceCount(tin));
  for (const Point &p : v)
  {
    const double wx = chart.originX + static_cast<double>(p.x) / chart.scale;
    const double wy = chart.originY + static_cast<double>(p.y) / chart.scale;
    std::printf("%.3f %.3f\n", wx, wy);
  }
  for (int f = 0; f < static_cast<int>(t.size()); ++f)
  {
    std::printf("%d %d %d %d\n", t[f].a, t[f].b, t[f].c, isFlatFace(tin, f) ? 1 : 0);
  }
}

} // namespace

int main(int argc, char **argv)
{
  const std::string path = (argc > 1) ? argv[1] : "data/enc/US3CT1AA.chart";
  const SparseChart chart = readChart(path);
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  const TinField tin = buildTinField(ct, in.depth);

  const FlatCorrectResult r = correctFlatFaces(tin);
  std::fprintf(stderr, "flat: before=%d after=%d flips=%d (reduced %.1f%%)\n", r.flatBefore, r.flatAfter, r.flips,
               r.flatBefore ? 100.0 * (r.flatBefore - r.flatAfter) / r.flatBefore : 0.0);

  emit("BEFORE", tin, chart);
  emit("AFTER", r.tin, chart);
  return 0;
}
