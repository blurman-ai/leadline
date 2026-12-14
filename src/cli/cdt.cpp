#include "cdt.h"

#include <cstdio>
#include <exception>

#include "cdt_input.h"
#include "chart_reader.h"
#include "cli/tin_export.h"

namespace leadline::cli
{

int cmdCdt(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "cdt: usage: cdt <chart> <out.tin>\n");
    return 2;
  }
  const leadline::SparseChart chart = leadline::readChart(argv[2]);
  const leadline::CdtInput in = leadline::cdtInputFromChart(chart);
  try
  {
    const leadline::ConstrainedTriangulation ct = leadline::delaunayConstrained(in.nodes, in.constraints);
    writeTin(argv[3], ct.mesh, in.depth, ct.constrained, chart);
    std::printf("cdt: %zu nodes, %zu constraints -> %zu triangles, %zu constrained edges, wrote %s\n", in.nodes.size(),
                in.constraints.size(), ct.mesh.triangles.size(), ct.constrained.size(), argv[3]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "cdt: %s\n", e.what());
    return 3;
  }
  return 0;
}

} // namespace leadline::cli
