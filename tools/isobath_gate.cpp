// ISOBATH EYE (author steer 2026-07-11: judge like a mathematician AND a cartographer — look at
// the surface and at the isobaths). The pipeline's product is isobaths densified BETWEEN the
// charted ones, so this gate draws exactly them at the MID-levels between adjacent chart rungs:
//   C — the chart's own isobaths (context);
//   N — the naive TIN's mid-isobath (P1 face marching, contourLevel);
//   G — the geomorph surface's mid-isobath (same marching over a k-subdivided sub-TIN whose
//       vertices carry geomorphDepthAt — the same lattice the viewer displays; C0 jumps of the
//       field show up as visible breaks in G, which is exactly what the eye must catch);
//   T — the held-out truth's isobath (the cartographer's reference; synthetic scenes only).
// Stdout: GRID (truth hillshade) + tagged segments for tools/plot_isobaths.py. Stderr: the
// mathematician's numbers per mid-level and family: stitched components, tiny "noise islands"
// (< 20 m), total length, mean |turning angle| (jaggedness — a cartographer rejects zigzag).
// argv: [1] scene "v1" | "v2" (default v1), [2] lattice k for the geomorph sub-TIN (default 4).
// Logic C++; plotting only in Python. Deterministic.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "cdt.h"
#include "chart.h"
#include "contour_extract.h"
#include "contour_generalize.h"
#include "contour_tin.h"
#include "geomorph/feature_support.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/hormann_profile.h"
#include "point.h"
#include "quantizer.h"
#include "stage4_mesh.h"
#include "tin_field.h"
#include "truth_field.h"
#include "validate/iso_eye.h"
#include "validate/lab_scene.h"

using namespace leadline;

namespace
{

// One stderr row of the mathematician's numbers (isoStats, validate/iso_eye.h).
void printStats(const char *family, double level, const std::vector<Segment> &segs, double scale)
{
  const IsoStats st = isoStats(segs, scale);
  std::fprintf(stderr, "  %s L=%-5.2f components=%-4zu tiny(<20m)=%-3d length=%8.1f m  meanTurn=%5.1f deg\n", family,
               level, st.components, st.tiny, st.lengthM, st.meanTurnDeg);
}

void emitSegments(const char *tag, double level, const std::vector<Segment> &segs, const Quantizer &q)
{
  for (const Segment &s : segs)
  {
    std::printf("%s %.2f %.2f %.2f %.2f %.2f\n", tag, q.toWorldX(s.a.x), q.toWorldY(s.a.y), q.toWorldX(s.b.x),
                q.toWorldY(s.b.y), level);
  }
}

void emitTruthGrid(const TruthField &truth)
{
  std::printf("GRID %d %d\n", truth.nx(), truth.ny());
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      std::printf("%.2f %.2f %.4f\n", truth.worldX(i), truth.worldY(j), truth.at(i, j));
    }
  }
}

} // namespace

int main(int argc, char **argv)
{
  const std::string scene = argc > 1 ? argv[1] : "v1";
  const int k = argc > 2 ? std::atoi(argv[2]) : 4;
  const LabScene sc = buildLabScene(scene);
  const Stage4Mesh &mesh = sc.mesh;
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  const TinField geoTin = sampledSubTin(SubTinSpec{mesh, wf, nullptr}, k);
  const LevelLines ll = buildLevelLines(mesh.chart);
  const TinField hormTin = sampledSubTin(SubTinSpec{mesh, wf, &ll}, k);
  const std::vector<double> levels = chartLevelsUnique(mesh.chart);
  emitTruthGrid(sc.truth);
  for (const Contour &c : mesh.chart.contours)
  {
    emitSegments("C", c.level, c.segments, mesh.quant);
  }
  std::fprintf(stderr, "isobath eye: scene=%s k=%d faces=%zu subFaces=%zu\n", scene.c_str(), k,
               mesh.tin.ct.mesh.triangles.size(), geoTin.ct.mesh.triangles.size());
  for (std::size_t i = 0; i + 1 < levels.size(); ++i)
  {
    const double mid = (levels[i] + levels[i + 1]) / 2.0;
    const std::vector<Segment> n = toSegments(contourLevel(mesh.tin, mid));
    const std::vector<Segment> g = toSegments(contourLevel(geoTin, mid));
    const std::vector<Segment> h = toSegments(contourLevel(hormTin, mid));
    const std::vector<Segment> t = extractLevel(sc.truth, mid, mesh.quant, {});
    printStats("N", mid, n, mesh.chart.scaleX);
    printStats("G", mid, g, mesh.chart.scaleX);
    printStats("H", mid, h, mesh.chart.scaleX);
    printStats("T", mid, t, mesh.chart.scaleX);
    emitSegments("N", mid, n, mesh.quant);
    emitSegments("G", mid, g, mesh.quant);
    emitSegments("H", mid, h, mesh.quant);
    emitSegments("T", mid, t, mesh.quant);
  }
  return 0;
}
