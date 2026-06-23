// Гейт контур-скелета (083-A/A.2): медиальная ось коридоров (Chordal Axis Transform), прунинг сирот по
// связным компонентам + прореживание Douglas-Peucker. Печатает фон-грид truth, звенья контуров (K) и
// прореженные полилинии оси (P: вершины НЕ на каждом пересечении) в мировых координатах.
// Логика — C++ (contourSkeleton); рисует plot_skeleton.py. Скелет строится на ГОЛОМ CDT (контурная
// структура, до уплотнения). soundingStep=60 — представительный разреженный чарт (реальный сценарий
// leadline: уплотнять МЕЖДУ контурами); плотные соундинги рвут sleeve-грани (см. density-sweep, JOURNEY).
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/bank_pit.h"
#include "geomorph/skeleton.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

int main(int argc, char **argv)
{
  // Порог прунинга: мин. суммарная длина связной компоненты (grid-units). Дефолт 200000 ≈ 200 world-units
  // связной оси (домен ~1000 world): срезает «сироты», держит оси русел. Реальные карты — масштаб-зависимо.
  const double minLength = argc > 1 ? std::atof(argv[1]) : 200000.0;
  // Допуск Douglas-Peucker прореживания оси (grid-units): вершины не на каждом пересечении хорды, а ~ масштаб
  // контурного звена. Дефолт 2000 ≈ 2 world-units (ниже контурной дискретизации -> ось следует изгибу русла
  // и держится ВНУТРИ коридора; tol=20000 срезал углы за контур, гейт показал).
  const double tol = argc > 2 ? std::atof(argv[2]) : 2000.0;
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 60;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  const Dcel dcel = buildDcel(ct);
  resolveWallNodeDepth(dcel, in);
  const TinField tin = buildTinField(ct, in.depth);
  const std::vector<AxisSegment> pruned = pruneSkeletonComponents(contourSkeleton(tin, dcel), minLength);
  const std::vector<std::vector<Point>> polys = skeletonPolylines(pruned, tol);
  std::size_t verts = 0;
  for (const std::vector<Point> &p : polys)
  {
    verts += p.size();
  }
  std::fprintf(stderr, "  скелет: отрезков=%zu полилиний=%zu вершин=%zu соундингов=%zu (minLen=%.0f tol=%.0f)\n",
               pruned.size(), polys.size(), verts, chart.soundings.size(), minLength, tol);

  std::printf("GRID %d %d\n", truth.nx(), truth.ny());
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      std::printf("%.2f %.2f %.4f\n", truth.worldX(i), truth.worldY(j), truth.at(i, j));
    }
  }
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      std::printf("K %.2f %.2f %.2f %.2f\n", quant.toWorldX(s.a.x), quant.toWorldY(s.a.y), quant.toWorldX(s.b.x),
                  quant.toWorldY(s.b.y));
    }
  }
  for (const std::vector<Point> &poly : polys)
  {
    std::printf("P");
    for (const Point &p : poly)
    {
      std::printf(" %.2f %.2f", quant.toWorldX(p.x), quant.toWorldY(p.y));
    }
    std::printf("\n");
  }
  // Deep-якоря (C, зеркало 042): плоский карман, чей глубочайший ВИДИМЫЙ соундинг глубже уровня — дно канала,
  // куда тальвег нырнёт. Печатаем центроид грани-кармана + целевую глубину (A wx wy target).
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  const std::vector<Point> &vv = tin.ct.mesh.vertices;
  for (const BankLift &l : detectBankLifts(tin, dcel, chart))
  {
    if (l.isBank)
    {
      continue; // банка (shoal-bias, 042) — не тальвег
    }
    const Triangle &t = tris[static_cast<std::size_t>(l.face)];
    const double gx = (vv[static_cast<std::size_t>(t.a)].x + vv[static_cast<std::size_t>(t.b)].x +
                       vv[static_cast<std::size_t>(t.c)].x) /
                      3.0;
    const double gy = (vv[static_cast<std::size_t>(t.a)].y + vv[static_cast<std::size_t>(t.b)].y +
                       vv[static_cast<std::size_t>(t.c)].y) /
                      3.0;
    std::printf("A %.2f %.2f %.2f\n", quant.toWorldX(static_cast<std::int64_t>(gx)),
                quant.toWorldY(static_cast<std::int64_t>(gy)), l.target);
  }
  return 0;
}
