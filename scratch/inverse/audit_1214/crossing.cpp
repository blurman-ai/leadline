// Counterfactual on a frozen solved mesh. Change only one inserted height, never a chart vertex.
#include <algorithm>
#include <cstdio>

#include "contour_tin.h"
#include "validate/strip_bench.h"

namespace ll = leadline;

void measure(const ll::Stage4Mesh &m, double height)
{
  const auto pin = m.quant.toGrid(11136.1504, 11839.2716);
  int count = 0;
  for (const auto &s : ll::contourLevel(m.tin, 10).segs)
  {
    const auto &mesh = m.tin.ct.mesh;
    const auto &t = mesh.triangles.at(s.face);
    for (int i : {t.a, t.b, t.c})
      if (mesh.vertices[i].x == pin.x && mesh.vertices[i].y == pin.y)
        ++count;
  }
  std::printf("z=%.12f segments_in_pin_star=%d\n", height, count);
}

int main(int argc, char **argv)
{
  if (argc != 2)
    return 1;
  ll::StripBenchOptions o;
  o.holdoutLevel = 10;
  o.sampleStepM = 25;
  o.densify = ll::StripDensify::Scheduler;
  o.schedulerParams.maxDepth = 50;
  o.schedulerParams.maxDensityRatio = 5;
  o.schedulerParams.budget = 4094;
  o.tensionParams.slopeAdaptiveFc = true;
  o.tensionParams.shoalContourLiftM = 0.1;
  o.tensionParams.pcgIters = 2500;
  auto b = ll::runStripBenchmark(ll::readChart(argv[1]), o);
  auto &m = b.mesh.value();
  const auto target = m.quant.toGrid(10824.8907, 12627.0053);
  auto match = [&](const auto &v) { return v.x == target.x && v.y == target.y; };
  if (!match(b.steinerNodes.at(4093)))
    return 2;
  const auto &v = m.tin.ct.mesh.vertices;
  double &z = m.tin.depth.at(std::find_if(v.begin(), v.end(), match) - v.begin());
  measure(m, z);
  for (double probe : {9.99, 10.0, 10.01, (10 + 10 + 10.2) / 3})
  {
    z = probe;
    measure(m, z);
  }
}
