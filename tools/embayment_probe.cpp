// #119 embayment_probe: run the deterministic water-compartment geometry detector on one chart and
// write the stable v1 debug export. This is inspection tooling only; nothing is wired into product output.
//
// usage: embayment_probe --chart <file.chart> --out <compartments.txt>
//        [--shore-turn DEG] [--bank-flare DEG] [--branch-arc RATIO] [--fork-width RATIO] [--elongation RATIO]
// The optional values replace detector defaults for sensitivity runs; no chart has settings of its own.

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>

#include "chart_reader.h"
#include "geomorph/embayment.h"

using namespace leadline;

int main(int argc, char **argv)
{
  std::string chartPath;
  std::string outPath;
  WaterCompartmentParams params;
  const std::map<std::string, double *> overrides{{"--shore-turn", &params.minShoreTurnDeg},
                                                  {"--bank-flare", &params.maxBankFlareDeg},
                                                  {"--branch-arc", &params.minBranchArcRatio},
                                                  {"--fork-width", &params.minForkWidthRatio},
                                                  {"--elongation", &params.minPocketElongation}};
  for (int i = 1; i < argc; ++i)
  {
    const std::string key = argv[i];
    if (key == "--chart" && i + 1 < argc)
    {
      chartPath = argv[++i];
    }
    else if (key == "--out" && i + 1 < argc)
    {
      outPath = argv[++i];
    }
    else if (overrides.count(key) != 0 && i + 1 < argc)
    {
      *overrides.at(key) = std::strtod(argv[++i], nullptr);
    }
    else
    {
      std::fprintf(stderr,
                   "usage: %s --chart C --out A [--shore-turn D] [--bank-flare D] [--branch-arc R] [--fork-width R] "
                   "[--elongation R]\n",
                   argv[0]);
      return 2;
    }
  }
  if (chartPath.empty() || outPath.empty())
  {
    return 2;
  }
  const auto t0 = std::chrono::steady_clock::now();
  const SparseChart chart = readChart(chartPath);
  const WaterCompartmentSet result = detectWaterCompartments(chart, params);
  const auto t1 = std::chrono::steady_clock::now();
  std::ofstream out(outPath);
  writeWaterCompartments(out, result);
  const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
  std::fprintf(stderr,
               "TIMING total_ms=%.0f compartments=%zu coastChains=%d contourLines=%d rejectedCoastPairs=%d "
               "shallowCorridors=%d\n",
               ms, result.compartments.size(), result.coastChains, result.contourLines, result.rejectedCoastPairs,
               result.shallowCorridors);
  return 0;
}
