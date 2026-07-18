// Gate for flat triangle correction (041, Ware 1998): TIN before/after edge-swap. Flat face
// (3 vertices with equal depth) draws false terrace/plateau; flip to neighbor isobath removes it.
// Exports two triangulations (XY vertices in world + faces with "flat" flag) for plot_flat.py.
// LOGIC only — Python draws. Default real chart US3CT1AA (compact, flats visible);
// argv[1] — path to different .chart.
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

// Print one triangulation: 'TAG nv nf flat', nv lines "x y depth", nf lines "a b c isFlat".
void emit(const char *tag, const TinField &tin, const SparseChart &chart)
{
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const std::vector<Triangle> &t = tin.ct.mesh.triangles;
  std::printf("%s %zu %zu %d\n", tag, v.size(), t.size(), flatFaceCount(tin));
  for (const Point &p : v)
  {
    const double wx = chart.originX + static_cast<double>(p.x) / chart.scaleX;
    const double wy = chart.originY + static_cast<double>(p.y) / chart.scaleY;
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
               r.flatBefore > 0 ? 100.0 * (r.flatBefore - r.flatAfter) / r.flatBefore : 0.0);

  emit("BEFORE", tin, chart);
  emit("AFTER", r.tin, chart);
  return 0;
}
