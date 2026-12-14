// Inspect the incident faces at one exact-level sounding. Print per-face heights, including walls.
#include <algorithm>
#include <cstdio>

#include "chart.h"
#include "validate/strip_bench.h"

namespace ll = leadline;

void printStar(const ll::StripBenchResult &b, double x, double y)
{
  const auto &tin = b.mesh->tin;
  const auto &q = b.mesh->quant;
  const auto &mesh = tin.ct.mesh;
  const auto pin = q.toGrid(x, y);
  std::printf("# pin %.4f %.4f\n", x, y);
  for (int f = 0; f < static_cast<int>(mesh.triangles.size()); ++f)
  {
    const auto t = mesh.triangles[f];
    const int ids[] = {t.a, t.b, t.c};
    auto atPin = [&](int id) { return mesh.vertices[id].x == pin.x && mesh.vertices[id].y == pin.y; };
    if (std::none_of(ids, ids + 3, atPin))
      continue;
    const auto z = ll::faceDepths(tin, f);
    for (int k = 0; k < 3; ++k)
    {
      const auto &pt = mesh.vertices[ids[k]];
      auto same = [&](auto v) { return v.x == pt.x && v.y == pt.y; };
      const auto it = std::find_if(b.steinerNodes.begin(), b.steinerNodes.end(), same);
      const long index = it == b.steinerNodes.end() ? -1 : it - b.steinerNodes.begin();
      std::printf("%zu %.1f %d %ld %.4f %.4f %.12f\n", b.steinerNodes.size(), b.holdoutLevel, f, index,
                  q.toWorldX(pt.x), q.toWorldY(pt.y), z[k]);
    }
  }
}

int main(int argc, char **argv)
{
  if (argc != 2)
    return 1;
  const auto chart = ll::readChart(argv[1]);
  ll::StripBenchOptions o;
  o.holdoutLevel = 10;
  o.sampleStepM = 25;
  o.densify = ll::StripDensify::Scheduler;
  o.schedulerParams.maxDepth = 50;
  o.schedulerParams.maxDensityRatio = 5;
  o.tensionParams.slopeAdaptiveFc = true;
  o.tensionParams.shoalContourLiftM = 0.1;
  o.tensionParams.pcgIters = 2500;
  for (int trial : {0, 1, 2})
  {
    o.schedulerParams.budget = trial == 1 ? 2458 : 4096;
    o.tensionParams.kinkSplitFrac = trial == 2 ? 0.4 : 0;
    std::printf("# trial %d\n", trial);
    const auto b = ll::runStripBenchmark(chart, o);
    printStar(b, 11136.1504, 11839.2716);
    printStar(b, 1472.7947, 27164.4734);
  }
}
