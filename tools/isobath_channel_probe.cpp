// #255 isobath_channel_probe: list the water between isobaths of one level that run beside each other, with what the
// chart's depths say about it. Inspection only; nothing here reaches the product.
//
// usage: isobath_channel_probe --chart <file.chart> --out <pairs.txt>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>

#include "chart_reader.h"
#include "geomorph/isobath_channels.h"

using namespace leadline;

int main(int argc, char **argv)
{
  if (argc != 5 || std::strcmp(argv[1], "--chart") != 0 || std::strcmp(argv[3], "--out") != 0)
  {
    std::fprintf(stderr, "usage: %s --chart C --out A\n", argv[0]);
    return 2;
  }
  const SparseChart chart = readChart(argv[2]);
  const auto start = std::chrono::steady_clock::now();
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart);
  const std::chrono::duration<double, std::milli> spent = std::chrono::steady_clock::now() - start;
  std::ofstream out(argv[4]);
  writeIsobathPairs(out, pairs);
  std::fprintf(stderr, "TIMING detect_ms=%.0f pairs=%zu\n", spent.count(), pairs.size());
  return out ? 0 : 1;
}
