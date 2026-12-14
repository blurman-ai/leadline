// #200 — local relaxation inside the insertion loop (BRIEF §1.1 step 3).
//
// Two layers. The mechanism runs on a hand-built grid mesh, where the neighbourhood of one insertion is
// known by construction, so "only the neighbourhood moved", "originals pinned", "bracket respected" and
// "repeat is byte-identical" are forced facts rather than observations. The scheduler layer runs on the
// real ENC fixture: the chart prefix stays exact, every free node keeps its bracket, and the surface
// carries the loop's own heights (no global solve).

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "chart_reader.h"
#include "densify.h"
#include "interpolate/insert_generators.h"
#include "interpolate/insert_scheduler.h"
#include "interpolate/local_relax.h"
#include "predicates.h"
#include "test_harness.h"
#include "validate/isobath_invariants.h"

#ifndef LEADLINE_FIXTURES_DIR
#define LEADLINE_FIXTURES_DIR "tests/fixtures"
#endif

using namespace leadline;

namespace
{

// A square grid of chart vertices at one depth: every face is a triangle of the batch CDT, so an
// insertion's neighbourhood is a known set of cells.
CdtInput gridInput(int n, int step, double depth)
{
  CdtInput in;
  for (int j = 0; j < n; ++j)
  {
    for (int i = 0; i < n; ++i)
    {
      in.nodes.push_back(Point{1000 + i * step, 1000 + j * step});
      in.depth.push_back(depth);
      in.wallNode.push_back(false);
    }
  }
  return in;
}

// A point strictly inside a live face: the centroid when it is an interior integer point.
bool centroidSpot(const LiveCdt &mesh, int face, Point &out)
{
  const Triangle t = mesh.face(face);
  const Point a = mesh.vertex(t.a);
  const Point b = mesh.vertex(t.b);
  const Point c = mesh.vertex(t.c);
  const Point q{(a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3};
  if (!strictlyInsideTriangle(a, b, c, q))
  {
    return false;
  }
  out = q;
  return true;
}

// Fill the mesh with free nodes on a plane of `depth`, so the sweeps have something to settle.
std::vector<int> seedFreeNodes(LiveCdt &mesh, int wanted, double depth)
{
  std::vector<int> created;
  TopologyChange change;
  for (int face = 0; face < mesh.faceCount() && static_cast<int>(created.size()) < wanted; ++face)
  {
    Point q{};
    if (!centroidSpot(mesh, face, q))
    {
      continue;
    }
    const int node = mesh.insert(q, depth, face, change);
    if (node >= 0)
    {
      created.push_back(node);
    }
  }
  return created;
}

std::vector<NodeBracket> uniformBrackets(std::size_t count, bool ok, double lo, double hi)
{
  std::vector<NodeBracket> out(count, NodeBracket{ok, lo, hi});
  return out;
}

std::vector<double> depthsOf(const LiveCdt &mesh)
{
  std::vector<double> out;
  out.reserve(static_cast<std::size_t>(mesh.vertexCount()));
  for (int v = 0; v < mesh.vertexCount(); ++v)
  {
    out.push_back(mesh.depth(v));
  }
  return out;
}

double distanceTo(const LiveCdt &mesh, int a, int b)
{
  const Point pa = mesh.vertex(a);
  const Point pb = mesh.vertex(b);
  const double dx = static_cast<double>(pa.x - pb.x);
  const double dy = static_cast<double>(pa.y - pb.y);
  return std::sqrt(dx * dx + dy * dy);
}

// Identity quantizer: the hand-built grid below is in grid units that are world metres.
Quantizer metresQ() { return Quantizer(1.0, 0.0, 0.0); }

// One prepared mesh plus the identity of the free node the relaxation is centred on.
struct RelaxCase
{
  LiveCdt mesh;
  int seed = -1;
  int originalCount = 0;
};

RelaxCase preparedCase(double freeDepth)
{
  CdtInput in = gridInput(7, 100, 20.0);
  const int originals = static_cast<int>(in.nodes.size());
  LiveCdt mesh(in);
  const std::vector<int> free = seedFreeNodes(mesh, 4, freeDepth);
  return RelaxCase{std::move(mesh), free.front(), originals};
}

} // namespace

// The chart prefix is pinned by the mesh itself: a relaxation can never write an original vertex.
LL_TEST(local_relax_never_moves_original_vertices)
{
  RelaxCase c = preparedCase(30.0);
  REQUIRE(c.seed >= c.originalCount);
  const std::vector<double> before = depthsOf(c.mesh);
  CHECK(!c.mesh.setDepth(0, 5.0));
  CHECK(c.mesh.depth(0) == before[0]);
  const std::vector<NodeBracket> brackets = uniformBrackets(before.size(), true, 0.0, 100.0);
  const Quantizer q = metresQ();
  LocalRelaxer relaxer(c.mesh, q, brackets, c.originalCount);
  CHECK(relaxer.relax(c.seed, LocalRelaxParams{250.0, 3}).calls == 1);
  const std::vector<double> after = depthsOf(c.mesh);
  for (int v = 0; v < c.originalCount; ++v)
  {
    CHECK(after[static_cast<std::size_t>(v)] == before[static_cast<std::size_t>(v)]);
  }
}

// The elastic pulls a raised free node down toward its neighbours; nothing farther than the relaxation
// length moves at all, so "relaxation length in metres" is a real bound on the change.
LL_TEST(local_relax_settles_free_heights_only_inside_the_ball)
{
  RelaxCase c = preparedCase(35.0);
  const std::vector<double> before = depthsOf(c.mesh);
  const std::vector<NodeBracket> brackets = uniformBrackets(before.size(), true, 0.0, 100.0);
  const double radius = 150.0;
  const Quantizer q = metresQ();
  LocalRelaxer relaxer(c.mesh, q, brackets, c.originalCount);
  const LocalRelaxStats stats = relaxer.relax(c.seed, LocalRelaxParams{radius, 4});
  const std::vector<double> after = depthsOf(c.mesh);
  CHECK(stats.calls == 1);
  CHECK(stats.written > 0);
  CHECK(after[static_cast<std::size_t>(c.seed)] < before[static_cast<std::size_t>(c.seed)]);
  CHECK(after[static_cast<std::size_t>(c.seed)] > 20.0); // a sweep averages, it does not snap to a neighbour
  for (int v = 0; v < c.mesh.vertexCount(); ++v)
  {
    const bool inside = distanceTo(c.mesh, c.seed, v) <= radius;
    if (!inside)
    {
      CHECK(after[static_cast<std::size_t>(v)] == before[static_cast<std::size_t>(v)]);
    }
  }
}

// A settled height never leaves its chart bracket: an elastic asking for 20 m inside [24, 26] stops at 24.
LL_TEST(local_relax_clamps_every_height_into_its_chart_bracket)
{
  RelaxCase c = preparedCase(35.0);
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(c.mesh.vertexCount()), true, 24.0, 26.0);
  const Quantizer q = metresQ();
  LocalRelaxer relaxer(c.mesh, q, brackets, c.originalCount);
  const LocalRelaxStats stats = relaxer.relax(c.seed, LocalRelaxParams{250.0, 6});
  CHECK(stats.written > 0);
  CHECK(stats.clamped > 0);
  for (int v = c.originalCount; v < c.mesh.vertexCount(); ++v)
  {
    CHECK(c.mesh.depth(v) >= 24.0);
    CHECK(c.mesh.depth(v) <= 26.0);
  }
  CHECK(c.mesh.depth(c.seed) == 24.0);
}

