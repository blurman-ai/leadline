// Probe of slivers on ANALYTIC seabed (as in test): sweep (k, margin, passes) for grid-safe fan refinement.
// Goal — drive sliver count to zero via iteration + tuning, without violating invariants (integer points, offset
// from fixed edges > 0, originals unchanged). Prints table: final-slivers and inserted-points per combo.
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <map>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_ops.h"
#include "geomorph/sliver.h"
#include "quantizer.h"
#include "seabed.h"
#include "seabed_sampling.h"

using namespace leadline;

namespace
{

CdtInput buildAnalyticInput()
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));
  return cdtInputFromChart(chart);
}

int sliversOf(const CdtInput &in)
{
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return sliverCount(ct.mesh, 10.0);
}

void log(const char *fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  std::vfprintf(stderr, fmt, ap);
  va_end(ap);
  std::fflush(stderr);
}

} // namespace

int main()
{
  const CdtInput in = buildAnalyticInput();
  const int s0 = sliversOf(in);
  log("ANALYTIC SEABED: initial slivers=%d, nodes=%zu\n\n", s0, in.nodes.size());

  // 1) Iterate at baseline (k=3, margin=0.15): slivers per pass.
  log("=== ITERATION k=3 margin=0.15 (per pass) ===\n");
  {
    CdtInput cur = in;
    for (int pass = 1; pass <= 12; ++pass)
    {
      const ConstrainedTriangulation ct = delaunayConstrained(cur.nodes, cur.constraints);
      CdtInput next = refineSliverFans(cur, ct.mesh, 10.0, 3, 0.15);
      const bool fixed = next.nodes.size() == cur.nodes.size();
      cur = std::move(next);
      log("  pass %d: slivers=%d (+%zu)%s\n", pass, sliversOf(cur), cur.nodes.size() - in.nodes.size(),
          fixed ? "  <-- fixed-point" : "");
      if (fixed)
      {
        break;
      }
    }
  }

  // 2) Sweep (k, margin) iteratively to fixed-point. k=2 diverges → limit passes.
  log("\n=== SWEEP (k, margin) iteratively ===\n");
  log("  %-4s %-7s %-8s %-9s %-7s\n", "k", "margin", "final", "inserted", "%%of");
  for (const int k : {2, 3, 4})
  {
    const int passes = (k == 2) ? 6 : 30;
    for (const double m : {0.02, 0.05, 0.08, 0.10, 0.15})
    {
      const CdtInput out = refineSliverFansIter(in, 10.0, k, m, passes);
      const int s = sliversOf(out);
      log("  %-4d %-7.2f %-8d %-9zu %.0f%%\n", k, m, s, out.nodes.size() - in.nodes.size(), 100.0 * s / s0);
    }
  }

  // 3) FLOOR: from residual slivers (k=3 m=0.05, converged) how many TOUCH constrained-edge (contour/wall)?
  // This explains floor: their margin-guard forbids insertion (zone/Z at fixed edges unstable).
  log("\n=== FLOOR: residual slivers vs constrained-edges (k=3 m=0.05) ===\n");
  {
    const CdtInput out = refineSliverFansIter(in, 10.0, 3, 0.05, 30);
    const ConstrainedTriangulation ct = delaunayConstrained(out.nodes, out.constraints);
    std::map<std::pair<int, int>, int> cmap;
    for (int i = 0; i < static_cast<int>(out.constraints.size()); ++i)
    {
      const ConstraintSegment &c = out.constraints[static_cast<std::size_t>(i)];
      cmap[{std::min(c.u, c.v), std::max(c.u, c.v)}] = i;
    }
    int total = 0;
    int touchCon = 0;
    for (const Triangle &t : ct.mesh.triangles)
    {
      const auto &v = ct.mesh.vertices;
      const Point &a = v[std::size_t(t.a)], &b = v[std::size_t(t.b)], &c = v[std::size_t(t.c)];
      Triangulation one;
      one.vertices = {a, b, c};
      one.triangles = {{0, 1, 2}};
      if (sliverCount(one, 10.0) == 0)
      {
        continue;
      }
      ++total;
      const auto con = [&](int u, int w) { return cmap.count({std::min(u, w), std::max(u, w)}) > 0; };
      if (con(t.a, t.b) || con(t.b, t.c) || con(t.c, t.a))
      {
        ++touchCon;
      }
    }
    log("  residual slivers=%d, of them TOUCH constrained-edge=%d (%.0f%%), interior=%d\n", total, touchCon,
        100.0 * touchCon / total, total - touchCon);
  }

  // 3b) SKEPTIC over FLOOR: combine fan-center + refineSliverConstraints (Ruppert segment-split contours,
  // grid-safe). Hypothesis: "floor" — artifact that fan-center doesn't touch constrained-edges, split does
  // legally (point ON contour, Z=level). If combo breaks floor → v2-Shewchuk NOT needed for these 77%.
  log("\n=== COMBO: fan-center + split contours iteratively (k=3 m=0.05) ===\n");
  {
    CdtInput cur = in;
    int last = s0;
    for (int pass = 1; pass <= 30; ++pass)
    {
      const ConstrainedTriangulation c1 = delaunayConstrained(cur.nodes, cur.constraints);
      CdtInput a = refineSliverFans(cur, c1.mesh, 10.0, 3, 0.05);
      const ConstrainedTriangulation c2 = delaunayConstrained(a.nodes, a.constraints);
      CdtInput b = refineSliverConstraints(a, c2.mesh, 10.0);
      if (b.nodes.size() == cur.nodes.size())
      {
        log("  fixed-point at pass %d\n", pass);
        break;
      }
      cur = std::move(b);
      last = sliversOf(cur);
      if (pass % 3 == 0 || pass <= 3)
      {
        log("  pass %d: slivers=%d (+%zu nodes)\n", pass, last, cur.nodes.size() - in.nodes.size());
      }
    }
    log("  COMBO TOTAL: slivers=%d (%.0f%% of %d), nodes +%zu\n", last, 100.0 * last / s0, s0,
        cur.nodes.size() - in.nodes.size());
  }

  // 4) SKEPTIC: originals unchanged? no added point lies at original node coordinate?
  log("\n=== SKEPTIC: invariants of winning config k=3 m=0.05 ===\n");
  {
    const CdtInput out = refineSliverFansIter(in, 10.0, 3, 0.05, 30);
    bool origOk = out.nodes.size() >= in.nodes.size();
    for (std::size_t i = 0; i < in.nodes.size() && origOk; ++i)
    {
      origOk = out.nodes[i] == in.nodes[i] && out.depth[i] == in.depth[i];
    }
    bool dup = false;
    for (std::size_t i = in.nodes.size(); i < out.nodes.size(); ++i)
    {
      for (std::size_t j = 0; j < i && !dup; ++j)
      {
        dup = out.nodes[i] == out.nodes[j];
      }
    }
    log("  originals 0..%zu unchanged: %s; added=%zu; coordinate dups: %s\n", in.nodes.size() - 1,
        origOk ? "YES" : "NO!!", out.nodes.size() - in.nodes.size(), dup ? "YES!!" : "no");
  }
  return 0;
}
