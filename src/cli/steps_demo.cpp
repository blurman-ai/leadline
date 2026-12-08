#include <array>
#include <cstdio>
#include <exception>
#include <fstream>
#include <string>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "cli/demo_tin_json.h"
#include "dcel.h"
#include "geomorph/sliver.h"
#include "preprocess/contour_collapse.h"
#include "quantizer.h"
#include "tin_field.h"

namespace leadline::cli
{
namespace
{

// Points inserted in one pass [prevN..), as JSON [[x,y,z]].
void emitPassPts(std::ofstream &o, std::size_t prevN, const leadline::CdtInput &next, const leadline::Quantizer &q)
{
  o << '[';
  for (std::size_t i = prevN; i < next.nodes.size(); ++i)
  {
    o << (i > prevN ? "," : "") << '[' << q.toWorldX(next.nodes[i].x) << ',' << q.toWorldY(next.nodes[i].y) << ','
      << next.depth[i] << ']';
  }
  o << ']';
}

// 6 passes of cluster-refinement; each pass → {pts:[inserted], tin:{nodes,edges after insert}}.
// TIN after pass confirms: point settled into fan and split it. Closes object.
void emitStepPasses(std::ofstream &o, leadline::CdtInput cur, const leadline::Quantizer &q)
{
  using namespace leadline;
  o << ",\"passes\":[";
  for (int pass = 0; pass < 6; ++pass)
  {
    const ConstrainedTriangulation ct = delaunayConstrained(cur.nodes, cur.constraints);
    const CdtInput next = refineSliverClusters(cur, ct.mesh, 10.0, 30.0, 0.05);
    const ConstrainedTriangulation nct = delaunayConstrained(next.nodes, next.constraints);
    o << (pass ? ",{" : "{") << "\"pts\":";
    emitPassPts(o, cur.nodes.size(), next, q);
    o << ',';
    emitTinJson(o, "tin", nct, next.depth, q);
    o << '}';
    cur = next;
  }
  o << "]}";
}

// chart → collapse → base CDT → steps_data.js (bbox + base TIN + 6 passes of points).
void writeStepsJs(const std::string &dir, const leadline::SparseChart &chart, const leadline::Quantizer &q)
{
  using namespace leadline;
  CdtInput cur = collapseContourNeedles(cdtInputFromChart(chart)).input;
  ConstrainedTriangulation baseCT = delaunayConstrained(cur.nodes, cur.constraints);
  resolveWallNodeDepth(buildDcel(baseCT), cur);
  const TinField base = buildTinField(baseCT, cur.depth);
  const std::array<double, 6> bb = bboxOf(base.ct.mesh.vertices, base.depth, q);
  std::ofstream o(dir + "/steps_data.js");
  o << "window.STEPS_DATA={\"bbox\":[";
  for (int i = 0; i < 6; ++i)
  {
    o << (i ? "," : "") << bb[static_cast<std::size_t>(i)];
  }
  o << "],";
  emitTinJson(o, "base", base.ct, base.depth, q);
  emitStepPasses(o, cur, q);
}

} // namespace

int cmdStepsDemo(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "steps-demo: usage: steps-demo <chart> <outdir>\n");
    return 2;
  }
  try
  {
    const leadline::SparseChart chart = leadline::readChart(argv[2]);
    const leadline::Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
    writeStepsJs(argv[3], chart, q);
    std::printf("steps-demo: 6 passes -> %s\n", argv[3]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "steps-demo: %s\n", e.what());
    return 3;
  }
  return 0;
}

} // namespace leadline::cli
