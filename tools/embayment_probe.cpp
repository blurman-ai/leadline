// #119 embayment_probe: run the deterministic water-compartment geometry detector on one chart and
// write the stable v1 debug export. This is inspection tooling only; nothing is wired into product output.
//
// usage: embayment_probe --chart <file.chart> --out <compartments.txt>

#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>

#include "chart_reader.h"
#include "geomorph/embayment.h"

using namespace leadline;

int main(int argc, char **argv)
{
  std::string chartPath;
  std::string outPath;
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
    else
    {
      std::fprintf(stderr, "usage: %s --chart C --out A\n", argv[0]);
      return 2;
    }
  }
  if (chartPath.empty() || outPath.empty())
  {
    return 2;
  }
  const auto t0 = std::chrono::steady_clock::now();
  const SparseChart chart = readChart(chartPath);
  const WaterCompartmentSet result = detectWaterCompartments(chart);
  const auto t1 = std::chrono::steady_clock::now();
  std::ofstream out(outPath);
  writeWaterCompartments(out, result);
  const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
  std::fprintf(stderr, "TIMING total_ms=%.0f compartments=%zu coastChains=%d contourLines=%d rejectedCoastPairs=%d shallowCorridors=%d\n", ms,
               result.compartments.size(), result.coastChains, result.contourLines, result.rejectedCoastPairs, result.shallowCorridors);
  return 0;
}