// A free node without a chart bracket holds its proposal height: no relaxation writes an unbracketed node.
LL_TEST(local_relax_holds_unbracketed_nodes)
{
  RelaxCase c = preparedCase(35.0);
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(c.mesh.vertexCount()), false, 0.0, 0.0);
  const std::vector<double> before = depthsOf(c.mesh);
  const Quantizer q = metresQ();
  LocalRelaxer relaxer(c.mesh, q, brackets, c.originalCount);
  const LocalRelaxStats stats = relaxer.relax(c.seed, LocalRelaxParams{250.0, 4});
  CHECK(stats.written == 0);
  CHECK(stats.noBracket > 0);
  CHECK(depthsOf(c.mesh) == before);
}

// The relaxation length is metres, not grid units (task 133 grids are not metres): on a millimetre grid the
// same 100 m mesh must yield the same neighbourhood as on a metre grid. A grid-unit radius collapses the
// ball to the seed alone, which is exactly the defect this test would have caught.
LL_TEST(local_relax_radius_is_metres_on_a_fine_grid)
{
  CdtInput in = gridInput(7, 100000, 20.0); // 100 m spacing expressed on a mm grid (scale 1000)
  const int originals = static_cast<int>(in.nodes.size());
  LiveCdt mesh(in);
  const std::vector<int> free = seedFreeNodes(mesh, 2, 35.0);
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(mesh.vertexCount()), true, 0.0, 100.0);
  const Quantizer mm(1000.0, 0.0, 0.0);
  LocalRelaxer relaxer(mesh, mm, brackets, originals);
  const LocalRelaxStats stats = relaxer.relax(free.front(), LocalRelaxParams{250.0, 3});
  CHECK(stats.ballMax > 1);
  CHECK(stats.written > 0);
  for (int v = 0; v < originals; ++v)
  {
    CHECK(mesh.depth(v) == 20.0);
  }
}

