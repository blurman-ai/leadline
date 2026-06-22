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

  const CdtInput in1 = refineSliverConstraints(in, ct.mesh, 10.0);
  const ConstrainedTriangulation ct1 = delaunayConstrained(in1.nodes, in1.constraints);
  const int s1 = sliverCount(ct1.mesh, 10.0);

  std::printf("%s\n", argv[1]);
  std::printf("  щепок исходно=%d  граней=%zu\n", s0, ct.mesh.triangles.size());
  std::printf("  case1 контур-сплит: щепок=%d  (контурных длинных рёбер у щепок: узлов +%zu)  %s\n", s1,
              in1.nodes.size() - in.nodes.size(),
              s1 < s0 ? "ЛУЧШЕ (на реальных грубых контурах помогает!)"
                      : (s1 == s0 ? "no-op (нет контурных длинных рёбер)" : "хуже"));
  return 0;
}
