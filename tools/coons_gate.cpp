// COONS gate (043 spike): сравнить наив P1, bilinear Coons и Clough-Tocher против held-out truth.
// Held-out truth = sampleSeabed на ПЛОТНОЙ сетке; вход пайплайна — РАЗРЕЖЕННЫЙ чарт (buildStage4Mesh).
// Сэмплим P1 (baryDepth), Coons (coonsAt) и CT (cloughTocherAt) в каждом плотном узле, копим RMSE и
// печатаем сетки |err| для plot_coons.py. Логика в C++; plot_coons.py только рисует. Детерминирован.
//
// stderr: таблица RMSE (P1 / Coons / CT). stdout: сетки truth/|P1-truth|/|Coons-truth|/|CT-truth|.
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <vector>

#include "interpolate/clough_tocher.h"
#include "interpolate/coons.h"
#include "interpolate/sample.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"
#include "validate/error_metrics.h"

using namespace leadline;

namespace
{

constexpr int kRegions = 4;
const char *kRegionName[kRegions] = {"channel", "bank", "slope", "wall"};

struct Acc
{
  double sumSq = 0.0;
  int n = 0;
};

void add(Acc &a, double err)
{
  a.sumSq += err * err;
  ++a.n;
}

double rmse(const Acc &a) { return a.n > 0 ? std::sqrt(a.sumSq / a.n) : 0.0; }

struct Out
{
  std::vector<double> truth;
  std::vector<double> errP1;
  std::vector<double> errCoons;
  std::vector<double> errCt;
  std::array<Acc, kRegions> p1{};
  std::array<Acc, kRegions> co{};
  std::array<Acc, kRegions> ct{};
};

Out makeOut(const TruthField &t)
{
  const std::vector<double> nans(static_cast<std::size_t>(t.nx()) * t.ny(), std::nan(""));
  return Out{nans, nans, nans, nans, {}, {}, {}};
}

void printGridHeader(const char *tag, const TruthField &t)
{
  std::printf("# GRID %s %d %d %.6f %.6f %.6f %.6f\n", tag, t.nx(), t.ny(), t.worldX(0), t.worldY(0), t.dx(), t.dy());
}

void sampleNode(const Stage4Mesh &mesh, const TruthField &t, int i, int j, int &hint, Out &o)
{
  const double wx = t.worldX(i);
  const double wy = t.worldY(j);
  const Point q = mesh.quant.toGrid(wx, wy);
  const std::size_t idx = static_cast<std::size_t>(j) * t.nx() + i;
  o.truth[idx] = t.at(i, j);
  const int f = locateFace(mesh.dcel, q, hint);
  if (f < 0)
  {
    return;
  }
  hint = f;
  const double zt = t.at(i, j);
  const double eP1 = baryDepth(mesh.tin, f, q) - zt;
  const double eCo = coonsAt(mesh.tin, mesh.af.vgrad, f, q) - zt;
  const double eCt = cloughTocherAt(mesh.tin, mesh.af.vgrad, f, q) - zt;
  const std::size_t r = static_cast<std::size_t>(regionOf(SeabedParams{}, wx, wy));
  add(o.p1[r], eP1);
  add(o.co[r], eCo);
  add(o.ct[r], eCt);
  o.errP1[idx] = std::fabs(eP1);
  o.errCoons[idx] = std::fabs(eCo);
  o.errCt[idx] = std::fabs(eCt);
}

void printGrids(const Out &g)
{
  for (const std::vector<double> *grid : {&g.truth, &g.errP1, &g.errCoons, &g.errCt})
  {
    for (const double v : *grid)
    {
      std::printf("%.4f ", v);
    }
    std::printf("\n");
  }
}

void accInto(Acc &dst, const Acc &src)
{
  dst.sumSq += src.sumSq;
  dst.n += src.n;
}

void emitRow(const char *name, const Acc &p1, const Acc &co, const Acc &ct)
{
  std::printf("%s %d %.5f %.5f %.5f\n", name, p1.n, rmse(p1), rmse(co), rmse(ct));
  std::fprintf(stderr, "%-9s %7d %10.4f %10.4f %10.4f\n", name, p1.n, rmse(p1), rmse(co), rmse(ct));
}

void printMetrics(const Out &o)
{
  std::printf("# METRICS region n rmse_p1 rmse_coons rmse_ct\n");
  std::fprintf(stderr, "COONS spike — RMSE vs held-out truth (m):\n");
  std::fprintf(stderr, "%-9s %7s %10s %10s %10s\n", "region", "n", "rmse_p1", "rmse_coons", "rmse_ct");
  Acc aP1;
  Acc aCo;
  Acc aCt;
  for (int r = 0; r < kRegions; ++r)
  {
    const std::size_t sr = static_cast<std::size_t>(r);
    accInto(aP1, o.p1[sr]);
    accInto(aCo, o.co[sr]);
    accInto(aCt, o.ct[sr]);
    emitRow(kRegionName[r], o.p1[sr], o.co[sr], o.ct[sr]);
  }
  emitRow("global", aP1, aCo, aCt);
}

} // namespace

int main()
{
  const GridSpec spec{401, 401, 0.0, 0.0, 2.5, 2.5};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);

  Out o = makeOut(truth);
  printGridHeader("truth", truth);
  printGridHeader("err_p1", truth);
  printGridHeader("err_coons", truth);
  printGridHeader("err_ct", truth);

  int hint = 0;
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      sampleNode(mesh, truth, i, j, hint, o);
    }
  }
  printGrids(o);
  printMetrics(o);
  return 0;
}
