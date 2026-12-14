// Factorial replay of the two automatic reach thresholds on the same chart.
#include <cstdio>

#include "chart.h"
#include "validate/strip_bench.h"

namespace ll = leadline;

double run(const ll::SparseChart &chart, double split, double reach, double step)
{
  ll::StripBenchOptions o;
  o.holdoutLevel = 10;
  o.sampleStepM = step;
  o.bracketReachM = reach;
  o.densify = ll::StripDensify::Scheduler;
  o.schedulerParams.maxDepth = 50;
  o.schedulerParams.maxDensityRatio = 5;
  o.tensionParams.slopeAdaptiveFc = true;
  o.tensionParams.shoalContourLiftM = 0.1;
  o.tensionParams.kinkSplitFrac = split;
  o.tensionParams.pcgIters = 2500;
  const auto b = ll::runStripBenchmark(chart, o);
  const auto &r = b.reconBracketed;
  const auto &f = b.refBracketed;
  std::printf("%.1f %.1f %.8f %d %.3f %.3f %d %.3f %.3f %.3f %.2f %.2f\n", step, split, b.bracketReachM, r.n, r.mean,
              r.p95, f.n, f.mean, f.p95, f.max, f.worstX, f.worstY);
  std::fflush(stdout);
  return b.bracketReachM;
}

int main(int argc, char **argv)
{
  if (argc != 2)
    return 1;
  auto chart = ll::readChart(argv[1]);
  std::puts("step split reach reconN reconMean reconP95 refN refMean refP95 refMax refWorstX refWorstY");
  const double wide = run(chart, 0, 0, 25);
  const double narrow = run(chart, 0.4, 0, 25);
  run(chart, 0, narrow, 25);
  run(chart, 0.4, wide, 25);
  run(chart, 0, wide, 10);
  run(chart, 0.4, wide, 10);
}
