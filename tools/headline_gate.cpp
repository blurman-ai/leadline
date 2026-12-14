// HEADLINE gate (033/038/069): does the Stage-4 geomorph surface beat naive P1 (Stage 3) in
// accuracy vs held-out truth? Held-out truth = sampleSeabed on a DENSE grid; pipeline input is the
// SPARSE chart extracted from it (buildStage4Mesh). We sample naive (baryDepth) and the real Stage-4
// surface (geomorphDepthAt, with wall handling) at every dense-truth node OUTSIDE original nodes,
// accumulate per-region error metrics, and report RMSE_naive / RMSE_geomorph / reduction%.
//
// stderr: the headline numbers (per-region table). stdout: grids for plot_headline.py.
// Logic in C++; plot_headline.py only draws. Deterministic (fixed DCEL face-walk order).
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "geomorph/wall_zdouble.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "seabed.h"
#include "stage4.h"
#include "stage4_sampler.h"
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
  double sumAbs = 0.0;
  double maxAbs = 0.0;
  int n = 0;
};

void add(Acc &a, double err)
{
  const double e = std::fabs(err);
  a.sumSq += err * err;
  a.sumAbs += e;
  a.maxAbs = std::max(a.maxAbs, e);
  ++a.n;
}

double rmse(const Acc &a) { return a.n > 0 ? std::sqrt(a.sumSq / a.n) : 0.0; }
double meanAbs(const Acc &a) { return a.n > 0 ? a.sumAbs / a.n : 0.0; }

double reductionPct(const Acc &nv, const Acc &gm)
{
  const double rn = rmse(nv);
  return rn > 0.0 ? (rn - rmse(gm)) / rn * 100.0 : 0.0;
}

// Per-node grids for the plotter (nan outside hull) + per-region accumulators (the measurement).
struct Out
{
  std::vector<double> truth;
  std::vector<double> errN;
  std::vector<double> errG;
  std::array<Acc, kRegions> nAcc{};
  std::array<Acc, kRegions> gAcc{};
};

// Bundle the read-only pipeline inputs so per-node helpers stay within the arg-count budget.
struct In
{
  const Stage4Mesh &mesh;
  const WallField &wf;
  const TruthField &t;
};

Out makeOut(const TruthField &t)
{
  const std::vector<double> nans(static_cast<std::size_t>(t.nx()) * t.ny(), std::nan(""));
  return Out{nans, nans, nans, {}, {}};
}

void printGridHeader(const char *tag, const TruthField &t)
{
  std::printf("# GRID %s %d %d %.6f %.6f %.6f %.6f\n", tag, t.nx(), t.ny(), t.worldX(0), t.worldY(0), t.dx(), t.dy());
}

// Sample both surfaces at one dense-truth node; accumulate by region and fill grids. Updates hint.
void sampleNode(const In &in, int i, int j, int &hint, Out &o)
{
  const double wx = in.t.worldX(i);
  const double wy = in.t.worldY(j);
  const Point q = in.mesh.quant.toGrid(wx, wy);
  const std::size_t idx = static_cast<std::size_t>(j) * in.t.nx() + i;
  o.truth[idx] = in.t.at(i, j);
  const int f = locateFace(in.mesh.dcel, q, hint);
  if (f < 0)
  {
    return;
  }
  hint = f;
  const double zt = in.t.at(i, j);
  const double en = baryDepth(in.mesh.tin, f, q) - zt;
  const double eg = geomorphDepthAt(in.mesh, in.wf, f, q) - zt;
  const std::size_t r = static_cast<std::size_t>(regionOf(SeabedParams{}, wx, wy));
  add(o.nAcc[r], en);
  add(o.gAcc[r], eg);
  o.errN[idx] = en;
  o.errG[idx] = eg;
}

void printGrids(const Out &g)
{
  for (const std::vector<double> *grid : {&g.truth, &g.errN, &g.errG})
  {
    for (const double v : *grid)
    {
      std::printf("%.4f ", v);
    }
    std::printf("\n");
  }
}

void emitRow(const char *name, const Acc &nv, const Acc &gm)
{
  std::printf("%s %d %.5f %.5f %.5f %.5f %.3f\n", name, nv.n, rmse(nv), rmse(gm), meanAbs(nv), meanAbs(gm),
              reductionPct(nv, gm));
  std::fprintf(stderr, "%-9s %7d %10.4f %10.4f %+10.2f\n", name, nv.n, rmse(nv), rmse(gm), reductionPct(nv, gm));
}

void accInto(Acc &dst, const Acc &src)
{
  dst.sumSq += src.sumSq;
  dst.sumAbs += src.sumAbs;
  dst.n += src.n;
}

void printMetrics(const std::array<Acc, kRegions> &nAcc, const std::array<Acc, kRegions> &gAcc)
{
  std::printf("# METRICS region n rmse_naive rmse_geo mae_naive mae_geo reduction_pct\n");
  std::fprintf(stderr, "HEADLINE — Stage-4 geomorph vs naive P1 (RMSE vs held-out truth, m):\n");
  std::fprintf(stderr, "%-9s %7s %10s %10s %10s\n", "region", "n", "rmse_naive", "rmse_geo", "reduct%");
  Acc allN;
  Acc allG;
  for (int r = 0; r < kRegions; ++r)
  {
    accInto(allN, nAcc[static_cast<std::size_t>(r)]);
    accInto(allG, gAcc[static_cast<std::size_t>(r)]);
    emitRow(kRegionName[r], nAcc[static_cast<std::size_t>(r)], gAcc[static_cast<std::size_t>(r)]);
  }
  emitRow("global", allN, allG);
}

} // namespace

int main(int argc, char **argv)
{
  // Dense held-out truth; sparse chart -> Stage-4 mesh is built inside from it.
  // Optional arg: target scale denominator — generalize synthetic contours (086) so the densify
  // task is non-degenerate (§58 hypothesis: geomorph stops losing to naive on sparse contours).
  const double targetScaleDenom = (argc >= 2) ? std::atof(argv[1]) : 0.0;
  const GridSpec spec{401, 401, 0.0, 0.0, 2.5, 2.5};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  Stage4Mesh mesh = buildStage4Mesh(truth, targetScaleDenom);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);

  Out o = makeOut(truth);
  const In in{mesh, wf, truth};

  printGridHeader("truth", truth);
  printGridHeader("naive_err", truth);
  printGridHeader("geomorph_err", truth);

  int hint = 0;
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      sampleNode(in, i, j, hint, o);
    }
  }
  printGrids(o);
  printMetrics(o.nAcc, o.gAcc);
  return 0;
}
