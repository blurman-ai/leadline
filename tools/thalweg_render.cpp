// Гейт тальвегов/гребней: сеть линий traceNetworkPruned поверх фонового рельефа. Без аргументов —
// аналитическое дно (канал+банка+склон+стена). С аргументом <sparse.chart> — реальный чарт NOAA ENC.
// Пишет в stdout фон-грид и полилинии (мировые координаты, флаг канал/гребень). Логика — C++;
// рисует plot_thalweg.py.
#include <cstdio>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "geomorph/thalweg.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

// Гладкие (недисперсные) трассы: face-марш слоуплайна поверх vertex-сети (Orlandini-Moretti). Печатает
// мировые полилинии C/R — те же, что рисует plot_thalweg.py.
void printPaths(const std::vector<SmoothPath> &net, const Quantizer &quant)
{
  for (const SmoothPath &p : net)
  {
    std::printf("%c", p.isChannel ? 'C' : 'R');
    for (const Point &pt : p.pts)
    {
      std::printf(" %.2f %.2f", quant.toWorldX(pt.x), quant.toWorldY(pt.y));
    }
    std::printf("\n");
  }
}

int renderAnalytic()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<SurfacePath> net = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const std::vector<SmoothPath> smooth = smoothNetwork(mesh.tin, mesh.dcel, net);
  std::fprintf(stderr, "  аналитика: raw=%zu pruned=%zu\n", traceNetwork(mesh.tin, mesh.dcel).size(), net.size());

  std::printf("GRID %d %d\n", truth.nx(), truth.ny());
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      std::printf("%.2f %.2f %.4f\n", truth.worldX(i), truth.worldY(j), truth.at(i, j));
    }
  }
  printPaths(smooth, mesh.quant);
  return 0;
}

// Stage4Mesh из реального чарта — тот же ручной pipeline, что в chart_audit (нет публичного конструктора).
Stage4Mesh meshFromChart(const SparseChart &chart)
{
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel dcel = buildDcel(tin.ct);
  AnisoParams ap;
  ap.method = SurfaceMethod::CloughTocher;
  AnisoField af = buildAnisoField(tin, dcel, ap);
  return Stage4Mesh{std::move(tin), std::move(dcel), std::move(af),
                    Quantizer(chart.scale, chart.originX, chart.originY), chart};
}

// Мировой bbox по вершинам TIN.
void worldBbox(const Stage4Mesh &mesh, double &x0, double &y0, double &x1, double &y1)
{
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  x0 = y0 = 1e300;
  x1 = y1 = -1e300;
  for (const Point &p : V)
  {
    const double wx = mesh.quant.toWorldX(p.x), wy = mesh.quant.toWorldY(p.y);
    x0 = wx < x0 ? wx : x0;
    y0 = wy < y0 ? wy : y0;
    x1 = wx > x1 ? wx : x1;
    y1 = wy > y1 ? wy : y1;
  }
}

// Фон-грид NX×NY: глубина Стадии-4 в каждой точке (geomorphDepthAt; вне TIN — NaN-заглушка плоттера).
void printChartGrid(const Stage4Mesh &mesh, const WallField &wf, int nx, int ny)
{
  double x0, y0, x1, y1;
  worldBbox(mesh, x0, y0, x1, y1);
  std::printf("GRID %d %d\n", nx, ny);
  for (int j = 0; j < ny; ++j)
  {
    const double wy = y0 + (y1 - y0) * j / (ny - 1);
    for (int i = 0; i < nx; ++i)
    {
      const double wx = x0 + (x1 - x0) * i / (nx - 1);
      const Point q = mesh.quant.toGrid(wx, wy);
      const int f = locateFace(mesh.dcel, q, 0);
      const double z = f < 0 ? 0.0 : geomorphDepthAt(mesh, wf, f, q);
      std::printf("%.2f %.2f %.4f\n", wx, wy, z);
    }
  }
}

int renderChart(const char *path)
{
  const Stage4Mesh mesh = meshFromChart(readChart(path));
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  const std::vector<SurfacePath> net = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const std::vector<SmoothPath> smooth = smoothNetwork(mesh.tin, mesh.dcel, net);
  std::fprintf(stderr, "  чарт %s: вершин=%zu raw=%zu pruned=%zu\n", path, mesh.tin.ct.mesh.vertices.size(),
               traceNetwork(mesh.tin, mesh.dcel).size(), net.size());
  printChartGrid(mesh, wf, 300, 300);
  printPaths(smooth, mesh.quant);
  return 0;
}

} // namespace

int main(int argc, char **argv) { return argc > 1 ? renderChart(argv[1]) : renderAnalytic(); }
