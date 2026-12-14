#include <cstdio>

#include "densify.h"
#include "validate/strip_bench.h"

int main(int argc, char **argv)
{
  if (argc != 2)
    return 1;
  const auto held = leadline::holdOutLevel(leadline::readChart(argv[1]), 10);
  const auto &c = held.chart;
  leadline::SchedulerParams params;
  params.maxDepth = 50;
  params.maxDensityRatio = 5;
  params.budget = 4093;
  const auto a = leadline::buildCanonicalSurface(c, params);
  ++params.budget;
  const auto b = leadline::buildCanonicalSurface(c, params);
  const auto n = a.input.nodes.size();
  if (b.input.nodes.size() != n + 1 || n != static_cast<size_t>(a.originalNodeCount) + 4093)
    return 2;
  for (size_t i = 0; i < n; ++i)
    if (a.input.nodes[i].x != b.input.nodes[i].x || a.input.nodes[i].y != b.input.nodes[i].y ||
        a.input.depth[i] != b.input.depth[i])
      return 3;
  const auto &v = b.input.nodes.back();
  const leadline::Quantizer q(c.scaleX, c.scaleY, c.originX, c.originY);
  std::printf("identical input xyz prefix=%zu added=(%.4f,%.4f) initial_z=%.12f\n", n, q.toWorldX(v.x), q.toWorldY(v.y),
              b.input.depth.back());
}
