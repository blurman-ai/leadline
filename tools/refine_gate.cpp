// TIN densification gate with Steiner vertices (040): TIN BEFORE/AFTER refine. Large faces between contours
// (sparse data) subdivided by centroid; height of new vertex — barycentric over containing face (in
// bracket). Exports two triangulations (XY vertices in world + faces with "flat" flag) and count of
// original vertices (new = Steiner) for plot_refine.py. LOGIC ONLY — Python renders.
// Default real chart US3CT1AA; argv[1] — path to other .chart; argv[2] — maxMeanEdge.
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/flat_correct.h"
#include "interpolate/refine.h"
#include "point.h"
#include "tin_field.h"

using namespace leadline;

namespace
{

// Print triangulation: 'TAG nv nf flat origV', nv lines "x y depth", nf lines "a b c isFlat".
// origV — count of original vertices (index >= origV → Steiner, plotter colors separately).
void emit(const char *tag, const TinField &tin, const SparseChart &chart, int origV)
{
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const std::vector<Triangle> &t = tin.ct.mesh.triangles;
  std::printf("%s %zu %zu %d %d\n", tag, v.size(), t.size(), flatFaceCount(tin), origV);
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    const double wx = chart.originX + static_cast<double>(v[i].x) / chart.scaleX;
    const double wy = chart.originY + static_cast<double>(v[i].y) / chart.scaleY;
    std::printf("%.3f %.3f %.3f\n", wx, wy, tin.depth[i]);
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
  const int origV = static_cast<int>(tin.ct.mesh.vertices.size());

  RefineParams p;
  p.refineFlat = false;
  p.maxMeanEdge = (argc > 2) ? std::atof(argv[2]) : 12000.0;
  const RefineResult r = refine(tin, in, p);
  std::fprintf(stderr, "refine: inserted=%d rejected=%d flat %d->%d bracketViol=%d faces %zu->%zu\n", r.stats.inserted,
               r.stats.rejected, r.stats.flatBefore, r.stats.flatAfter, r.stats.bracketViolations,
               tin.ct.mesh.triangles.size(), r.tin.ct.mesh.triangles.size());

  emit("BEFORE", tin, chart, origV);
  emit("AFTER", r.tin, chart, origV);
  return 0;
}
