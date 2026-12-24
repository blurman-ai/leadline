// #118 expected_thalweg_probe: the lines of the product output `<out>.iso.thalwegs` without building the surface.
//
// usage: expected_thalweg_probe --chart <file.chart> --out <lines.txt>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>

#include "chart_reader.h"
#include "geomorph/expected_thalweg.h"
#include "geomorph/isobath_channels.h"
#include "stage4.h"

using namespace leadline;

int main(int argc, char **argv)
{
  if (argc != 5 || std::strcmp(argv[1], "--chart") != 0 || std::strcmp(argv[3], "--out") != 0)
  {
    std::fprintf(stderr, "usage: %s --chart C --out A\n", argv[0]);
    return 2;
  }
  const SparseChart chart = readChart(argv[2]);
  const TinField base = buildMeshFromChart(chart).tin;
  IsobathPairParams params;
  params.channelsOnly = true;
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart, params);
  const auto start = std::chrono::steady_clock::now();
  const std::vector<ThalwegLine> lines = findThalwegs(chart, base, pairs);
  const std::chrono::duration<double, std::milli> spent = std::chrono::steady_clock::now() - start;
  int count[3] = {0, 0, 0};
  int joined = 0;
  for (const ThalwegLine &l : lines)
  {
    ++count[static_cast<int>(l.rank)];
    joined += l.joins >= 0 ? 1 : 0;
  }
  std::ofstream out(argv[4]);
  writeThalwegs(out, chart, lines);
  std::printf("THALWEGS channel %d main %d branch %d joined %d ms %.0f\n", count[0], count[1], count[2], joined,
              spent.count());
  return out ? 0 : 1;
}
