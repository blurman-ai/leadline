// CASE1 REAL-CHART CV (#123): how naive/geo/hss/case1 behave on REAL banks and pits (author steer
// 2026-07-12: channels/flats are separate tasks; verify banks & pits, on real charts). No dense
// truth on a real chart, so the eye is held-out CV (069 machinery): hold out every k-th cartographic
// sounding, rebuild the surface WITHOUT it, predict all four rules at its location, and CLASSIFY it
// by whether it pokes shallower (bank shoal) / deeper (pit) / consistent (slope) than the naive
// surface that missed it. Report per-class mean|err|. Deterministic; no plotting.
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "chart_io.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/sample.h"
#include "stage4.h"
#include "stage4_sampler.h"
#include "tin_field.h"
#include "truth_field.h"
#include "validate/error_metrics.h"
#include "validate/point_probe.h"

using namespace leadline;

namespace
{

// bank = held-out sounding shallower than the surface that missed it; pit = deeper; slope = within.
enum Feature
{
  kBank = 0,
  kPit = 1,
  kSlope = 2
};
constexpr double kFeatureMarginM = 0.5;

struct Acc
{
  int n = 0;
  std::array<double, 4> sumAbs{0.0, 0.0, 0.0, 0.0}; // naive, geo, hss, case1
};

int classify(double truth, double naive)
{
  if (truth < naive - kFeatureMarginM)
  {
    return kBank;
  }
  if (truth > naive + kFeatureMarginM)
  {
    return kPit;
  }
  return kSlope;
}

void printRow(const char *name, const Acc &a)
{
  if (a.n == 0)
  {
    std::printf("%-7s n=%6d | (none)\n", name, a.n);
    return;
  }
  const double inv = 1.0 / a.n;
  std::printf("%-7s n=%6d | naive %.4f  geo %.4f  hss %.4f  case1 %.4f\n", name, a.n, a.sumAbs[0] * inv,
              a.sumAbs[1] * inv, a.sumAbs[2] * inv, a.sumAbs[3] * inv);
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr, "usage: %s <chart> [foldK=5]\n", argv[0]);
    return 2;
  }
  const int foldK = argc > 2 ? std::atoi(argv[2]) : 5;

  const SparseChart full = readChart(argv[1]);
  const SoundingSplit split = splitSoundingsFold(full.soundings, foldK);
  SparseChart trainChart = full;
  trainChart.soundings = split.input; // rebuild the surface WITHOUT the held-out fold

  const Stage4Mesh mesh = buildMeshFromChart(trainChart);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  const LevelLines ll = buildLevelLines(mesh.chart);
  const TruthField dummy(GridSpec{1, 1, 0.0, 0.0, 1.0, 1.0}); // case1/predictions never read truth
  const ProbeEnv env{mesh, wf, ll, dummy};

  std::array<Acc, 3> byFeat{};
  int skipped = 0;
  int hint = 0;
  for (const Sounding &s : split.heldOut)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    const int f = locateFace(mesh.dcel, s.pos, hint);
    if (f < 0)
    {
      ++skipped;
      continue;
    }
    hint = f;
    const double naive = baryDepth(mesh.tin, f, s.pos);
    const double geo = geomorphDepthAt(mesh, wf, f, s.pos);
    const double hss = zByRule(env, ZRule::Hss, f, s.pos);
    const double c1 = zByRule(env, ZRule::Case1, f, s.pos);
    Acc &a = byFeat[static_cast<std::size_t>(classify(s.depth, naive))];
    ++a.n;
    a.sumAbs[0] += std::fabs(naive - s.depth);
    a.sumAbs[1] += std::fabs(geo - s.depth);
    a.sumAbs[2] += std::fabs(hss - s.depth);
    a.sumAbs[3] += std::fabs(c1 - s.depth);
  }

  std::printf("=== case1 real-chart CV: %s foldK=%d (held-out %zu, skipped %d) mean|err| m ===\n", argv[1], foldK,
              split.heldOut.size(), skipped);
  printRow("bank", byFeat[kBank]);
  printRow("pit", byFeat[kPit]);
  printRow("slope", byFeat[kSlope]);
  Acc all;
  for (const Acc &a : byFeat)
  {
    all.n += a.n;
    for (int i = 0; i < 4; ++i)
    {
      all.sumAbs[static_cast<std::size_t>(i)] += a.sumAbs[static_cast<std::size_t>(i)];
    }
  }
  printRow("ALL", all);
  return 0;
}
