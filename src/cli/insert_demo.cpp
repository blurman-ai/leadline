#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <vector>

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

constexpr double kInsertSliverDeg = 10.0;

// Minimum face angle (degrees) via atan2(|cross|,dot)—for marking remaining slivers.
double triMinAngleDeg(const leadline::Point &a, const leadline::Point &b, const leadline::Point &c)
{
  const auto ang = [](const leadline::Point &p, const leadline::Point &q, const leadline::Point &r)
  {
    const double ux = static_cast<double>(q.x - p.x), uy = static_cast<double>(q.y - p.y);
    const double vx = static_cast<double>(r.x - p.x), vy = static_cast<double>(r.y - p.y);
    return std::atan2(std::fabs(ux * vy - uy * vx), ux * vx + uy * vy) * 180.0 / 3.14159265358979323846;
  };
  return std::min({ang(a, b, c), ang(b, c, a), ang(c, a, b)});
}

constexpr double kFlatEps = 1e-3; // depth span < this = FLAT face (all vertices at same level)

// Sliver faces (min-angle < threshold) as [a,b,c,kind]. kind: 0 = FLAT (all 3 points at same level =
// honest invalid-flat, separate issue), 1 = with SPAN (isobath→isobath / isobath→sounding—target).
std::vector<std::array<int, 4>> collectSliverTris(const leadline::Triangulation &m, const std::vector<double> &depth)
{
  std::vector<std::array<int, 4>> out;
  for (const leadline::Triangle &t : m.triangles)
  {
    const std::size_t a = static_cast<std::size_t>(t.a), b = static_cast<std::size_t>(t.b);
    const std::size_t c = static_cast<std::size_t>(t.c);
    if (triMinAngleDeg(m.vertices[a], m.vertices[b], m.vertices[c]) >= kInsertSliverDeg)
    {
      continue;
    }
    const double span = std::max({depth[a], depth[b], depth[c]}) - std::min({depth[a], depth[b], depth[c]});
    out.push_back({t.a, t.b, t.c, span > kFlatEps ? 1 : 0});
  }
  return out;
}

// Count of depth-spanning slivers (kind==1) in collectSliverTris set—for headline before/after.
std::size_t spanCount(const std::vector<std::array<int, 4>> &v)
{
  return static_cast<std::size_t>(
      std::count_if(v.begin(), v.end(), [](const std::array<int, 4> &t) { return t[3] == 1; }));
}

// Layers of insert-demo: TIN before/after, augmented input, n0 original nodes, spanning slivers BEFORE, remaining
// slivers.
struct InsertDemo
{
  leadline::TinField before;
  leadline::TinField after;
  leadline::CdtInput aug;
  std::size_t n0;
  std::size_t spanBefore;
  std::vector<std::array<int, 4>> remaining; // [a,b,c,kind] kind 0=flat,1=with_span
};

// Chart → 079 collapse input needles → CDT (before) → 077 cluster-refinement (passes) → CDT (after).
InsertDemo buildInsertDemo(const leadline::SparseChart &chart, int passes)
{
  using namespace leadline;
  CdtInput in = collapseContourNeedles(cdtInputFromChart(chart)).input;
  ConstrainedTriangulation beforeCT = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(beforeCT), in);
  TinField before = buildTinField(beforeCT, in.depth);
  const std::size_t spanBefore = spanCount(collectSliverTris(before.ct.mesh, before.depth));
  const std::size_t n0 = in.nodes.size();
  CdtInput aug = refineSliverClustersIter(in, 10.0, 30.0, 0.05, passes);
  ConstrainedTriangulation afterCT = delaunayConstrained(aug.nodes, aug.constraints);
  resolveWallNodeDepth(buildDcel(afterCT), aug);
  TinField after = buildTinField(afterCT, aug.depth);
  std::vector<std::array<int, 4>> remaining = collectSliverTris(after.ct.mesh, after.depth);
  return InsertDemo{std::move(before), std::move(after), std::move(aug), n0, spanBefore, std::move(remaining)};
}

// Serializes three layers to insert_data.js: bbox, TIN before, inserted nodes [n0..], TIN after.
void writeInsertJs(const std::string &dir, const InsertDemo &d, const leadline::Quantizer &q)
{
  const std::array<double, 6> bb = bboxOf(d.after.ct.mesh.vertices, d.after.depth, q);
  std::ofstream o(dir + "/insert_data.js");
  o << "window.INSERT_DATA={\"bbox\":[";
  for (int i = 0; i < 6; ++i)
  {
    o << (i ? "," : "") << bb[static_cast<std::size_t>(i)];
  }
  o << "],";
  emitTinJson(o, "before", d.before.ct, d.before.depth, q);
  o << ",\"inserted\":[";
  for (std::size_t i = d.n0; i < d.aug.nodes.size(); ++i)
  {
    o << (i > d.n0 ? "," : "") << '[' << q.toWorldX(d.aug.nodes[i].x) << ',' << q.toWorldY(d.aug.nodes[i].y) << ','
      << d.aug.depth[i] << ']';
  }
  o << "],";
  emitTinJson(o, "after", d.after.ct, d.after.depth, q);
  o << ",\"remaining\":[";
  for (std::size_t i = 0; i < d.remaining.size(); ++i)
  {
    o << (i ? "," : "") << '[' << d.remaining[i][0] << ',' << d.remaining[i][1] << ',' << d.remaining[i][2] << ','
      << d.remaining[i][3] << ']';
  }
  o << "]}";
}

} // namespace

int cmdInsertDemo(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "insert-demo: usage: insert-demo <chart> <outdir> [passes=12]\n");
    return 2;
  }
  try
  {
    const int passes = (argc > 4) ? std::atoi(argv[4]) : 12;
    const leadline::SparseChart chart = leadline::readChart(argv[2]);
    const leadline::Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
    const InsertDemo d = buildInsertDemo(chart, passes);
    writeInsertJs(argv[3], d, q);
    std::printf("insert-demo: passes=%d nodes %zu→%zu spanning %zu→%zu (remaining %zu) -> %s\n", passes, d.n0,
                d.after.ct.mesh.vertices.size(), d.spanBefore, spanCount(d.remaining), d.remaining.size(), argv[3]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "insert-demo: %s\n", e.what());
    return 3;
  }
  return 0;
}

} // namespace leadline::cli
