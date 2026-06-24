// HEADLINE on a REAL NOAA ENC chart (069): does Stage-4 geomorph beat naive P1 in accuracy?
// No INDEPENDENT external DTM is available offline, so truth = held-out soundings: we drop every
// k-th sounding from the pipeline INPUT (deterministic k-fold split, no RNG), rebuild the Stage-4
// mesh from the reduced chart, then sample naive (baryDepth) and geomorph (geomorphDepthAt) at the
// dropped soundings and measure RMSE_naive / RMSE_geomorph / reduction%. LIMITATION: cross-
// validation on the chart's own soundings is NOT a fully independent truth (same survey) — flagged.
//
// stderr: headline numbers (overall + per depth-band). stdout: held-out scatter for the plotter.
// Logic in C++; plot_headline_real.py only draws. Deterministic (sorted split, fixed face-walk).
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "stage4.h"
#include "tin_field.h"
#include "validate/error_metrics.h"

using namespace leadline;

namespace
{

// Deterministic k-fold split: soundings sorted by (x, y); every k-th goes to held-out, rest to input.
// Sorting makes the split independent of file order -> byte-reproducible.
struct Split
{
  std::vector<Sounding> input;
  std::vector<Sounding> heldOut;
};

Split splitSoundings(std::vector<Sounding> all, int k)
{
  std::sort(all.begin(), all.end(), [](const Sounding &a, const Sounding &b)
            { return a.pos.x != b.pos.x ? a.pos.x < b.pos.x : a.pos.y < b.pos.y; });
  Split s;
  int obs = 0; // fold-индекс по картографическим наблюдениям; support-опоры — всегда вход (095)
  for (const Sounding &snd : all)
  {
    if (snd.role == SoundingRole::NeatlineSupport)
    {
      s.input.push_back(snd); // опора триангуляции, не наблюдение -> никогда не held-out
      continue;
    }
    (obs++ % k == 0 ? s.heldOut : s.input).push_back(snd);
  }
  return s;
}

// Build a Stage-4 mesh from a chart whose soundings have already been reduced. Mirrors
// buildStage4Mesh's chart->mesh steps (cdt -> wall-depth -> tin -> dcel -> aniso) but keeps the
// chart's OWN walls (real ENC) instead of the synthetic analytic wall.
Stage4Mesh buildMeshFromChart(const SparseChart &chart)
{
  const Quantizer quant(chart.scale, chart.originX, chart.originY);
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel dcel = buildDcel(tin.ct);
  AnisoField af = buildAnisoField(tin, dcel, AnisoParams{});
  return Stage4Mesh{std::move(tin), std::move(dcel), std::move(af), quant, chart};
}

// Sample naive + geomorph at every held-out sounding inside the hull; truth = the sounding depth.
std::vector<HeldOutSample> sampleHeldOut(const Stage4Mesh &mesh, const WallField &wf,
                                         const std::vector<Sounding> &heldOut)
{
  std::vector<HeldOutSample> out;
  int hint = 0;
  for (const Sounding &s : heldOut)
  {
    const int f = locateFace(mesh.dcel, s.pos, hint);
    if (f < 0)
    {
      continue; // вне выпуклой оболочки урезанного чарта
    }
    hint = f;
    const double naive = baryDepth(mesh.tin, f, s.pos);
    const double geo = geomorphDepthAt(mesh, wf, f, s.pos);
    out.push_back(HeldOutSample{s.depth, naive, geo});
  }
  return out;
}

constexpr int kBands = 3;
const char *kBandName[kBands] = {"shallow", "mid", "deep"};

// Depth band of a held-out truth depth (по делу: мелководье/склон/глубина), thresholds in metres.
int bandOf(double truth)
{
  if (truth < 10.0)
  {
    return 0;
  }
  return truth < 30.0 ? 1 : 2;
}

void printReport(const std::vector<HeldOutSample> &all, int nHeldOut)
{
  const HeldOutReport g = heldOutReport(all);
  std::fprintf(stderr, "HEADLINE — Stage-4 geomorph vs naive P1 on REAL chart (held-out cross-validation):\n");
  std::fprintf(stderr, "held-out %d soundings, located %d (rest outside reduced hull)\n", nHeldOut, g.naive.n);
  std::fprintf(stderr, "%-9s %7s %10s %10s %10s\n", "band", "n", "rmse_naive", "rmse_geo", "reduct%");
  for (int b = 0; b < kBands; ++b)
  {
    std::vector<HeldOutSample> sub;
    for (const HeldOutSample &s : all)
    {
      if (bandOf(s.truth) == b)
      {
        sub.push_back(s);
      }
    }
    const HeldOutReport r = heldOutReport(sub);
    std::fprintf(stderr, "%-9s %7d %10.4f %10.4f %+10.2f\n", kBandName[b], r.naive.n, r.naive.rmse, r.geomorph.rmse,
                 r.reductionPct);
  }
  std::fprintf(stderr, "%-9s %7d %10.4f %10.4f %+10.2f\n", "global", g.naive.n, g.naive.rmse, g.geomorph.rmse,
               g.reductionPct);
}

// stdout for the plotter: one line per located held-out point (truth naive geo), plus a summary line.
void printScatter(const std::vector<HeldOutSample> &all)
{
  const HeldOutReport g = heldOutReport(all);
  std::printf("# SUMMARY n rmse_naive rmse_geo mae_naive mae_geo reduction_pct\n");
  std::printf("%d %.5f %.5f %.5f %.5f %.3f\n", g.naive.n, g.naive.rmse, g.geomorph.rmse, g.naive.meanAbs,
              g.geomorph.meanAbs, g.reductionPct);
  std::printf("# SCATTER truth naive geomorph\n");
  for (const HeldOutSample &s : all)
  {
    std::printf("%.4f %.4f %.4f\n", s.truth, s.naive, s.geomorph);
  }
}

} // namespace

int main(int argc, char **argv)
{
  const char *path = (argc > 1) ? argv[1] : "data/enc/US5CA13M.chart";
  const int k = (argc > 2) ? std::atoi(argv[2]) : 5; // 1/5 = 20% held-out

  SparseChart full = readChart(path);
  const int nSound = static_cast<int>(full.soundings.size());
  Split split = splitSoundings(full.soundings, k);
  std::fprintf(stderr, "chart=%s soundings=%d  input=%zu held-out=%zu (k=%d)\n", path, nSound, split.input.size(),
               split.heldOut.size(), k);

  SparseChart reduced = full;
  reduced.soundings = split.input;
  const Stage4Mesh mesh = buildMeshFromChart(reduced);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);

  const std::vector<HeldOutSample> samples = sampleHeldOut(mesh, wf, split.heldOut);
  printReport(samples, static_cast<int>(split.heldOut.size()));
  printScatter(samples);
  return 0;
}
