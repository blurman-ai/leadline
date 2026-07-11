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
#include "interpolate/sample.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "seabed_verif.h"
#include "stage4.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

struct Scene
{
  Stage4Mesh mesh;
  TruthField truth;
};

Scene buildScene(const std::string &name)
{
  const GridSpec spec{401, 401, 0.0, 0.0, 2.5, 2.5};
  if (name == "v2")
  {
    const VerifSeabedParams p;
    TruthField truth = sampleVerifSeabed(p, spec);
    const Quantizer quant(1000.0, 0.0, 0.0);
    ChartBuildOptions opts;
    opts.levels = {2.0, 5.0, 10.0};
    opts.soundingStep = 10;
    opts.depareZmin = 2.0;
    opts.depareZmax = 10.0;
    Stage4Mesh mesh = buildMeshFromChart(buildVerifChart(truth, p, quant, opts));
    return Scene{std::move(mesh), std::move(truth)};
  }
  TruthField truth = sampleSeabed(SeabedParams{}, spec);
  Stage4Mesh mesh = buildStage4Mesh(truth);
  return Scene{std::move(mesh), std::move(truth)};
}

// Which field the sub-TIN samples: the geomorph surface, or the HSS profile prior (091; falls
// back to the naive P1 read where the strip is not rung-bounded, so H == N there — honest).
struct SubTinSpec
{
  const Stage4Mesh &mesh;
  const WallField &wf;
  const LevelLines *ll; // nullptr = geomorph field
};

double subTinDepth(const SubTinSpec &spec, int f, const Point &q)
{
  if (spec.ll == nullptr)
  {
    return geomorphDepthAt(spec.mesh, spec.wf, f, q);
  }
  const double zN = baryDepth(spec.mesh.tin, f, q);
  const HormannSample hs = hormannAtDepth(*spec.ll, {static_cast<double>(q.x), static_cast<double>(q.y)}, zN);
  return hs.ok ? hs.c1 : zN;
}

// Sampled surface as a marchable sub-TIN: every face carries a barycentric lattice of size k whose
// vertices sample the chosen field (the viewer's displayed lattice). Faces keep their own lattice
// copies — a C0 jump across a free edge then appears as a BREAK in the marched isobath,
// deliberately visible instead of averaged away.
void faceLattice(const SubTinSpec &spec, int f, int k, Triangulation &t, std::vector<double> &depth)
{
  const Stage4Mesh &mesh = spec.mesh;
  const Triangle &tri = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  const Point a = v[static_cast<std::size_t>(tri.a)];
  const Point b = v[static_cast<std::size_t>(tri.b)];
  const Point c = v[static_cast<std::size_t>(tri.c)];
  std::vector<int> id(static_cast<std::size_t>((k + 1) * (k + 1)), -1);
  for (int i = 0; i <= k; ++i)
  {
    for (int j = 0; j <= k - i; ++j)
    {
      const double l1 = static_cast<double>(i) / k;
      const double l2 = static_cast<double>(j) / k;
      const double l0 = 1.0 - l1 - l2;
      const Point q{static_cast<std::int64_t>(std::llround(l0 * a.x + l1 * b.x + l2 * c.x)),
                    static_cast<std::int64_t>(std::llround(l0 * a.y + l1 * b.y + l2 * c.y))};
      id[static_cast<std::size_t>(i * (k + 1) + j)] = static_cast<int>(t.vertices.size());
      t.vertices.push_back(q);
      depth.push_back(subTinDepth(spec, f, q));
    }
  }
  const auto at = [&](int i, int j) { return id[static_cast<std::size_t>(i * (k + 1) + j)]; };
  for (int i = 0; i < k; ++i)
  {
    for (int j = 0; j < k - i; ++j)
    {
      t.triangles.push_back(Triangle{at(i, j), at(i + 1, j), at(i, j + 1)});
      if (i + j < k - 1)
      {
        t.triangles.push_back(Triangle{at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)});
      }
    }
  }
}

TinField sampledSubTin(const SubTinSpec &spec, int k)
{
  Triangulation t;
  std::vector<double> depth;
  for (int f = 0; f < static_cast<int>(spec.mesh.tin.ct.mesh.triangles.size()); ++f)
  {
    faceLattice(spec, f, k, t, depth);
  }
  return buildTinField(ConstrainedTriangulation{std::move(t), {}}, std::move(depth));
}

// IsoSeg (double grid) -> integer Segment (grid step is ~1 mm at scale 1000: sub-visual rounding),
// so stitching/length/turning reuse the one shared integer stitcher.
std::vector<Segment> toSegments(const IsoLevel &iso)
{
  std::vector<Segment> out;
  for (const IsoSeg &s : iso.segs)
  {
    const Segment seg{
        Point{static_cast<std::int64_t>(std::llround(s.ax)), static_cast<std::int64_t>(std::llround(s.ay))},
        Point{static_cast<std::int64_t>(std::llround(s.bx)), static_cast<std::int64_t>(std::llround(s.by))}};
    if (!(seg.a == seg.b))
    {
      out.push_back(seg);
    }
  }
  return out;
}

// The mathematician's numbers for one isobath family at one level, computed over stitched
// polylines: components, tiny "noise islands", total length, mean |turning angle| per interior
// vertex (jaggedness; straight chain = 0).
void printStats(const char *family, double level, const std::vector<Segment> &segs, double scale)
{
  const std::vector<std::vector<Point>> polys = stitchSegments(segs);
  double totalM = 0.0;
  double turnSum = 0.0;
  int turnN = 0;
  int tiny = 0;
  for (const std::vector<Point> &poly : polys)
  {
    double lenM = 0.0;
    for (std::size_t i = 0; i + 1 < poly.size(); ++i)
    {
      lenM +=
          std::hypot(static_cast<double>(poly[i + 1].x - poly[i].x), static_cast<double>(poly[i + 1].y - poly[i].y)) /
          scale;
    }
    totalM += lenM;
    tiny += lenM < 20.0 ? 1 : 0;
    for (std::size_t i = 1; i + 1 < poly.size(); ++i)
    {
      const double a1 =
          std::atan2(static_cast<double>(poly[i].y - poly[i - 1].y), static_cast<double>(poly[i].x - poly[i - 1].x));
      const double a2 =
          std::atan2(static_cast<double>(poly[i + 1].y - poly[i].y), static_cast<double>(poly[i + 1].x - poly[i].x));
      double d = std::fabs(a2 - a1);
      d = d > 3.14159265358979323846 ? 2.0 * 3.14159265358979323846 - d : d;
      turnSum += d;
      ++turnN;
    }
  }
  std::fprintf(stderr, "  %s L=%-5.2f components=%-4zu tiny(<20m)=%-3d length=%8.1f m  meanTurn=%5.1f deg\n", family,
               level, polys.size(), tiny, totalM, turnN > 0 ? turnSum / turnN * 180.0 / 3.14159265358979323846 : 0.0);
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
  const Scene sc = buildScene(scene);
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
    printStats("N", mid, n, mesh.chart.scale);
    printStats("G", mid, g, mesh.chart.scale);
    printStats("H", mid, h, mesh.chart.scale);
    printStats("T", mid, t, mesh.chart.scale);
    emitSegments("N", mid, n, mesh.quant);
    emitSegments("G", mid, g, mesh.quant);
    emitSegments("H", mid, h, mesh.quant);
    emitSegments("T", mid, t, mesh.quant);
  }
  return 0;
}