// The same insertion sequence relaxes to the same numbers: fixed vertex order, synchronous sweeps and
// coordinate-ordered stencils, no clock or hash order.
LL_TEST(local_relax_is_deterministic)
{
  RelaxCase a = preparedCase(33.0);
  RelaxCase b = preparedCase(33.0);
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(a.mesh.vertexCount()), true, 0.0, 100.0);
  const Quantizer q = metresQ();
  LocalRelaxer relaxerA(a.mesh, q, brackets, a.originalCount);
  LocalRelaxer relaxerB(b.mesh, q, brackets, b.originalCount);
  const LocalRelaxStats ra = relaxerA.relax(a.seed, LocalRelaxParams{250.0, 5});
  const LocalRelaxStats rb = relaxerB.relax(b.seed, LocalRelaxParams{250.0, 5});
  CHECK(ra.written == rb.written);
  CHECK(depthsOf(a.mesh) == depthsOf(b.mesh));
  CHECK(a.mesh.vertex(0).x == b.mesh.vertex(0).x);
}

// Scheduler layer on the real ENC fixture: the loop writes heights, every free node stays inside its
// bracket, the chart prefix stays bit-exact, and a repeat run is byte-identical.
LL_TEST(insert_scheduler_local_relax_keeps_brackets_and_determinism)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const CdtInput in = cdtInputFromChart(chart);
  SchedulerParams params;
  params.budget = 120;
  params.localRelax = true;
  const auto runOnce = [&](const SchedulerParams &p)
  {
    const ChartEvidence evidence(chart, in, p);
    InsertScheduler sched(in, evidence.sources(), chart, p);
    sched.run();
    return CanonicalSurface{sched.tin(), sched.input(), sched.originalNodeCount(), sched.stats(), {}, sched.audit()};
  };
  const CanonicalSurface a = runOnce(params);
  const CanonicalSurface b = runOnce(params);
  REQUIRE(a.stats.inserted > 50);
  CHECK(a.stats.relax.calls == a.stats.inserted);
  CHECK(a.stats.relax.written > 0);
  CHECK(a.input.nodes == b.input.nodes);
  CHECK(a.input.depth == b.input.depth);
  CHECK(std::equal(in.nodes.begin(), in.nodes.end(), a.input.nodes.begin()));
  CHECK(std::equal(in.depth.begin(), in.depth.end(), a.input.depth.begin()));
  SchedulerParams off = params;
  off.localRelax = false;
  const CanonicalSurface still = runOnce(off);
  CHECK(still.stats.relax.calls == 0);
  CHECK(still.stats.relax.written == 0);
}

// The bracket that the loop relaxed under is the one the scheduler recorded, and the settled depth is
// inside it — checked on the scheduler's own node brackets, not on a rebuilt mesh.
LL_TEST(insert_scheduler_local_relax_respects_recorded_brackets)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const CdtInput in = cdtInputFromChart(chart);
  SchedulerParams params;
  params.budget = 120;
  params.localRelax = true;
  const ChartEvidence evidence(chart, in, params);
  InsertScheduler sched(in, evidence.sources(), chart, params);
  sched.run();
  const std::vector<NodeBracket> &brackets = sched.nodeBrackets();
  const CdtInput out = sched.input();
  int checked = 0;
  for (std::size_t v = static_cast<std::size_t>(sched.originalNodeCount()); v < out.depth.size(); ++v)
  {
    REQUIRE(v < brackets.size());
    CHECK(brackets[v].ok);
    CHECK(out.depth[v] >= brackets[v].lo);
    CHECK(out.depth[v] <= brackets[v].hi);
    ++checked;
  }
  CHECK(checked > 50);
}

// Product entry point with the flag: the surface carries the loop's own heights (no global solve) and
// the isobath invariants still hold.
LL_TEST(local_relax_canonical_surface_has_no_global_solve_and_keeps_isobath_invariants)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  SurfaceParams params;
  params.scheduler.budget = 120;
  params.scheduler.localRelax = true;
  const CanonicalSurface loop = buildCanonicalSurface(chart, params.scheduler);
  const SurfaceBuild built = buildSurface(chart, surface::SurfaceMethod::Canonical, params);
  REQUIRE(built.originalNodeCount == loop.originalNodeCount);
  CHECK(built.input.depth == loop.input.depth); // free heights are the scheduler's, untouched by a solve
  CHECK(built.detail.find("local-relax") != std::string::npos);
  const std::vector<double> levels = densifiedLevels(chart, params.densify);
  const std::vector<IsoLevel> isos =
      densifyAdaptive(built.tin, chart.scaleX, params.densify, levels, landFaceMask(built.tin, chart));
  const IsobathInvariantStats iso = checkIsobathInvariants(built.tin, chart, isos);
  CHECK(iso.danglingInteriorEnds == 0);
  CHECK(iso.isobathOnLand == 0);
}
