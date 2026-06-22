// Прогон ПРОДУКТА на РЕАЛЬНОМ чарте (sparse.chart из NOAA ENC S-57). readChart → TIN → CT → банки/тальвеги,
// проверка инвариантов продукта: вырожденные грани, NaN, originals-exact (реальные соундинги/контур-вершины
// воспроизведены ровно), складки, банки, тальвеги. RMSE тут НЕТ (нужна независимая правда, задача 069).
#include <cmath>
#include <cstdio>
#include <string>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/bank_pit.h"
#include "geomorph/thalweg.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/sample.h"
#include "predicates.h"
#include "quantizer.h"
#include "stage4.h"
#include "tin_field.h"
#include "validate/surface_diag.h"

using namespace leadline;

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr, "usage: chart_audit <sparse.chart>\n");
    return 2;
  }
  const SparseChart chart = readChart(argv[1]);
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel dcel = buildDcel(tin.ct);
  AnisoParams ap;
  ap.method = SurfaceMethod::CloughTocher;
  AnisoField af = buildAnisoField(tin, dcel, ap);
  const Stage4Mesh mesh{std::move(tin), std::move(dcel), std::move(af),
                        Quantizer(chart.scale, chart.originX, chart.originY), chart};
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);

  // вырожденные грани
  int degen = 0;
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  for (const Triangle &t : mesh.tin.ct.mesh.triangles)
  {
    degen += orient2d(V[static_cast<std::size_t>(t.a)], V[static_cast<std::size_t>(t.b)],
                      V[static_cast<std::size_t>(t.c)]) == 0
                 ? 1
                 : 0;
  }

  // originals-exact + NaN: поверхность в узле соундинга == его глубина
  int origBad = 0, nan = 0;
  double worstOrig = 0.0;
  for (const Sounding &s : chart.soundings)
  {
    const int f = locateFace(mesh.dcel, s.pos, 0);
    if (f < 0)
    {
      continue;
    }
    const double z = geomorphDepthAt(mesh, wf, f, s.pos);
    if (!std::isfinite(z))
    {
      ++nan;
      continue;
    }
    const double e = std::fabs(z - s.depth);
    worstOrig = e > worstOrig ? e : worstOrig;
    origBad += e > 1e-6 ? 1 : 0;
  }

  const SurfaceDiag sd = surfaceDiagnostics(mesh, wf, 5.0, 0.05);
  std::size_t totSeg = 0;
  for (const Contour &c : chart.contours)
  {
    totSeg += c.segments.size();
  }
  // detectBankLifts — O(плоских·соундингов·сегментов); на реальном чарте (тысячи×тысячи) не масштабируется
  // (перф-задача 064/068). Считаем только если разумно.
  const bool banksOk = chart.soundings.size() * totSeg < 20000000ULL;
  const std::vector<BankLift> banks =
      banksOk ? detectBankLifts(mesh.tin, mesh.dcel, mesh.chart) : std::vector<BankLift>{};
  const std::vector<SurfacePath> net = traceNetwork(mesh.tin, mesh.dcel);
  int channels = 0;
  for (const SurfacePath &p : net)
  {
    channels += p.isChannel ? 1 : 0;
  }

  std::printf("РЕАЛЬНЫЙ ЧАРТ %s\n", argv[1]);
  std::printf("  вершин=%zu граней=%zu соундингов=%zu контур-уровней=%zu\n", V.size(),
              mesh.tin.ct.mesh.triangles.size(), chart.soundings.size(), chart.contours.size());
  std::printf("  ИНВАРИАНТЫ: degen=%d nan=%d origBad=%d (worst=%.2eм)\n", degen, nan, origBad, worstOrig);
  std::printf("  поверхность: slivers=%d badFolds=%d worstFold=%.2f dihMean=%.1f° dihWorst=%.1f°\n", sd.slivers,
              sd.geomorphBadFolds, sd.worstGeomorphBadFold, sd.geomorphFreeDihedralMeanDeg,
              sd.geomorphFreeDihedralWorstDeg);
  std::printf("  геоморфология: банок=%s тальвегов=%d гребней=%d\n",
              banksOk ? std::to_string(banks.size()).c_str() : "(skip: O(N·M·S) перф)", channels,
              static_cast<int>(net.size()) - channels);
  return 0;
}
