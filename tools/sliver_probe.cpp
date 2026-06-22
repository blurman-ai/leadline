// Probe щепок на РЕАЛЬНОМ чарте: исходный sliverCount vs после case-1 (контур-сплит, grid-safe) vs case-2
// (внутренний midpoint, опровергнут). Скептик-замер «помогает ли контур-сплит на грубых реальных контурах».
#include <cstdio>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "geomorph/sliver.h"

using namespace leadline;

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr, "usage: sliver_probe <sparse.chart>\n");
    return 2;
  }
  const SparseChart chart = readChart(argv[1]);
  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  const int s0 = sliverCount(ct.mesh, 10.0);

  std::printf("%s\n", argv[1]);
  std::printf("  щепок исходно=%d  граней=%zu\n", s0, ct.mesh.triangles.size());
  for (const int k : {3, 4})
  {
    const CdtInput inf = refineSliverFans(in, ct.mesh, 10.0, k);
    const ConstrainedTriangulation ctf = delaunayConstrained(inf.nodes, inf.constraints);
    const int sf = sliverCount(ctf.mesh, 10.0);
    std::printf("  ФЭН-центр k=%d: щепок=%d (%.0f%%)  узлов +%zu  %s\n", k, sf, 100.0 * sf / s0,
                inf.nodes.size() - in.nodes.size(), sf < s0 ? "ЛУЧШЕ" : "хуже");
  }
  return 0;
}
