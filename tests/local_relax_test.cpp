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
#include "chart_quantizer.h"
#include "chart_reader.h"
#include "densify.h"
#include "interpolate/insert_generators.h"
#include "interpolate/insert_scheduler.h"
#include "interpolate/local_relax.h"
#include "interpolate/local_relax_qp.h"
#include "interpolate/strip_common.h"
#include "predicates.h"
#include "test_harness.h"
#include "tin_build.h"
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

// ---------------------------------------------------------------------------------------------------
// #203 — linear precision of the relaxation stencil.
//
// The elastic is a weighted average of the 1-ring, so it reproduces a plane only if its weights satisfy
// sum_j w_j (p_j - p_i) = 0. On a uniform grid the inverse-distance weights do that by symmetry; on the
// irregular rings a real CDT produces they do not, and #201 measured the resulting shallow bias
// (15-41 m) pushing the GR4APP12 100 m contour ~1020 m off truth. Both cases below fail on 1/d weights.

namespace
{

// Deterministic irregular lattice: a jittered square grid, so the 1-rings are non-uniform by
// construction and no wall/land barrier interferes.
std::vector<Point> jitteredLattice(int n, int step)
{
  static const int kJitter[49] = {0,  17,  -23, 9,   -31, 4,  -14, 26,  -8,  12, 21,  -19, 6,  30,  -27, 2,  -11,
                                  15, -33, 8,   19,  -5,  29, -21, 13,  -27, 1,  24,  -16, 22, 7,   -9,  31, -2,
                                  18, -30, 5,   -20, 27,  -6, 11,  -25, 3,   20, -13, 6,   28, -18, 10};
  std::vector<Point> out;
  for (int j = 0; j < n; ++j)
  {
    for (int i = 0; i < n; ++i)
    {
      const int k = (j * n + i) % 49;
      out.push_back(Point{1000 + i * step + kJitter[k], 1000 + j * step + kJitter[(k + 23) % 49]});
    }
  }
  return out;
}

// A plane the relaxation must reproduce exactly: z = ax + by + c, in metres over grid metres.
double planeDepth(const Point &p) { return 0.031 * static_cast<double>(p.x) - 0.022 * static_cast<double>(p.y) + 47.0; }

// Free nodes strictly inside live faces, on the plane, so a linear-precision stencil has nothing to change.
std::vector<int> seedFreeNodesOnPlane(LiveCdt &mesh, int wanted)
{
  static const int kOffsets[9][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, -1}, {1, -1}, {-1, 1}};
  std::vector<int> created;
  TopologyChange change;
  for (int face = 0; face < mesh.faceCount() && static_cast<int>(created.size()) < wanted; ++face)
  {
    const Triangle t = mesh.face(face);
    const Point a = mesh.vertex(t.a);
    const Point b = mesh.vertex(t.b);
    const Point c = mesh.vertex(t.c);
    const Point centre{(a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3};
    for (const auto &off : kOffsets)
    {
      const Point q{centre.x + off[0], centre.y + off[1]};
      if (!strictlyInsideTriangle(a, b, c, q))
      {
        continue;
      }
      const int node = mesh.insert(q, planeDepth(q), face, change);
      if (node >= 0)
      {
        created.push_back(node);
        break;
      }
    }
  }
  return created;
}

} // namespace

// The stencil identity itself: on a barrier-free irregular ring the weights must annihilate every affine
// function. This is the property the relaxation loop depends on, checked without running a sweep.
LL_TEST(local_relax_stencil_is_linear_precise)
{
  CdtInput in;
  for (const Point &p : jitteredLattice(7, 100))
  {
    in.nodes.push_back(p);
    in.depth.push_back(planeDepth(p));
    in.wallNode.push_back(false);
  }
  LiveCdt mesh(in);
  const std::vector<int> free = seedFreeNodesOnPlane(mesh, 8);
  REQUIRE(!free.empty());
  const Quantizer q = metresQ();
  double worst = 0.0;
  int checked = 0;
  for (const int v : free)
  {
    const std::vector<VertexNeighbour> ring = mesh.vertexNeighbours(v, q.scaleX(), q.scaleY());
    if (ring.size() < 3)
    {
      continue;
    }
    const Point p = mesh.vertex(v);
    double mx = 0.0;
    double my = 0.0;
    for (const VertexNeighbour &nb : ring)
    {
      const Point w = mesh.vertex(nb.v);
      mx += nb.weight * static_cast<double>(w.x - p.x);
      my += nb.weight * static_cast<double>(w.y - p.y);
    }
    worst = std::max(worst, std::max(std::abs(mx), std::abs(my)));
    ++checked;
  }
  REQUIRE(checked > 0);
  std::fprintf(stderr, "  local_relax stencil linear precision: checked=%d worst=%.3e\n", checked, worst);
  CHECK(worst < 1e-9);
}

// The whole sweep on the plane: every free height stays where the plane put it, to machine precision.
LL_TEST(local_relax_keeps_an_affine_surface_unchanged)
{
  CdtInput in;
  for (const Point &p : jitteredLattice(9, 100))
  {
    in.nodes.push_back(p);
    in.depth.push_back(planeDepth(p));
    in.wallNode.push_back(false);
  }
  const int originals = static_cast<int>(in.nodes.size());
  LiveCdt mesh(in);
  const std::vector<int> free = seedFreeNodesOnPlane(mesh, 24);
  REQUIRE(!free.empty());
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(mesh.vertexCount()), true, -10000.0, 10000.0);
  const Quantizer q = metresQ();
  LocalRelaxer relaxer(mesh, q, brackets, originals);
  double worst = 0.0;
  for (const int seed : free)
  {
    const std::vector<double> before = depthsOf(mesh);
    CHECK(relaxer.relax(seed, LocalRelaxParams{400.0, 8}).calls == 1);
    for (const int v : free)
    {
      worst = std::max(worst, std::abs(mesh.depth(v) - before[static_cast<std::size_t>(v)]));
    }
  }
  std::fprintf(stderr, "  local_relax affine surface: free=%zu worst_shift=%.3e m\n", free.size(), worst);
  CHECK(worst < 1e-9);
}

// #203 opt-in tension keeps the same guarantee: the biharmonic term vanishes on an affine surface too
// (u = 0 and its own Laplacian = 0), so a plane is still a fixed point of the sweep with the term on.
LL_TEST(local_relax_tension_keeps_an_affine_surface_unchanged)
{
  CdtInput in;
  for (const Point &p : jitteredLattice(9, 100))
  {
    in.nodes.push_back(p);
    in.depth.push_back(planeDepth(p));
    in.wallNode.push_back(false);
  }
  const int originals = static_cast<int>(in.nodes.size());
  LiveCdt mesh(in);
  const std::vector<int> free = seedFreeNodesOnPlane(mesh, 24);
  REQUIRE(!free.empty());
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(mesh.vertexCount()), true, -10000.0, 10000.0);
  const Quantizer q = metresQ();
  LocalRelaxer relaxer(mesh, q, brackets, originals);
  double worst = 0.0;
  for (const int seed : free)
  {
    const std::vector<double> before = depthsOf(mesh);
    CHECK(relaxer.relax(seed, LocalRelaxParams{400.0, 8, 0.5}).calls == 1);
    for (const int v : free)
    {
      worst = std::max(worst, std::abs(mesh.depth(v) - before[static_cast<std::size_t>(v)]));
    }
  }
  std::fprintf(stderr, "  local_relax affine surface (tension 0.5): free=%zu worst_shift=%.3e m\n", free.size(), worst);
  CHECK(worst < 1e-9);
}

// The tension term must not amplify: a 10 m offset inside the ball shrinks and stays bounded over many
// sweeps (an unbounded 4th-order Jacobi would run away to the bracket edge within ~8 sweeps).
LL_TEST(local_relax_tension_is_stable_under_a_perturbation)
{
  CdtInput in;
  for (const Point &p : jitteredLattice(9, 100))
  {
    in.nodes.push_back(p);
    in.depth.push_back(planeDepth(p));
    in.wallNode.push_back(false);
  }
  const int originals = static_cast<int>(in.nodes.size());
  LiveCdt mesh(in);
  const std::vector<int> free = seedFreeNodesOnPlane(mesh, 24);
  REQUIRE(!free.empty());
  const int spike = free.front();
  REQUIRE(mesh.setDepth(spike, planeDepth(mesh.vertex(spike)) + 10.0));
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(mesh.vertexCount()), true, -10000.0, 10000.0);
  const Quantizer q = metresQ();
  LocalRelaxer relaxer(mesh, q, brackets, originals);
  const LocalRelaxStats stats = relaxer.relax(spike, LocalRelaxParams{400.0, 32, 0.5});
  const double offset = mesh.depth(spike) - planeDepth(mesh.vertex(spike));
  std::fprintf(stderr, "  local_relax tension perturbation: start=10.0 end=%.4f m written=%d clamps=%d\n", offset,
               stats.written, stats.clamped);
  CHECK(offset < 10.0);
  CHECK(std::abs(offset) < 10.0);
}

// ---------------------------------------------------------------------------------------------------
// #215 — opt-in local biharmonic ball solve.

namespace
{

// Smooth concave/convex curved strip profile over the synthetic grid; original nodes are given
// charted contours/depths fixed at this profile.
double curvedProfile(const Point &p)
{
  const double x = static_cast<double>(p.x - 1000) / 100.0;
  const double y = static_cast<double>(p.y - 1000) / 100.0;
  return 100.0 + 18.0 * std::sin(0.85 * x) + 12.0 * std::cos(0.65 * y) + 2.5 * x * x - 1.7 * y * y;
}

CdtInput curvedGridInput(int n, int step)
{
  CdtInput in = gridInput(n, step, 100.0);
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    in.depth[i] = curvedProfile(in.nodes[i]);
  }
  return in;
}

} // namespace

// The biharmonic energy uses linear-precise mean-value rows, so an affine plane is still a fixed point
// to machine precision.
LL_TEST(local_relax_biharmonic_keeps_an_affine_surface_unchanged)
{
  CdtInput in;
  for (const Point &p : jitteredLattice(9, 100))
  {
    in.nodes.push_back(p);
    in.depth.push_back(planeDepth(p));
    in.wallNode.push_back(false);
  }
  const int originals = static_cast<int>(in.nodes.size());
  LiveCdt mesh(in);
  const std::vector<int> free = seedFreeNodesOnPlane(mesh, 24);
  REQUIRE(!free.empty());
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(mesh.vertexCount()), true, -10000.0, 10000.0);
  const Quantizer q = metresQ();
  LocalRelaxer relaxer(mesh, q, brackets, originals);
  double worst = 0.0;
  for (const int seed : free)
  {
    const std::vector<double> before = depthsOf(mesh);
    CHECK(relaxer.relax(seed, LocalRelaxParams{400.0, 64, 0.0, true}).calls == 1);
    for (const int v : free)
    {
      worst = std::max(worst, std::abs(mesh.depth(v) - before[static_cast<std::size_t>(v)]));
    }
  }
  std::fprintf(stderr, "  local_relax affine surface (biharmonic): free=%zu worst_shift=%.3e m\n", free.size(), worst);
  CHECK(worst < 1e-9);
}

// A local perturbation must shrink and stay bounded under the biharmonic solve, not amplify.
LL_TEST(local_relax_biharmonic_is_stable_under_a_perturbation)
{
  CdtInput in;
  for (const Point &p : jitteredLattice(9, 100))
  {
    in.nodes.push_back(p);
    in.depth.push_back(planeDepth(p));
    in.wallNode.push_back(false);
  }
  const int originals = static_cast<int>(in.nodes.size());
  LiveCdt mesh(in);
  const std::vector<int> free = seedFreeNodesOnPlane(mesh, 24);
  REQUIRE(!free.empty());
  const int spike = free.front();
  REQUIRE(mesh.setDepth(spike, planeDepth(mesh.vertex(spike)) + 10.0));
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(mesh.vertexCount()), true, -10000.0, 10000.0);
  const Quantizer q = metresQ();
  LocalRelaxer relaxer(mesh, q, brackets, originals);
  const LocalRelaxStats stats = relaxer.relax(spike, LocalRelaxParams{400.0, 64, 0.0, true});
  const double offset = mesh.depth(spike) - planeDepth(mesh.vertex(spike));
  std::fprintf(stderr, "  local_relax biharmonic perturbation: start=10.0 end=%.4f m written=%d iters=%lld\n", offset,
               stats.written, stats.solverIters);
  CHECK(offset < 10.0);
  CHECK(std::abs(offset) < 10.0);
}

// Slope carry-over: on a curved strip with pinned charted depths, the harmonic sweep recovers only the
// local P1 average while the biharmonic ball solve uses the neighbour rows to match the smooth profile.
LL_TEST(local_relax_biharmonic_matches_a_smooth_strip_better_than_harmonic)
{
  const CdtInput in = curvedGridInput(7, 100);
  const int originals = static_cast<int>(in.nodes.size());
  LiveCdt harmonic(in);
  LiveCdt biharmonic(in);
  const std::vector<int> freeH = seedFreeNodes(harmonic, 12, 0.0);
  const std::vector<int> freeB = seedFreeNodes(biharmonic, 12, 0.0);
  REQUIRE(!freeH.empty());
  REQUIRE(freeH.size() == freeB.size());
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(harmonic.vertexCount()), true, -10000.0, 10000.0);
  const Quantizer q = metresQ();
  LocalRelaxer relaxH(harmonic, q, brackets, originals);
  LocalRelaxer relaxB(biharmonic, q, brackets, originals);
  CHECK(relaxH.relax(freeH.front(), LocalRelaxParams{1000.0, 200}).calls == 1);
  CHECK(relaxB.relax(freeB.front(), LocalRelaxParams{1000.0, 96, 0.0, true}).calls == 1);
  double errH = 0.0;
  double errB = 0.0;
  for (std::size_t i = 0; i < freeH.size(); ++i)
  {
    const double target = curvedProfile(harmonic.vertex(freeH[i]));
    const double dh = harmonic.depth(freeH[i]) - target;
    const double db = biharmonic.depth(freeB[i]) - target;
    errH += dh * dh;
    errB += db * db;
  }
  errH = std::sqrt(errH / static_cast<double>(freeH.size()));
  errB = std::sqrt(errB / static_cast<double>(freeB.size()));
  std::fprintf(stderr, "  local_relax curved strip: harmonic_rms=%.4f m biharmonic_rms=%.4f m (%zu free)\n", errH, errB,
               freeH.size());
  CHECK(errB < 0.6 * errH);
}

// ---------------------------------------------------------------------------------------------------
// #216 — In-loop local tensioned-biharmonic QP relaxer (cascadic Schwarz + cotangent M-matrix +
// spatially varying L_t(x) + Fritsch-Carlson contour slope targets + PDAS).

namespace
{

LocalRelaxParams qpParams(int kHops = 3, int maxFree = 128, double slopeWeight = 1.0)
{
  LocalRelaxParams p;
  p.sweeps = 40;
  p.biharmonicQp = true;
  p.kHops = kHops;
  p.maxFreeNodes = maxFree;
  p.slopeWeight = slopeWeight;
  return p;
}

// Smooth cubic profile across a 3.7 km strip (x in [0, 3700] m): slope at x=0 and x=3700 is non-zero
// and curved inside so harmonic averaging sags while biharmonic + slope target carries the slope.
double strip3700Profile(const Point &p)
{
  const double u = static_cast<double>(p.x - 1000) / 3700.0;
  const double v = static_cast<double>(p.y - 1000) / 3700.0;
  return 50.0 + 150.0 * u + 35.0 * std::sin(3.14159265358979323846 * u) + 6.0 * std::cos(2.0 * v);
}

} // namespace

// #216 test 1: Affine plane reproduction (<= 1e-13 m drift) with biharmonic QP + slope target + PDAS.
LL_TEST(local_relax_qp_reproduces_affine_plane_to_machine_precision)
{
  CdtInput in;
  for (const Point &p : jitteredLattice(9, 100))
  {
    in.nodes.push_back(p);
    in.depth.push_back(planeDepth(p));
    in.wallNode.push_back(false);
  }
  const int originals = static_cast<int>(in.nodes.size());
  LiveCdt mesh(in);
  const std::vector<int> free = seedFreeNodesOnPlane(mesh, 24);
  REQUIRE(!free.empty());
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(mesh.vertexCount()), true, -10000.0, 10000.0);
  LocalRelaxChartContext ctx;
  ctx.medianEdgeM = 100.0;
  ctx.smoothHaloOriginal.assign(static_cast<std::size_t>(originals), 1);
  ctx.slopeTarget.assign(static_cast<std::size_t>(originals), ContourSlopeTarget{true, 0.031, -0.022});
  const Quantizer q = metresQ();
  LocalRelaxer relaxer(mesh, q, brackets, originals, &ctx);
  double worst = 0.0;
  for (const int seed : free)
  {
    const std::vector<double> before = depthsOf(mesh);
    const LocalRelaxStats st = relaxer.relax(seed, qpParams(3, 128, 2.0));
    CHECK(st.calls == 1);
    for (const int v : free)
    {
      worst = std::max(worst, std::abs(mesh.depth(v) - before[static_cast<std::size_t>(v)]));
    }
  }
  std::fprintf(stderr, "  local_relax_qp affine plane: free=%zu worst_shift=%.3e m\n", free.size(), worst);
  CHECK(worst <= 1e-13);
}

// #216 test 2: 2D clamped-slope 3.7 km strip with k_hops = 3 coarse-to-fine insertion beats pure
// harmonic (#203) by > 50%.
LL_TEST(local_relax_qp_beats_harmonic_by_over_50pct_on_3700m_strip)
{
  CdtInput in = gridInput(7, 617, 0.0); // 6 * 617 = 3702 m span
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    in.depth[i] = strip3700Profile(in.nodes[i]);
  }
  const int originals = static_cast<int>(in.nodes.size());
  LiveCdt harmonic(in);
  LiveCdt qpMesh(in);
  const std::vector<int> freeH = seedFreeNodes(harmonic, 18, 125.0);
  const std::vector<int> freeQ = seedFreeNodes(qpMesh, 18, 125.0);
  REQUIRE(freeH.size() == freeQ.size());
  REQUIRE(freeH.size() >= 12);
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(harmonic.vertexCount()), true, 0.0, 500.0);
  LocalRelaxChartContext ctx;
  ctx.medianEdgeM = 617.0;
  ctx.smoothHaloOriginal.assign(static_cast<std::size_t>(originals), 1);
  ctx.slopeTarget.resize(static_cast<std::size_t>(originals));
  for (int v = 0; v < originals; ++v)
  {
    const double u = static_cast<double>(in.nodes[static_cast<std::size_t>(v)].x - 1000) / 3700.0;
    const double vy = static_cast<double>(in.nodes[static_cast<std::size_t>(v)].y - 1000) / 3700.0;
    const double gx = (150.0 + 35.0 * 3.14159265358979323846 * std::cos(3.14159265358979323846 * u)) / 3700.0;
    const double gy = (-12.0 * std::sin(2.0 * vy)) / 3700.0;
    ctx.slopeTarget[static_cast<std::size_t>(v)] = ContourSlopeTarget{true, gx, gy};
  }
  const Quantizer q = metresQ();
  LocalRelaxer relaxH(harmonic, q, brackets, originals);
  LocalRelaxer relaxQ(qpMesh, q, brackets, originals, &ctx);
  for (const int seed : freeH)
  {
    CHECK(relaxH.relax(seed, LocalRelaxParams{4000.0, 64}).calls == 1);
  }
  for (const int seed : freeQ)
  {
    CHECK(relaxQ.relax(seed, qpParams(3, 128, 1.0)).calls == 1);
  }
  double errH = 0.0;
  double errQ = 0.0;
  for (std::size_t i = 0; i < freeH.size(); ++i)
  {
    const double target = strip3700Profile(harmonic.vertex(freeH[i]));
    const double dh = harmonic.depth(freeH[i]) - target;
    const double dq = qpMesh.depth(freeQ[i]) - target;
    errH += dh * dh;
    errQ += dq * dq;
  }
  errH = std::sqrt(errH / static_cast<double>(freeH.size()));
  errQ = std::sqrt(errQ / static_cast<double>(freeQ.size()));
  std::fprintf(stderr, "  local_relax_qp 3.7km strip: harmonic_rms=%.4f m qp_rms=%.4f m (ratio=%.3f)\n", errH, errQ,
               errQ / errH);
  CHECK(errQ < 0.5 * errH);
}

// #216 test 3: Isolated z = L sounding in a flat patch produces 0 overshoot below L (0 closed L-rings)
// when local L_t -> 0 attenuation is active around the flat sounding pin.
LL_TEST(local_relax_qp_flat_sounding_attenuation_prevents_level_mark_ring)
{
  // Outer ring rises sharply (20 m -> 10 m) while the interior plateau sits at z = 10.0 m with a
  // central isolated sounding pin at z = 10.0 m. Without L_t -> 0 attenuation, biharmonic bending
  // overshoots below 10.0 m around the pin, creating a closed z = 10.0 m ring.
  CdtInput in = gridInput(7, 100, 10.0);
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    const int ix = (in.nodes[i].x - 1000) / 100;
    const int iy = (in.nodes[i].y - 1000) / 100;
    if (ix == 0 || ix == 6 || iy == 0 || iy == 6)
    {
      in.depth[i] = 22.0;
    }
  }
  const int originals = static_cast<int>(in.nodes.size());
  const Point centerPin{1300, 1300};
  LiveCdt mesh(in);
  const std::vector<int> free = seedFreeNodes(mesh, 20, 10.5);
  REQUIRE(free.size() >= 10);
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(mesh.vertexCount()), true, 5.0, 25.0);
  LocalRelaxChartContext ctx;
  ctx.medianEdgeM = 100.0;
  ctx.flatSoundings.push_back(FlatSoundingPin{centerPin.x, centerPin.y, 400.0});
  const Quantizer q = metresQ();
  LocalRelaxer relaxer(mesh, q, brackets, originals, &ctx);
  for (const int seed : free)
  {
    CHECK(relaxer.relax(seed, qpParams(3, 128, 0.0)).calls == 1);
  }
  double minNearPin = 1e9;
  int overshootNodes = 0;
  for (const int v : free)
  {
    const Point &pv = mesh.vertex(v);
    const double d = std::hypot(static_cast<double>(pv.x - centerPin.x), static_cast<double>(pv.y - centerPin.y));
    if (d <= 200.0)
    {
      minNearPin = std::min(minNearPin, mesh.depth(v));
      if (mesh.depth(v) < 10.0 - 1e-6)
      {
        ++overshootNodes;
      }
    }
  }
  std::fprintf(stderr, "  local_relax_qp flat sounding pin: min_near_pin=%.6f m overshoot_nodes=%d\n", minNearPin,
               overshootNodes);
  CHECK(overshootNodes == 0);
  CHECK(minNearPin >= 10.0 - 1e-6);
}

// #216 test 4: PDAS KKT optimality check on active box constraints (lambda >= -1e-6 on A_-,
// lambda <= 1e-6 on A_+, |lambda| <= 1e-6 on F).
LL_TEST(local_relax_qp_pdas_satisfies_kkt_conditions_on_active_bounds)
{
  CdtInput in = gridInput(7, 100, 20.0);
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    const int ix = (in.nodes[i].x - 1000) / 100;
    in.depth[i] = ix <= 2 ? 10.0 : 30.0; // forces both shallow and deep clamping against [16, 24]
  }
  const int originals = static_cast<int>(in.nodes.size());
  LiveCdt mesh(in);
  const std::vector<int> free = seedFreeNodes(mesh, 40, 20.0);
  REQUIRE(free.size() >= 24);
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(mesh.vertexCount()), true, 16.0, 24.0);
  LocalRelaxChartContext ctx;
  ctx.medianEdgeM = 100.0;
  const Quantizer q = metresQ();
  LocalRelaxer relaxer(mesh, q, brackets, originals, &ctx);
  LocalRelaxStats st;
  for (const int seed : free)
  {
    accumulateRelaxStats(st, relaxer.relax(seed, qpParams(3, 128, 0.0)));
  }
  std::fprintf(stderr, "  local_relax_qp PDAS KKT: pdas_iters=%lld cg_iters=%lld clamped=(lo:%d hi:%d) max_kkt=%.3e\n",
               st.pdasIters, st.solverIters, st.clampedLo, st.clampedHi, st.maxKktViolation);
  CHECK(st.calls == static_cast<int>(free.size()));
  CHECK(st.pdasIters >= 1);
  CHECK(st.clampedLo > 0);
  CHECK(st.clampedHi > 0);
  CHECK(st.maxKktViolation <= 1e-6);
  for (const int v : free)
  {
    CHECK(mesh.depth(v) >= 16.0);
    CHECK(mesh.depth(v) <= 24.0);
  }
}

// #232 lab slope-target modes: the chart context builds different side-speed magnitudes with the
// same direction; the default stays the steeper side (mode 0).
LL_TEST(local_relax_qp_slope_target_modes_keep_direction_and_scale_magnitude)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const CdtInput in = cdtInputFromChart(chart);
  const TinField baseTin = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  const Quantizer q = quantizerFromChart(chart);
  const std::vector<double> levels = strip_detail::ladderLevels(chart);
  const auto ctxOf = [&](int mode)
  { return buildLocalRelaxChartContext(in, baseTin, chart, q, LocalRelaxContextSpec(levels, mode)); };
  const LocalRelaxChartContext def = buildLocalRelaxChartContext(in, baseTin, chart, q, LocalRelaxContextSpec(levels));
  const LocalRelaxChartContext m0 = ctxOf(0);
  const LocalRelaxChartContext m1 = ctxOf(1);
  const LocalRelaxChartContext m2 = ctxOf(2);
  const LocalRelaxChartContext m3 = ctxOf(3);
  const LocalRelaxChartContext m4 = ctxOf(4);
  int valid = 0;
  bool ordered = true;
  bool sameDirection = true;
  for (std::size_t i = 0; i < m0.slopeTarget.size(); ++i)
  {
    CHECK(def.slopeTarget[i].valid == m0.slopeTarget[i].valid);
    const ContourSlopeTarget &a = m0.slopeTarget[i];
    if (!a.valid)
    {
      continue;
    }
    ++valid;
    const ContourSlopeTarget &b = m1.slopeTarget[i];
    const ContourSlopeTarget &c = m2.slopeTarget[i];
    const ContourSlopeTarget &d = m3.slopeTarget[i];
    const ContourSlopeTarget &e = m4.slopeTarget[i];
    CHECK(b.valid && c.valid && d.valid && e.valid);
    const double am = std::hypot(a.gx, a.gy), bm = std::hypot(b.gx, b.gy), cm = std::hypot(c.gx, c.gy);
    const double dm = std::hypot(d.gx, d.gy), em = std::hypot(e.gx, e.gy);
    const double tol = 1e-10 * std::max(am, 1.0);
    ordered = ordered && (cm <= bm + tol) && (bm <= em + tol) && (em <= dm + tol) && (dm <= am + tol);
    const auto aligned = [](const ContourSlopeTarget &u, const ContourSlopeTarget &v)
    {
      const double um = std::hypot(u.gx, u.gy), vm = std::hypot(v.gx, v.gy);
      const double cross = std::fabs(u.gx * v.gy - u.gy * v.gx);
      return um > 0.0 && vm > 0.0 && cross <= 1e-10 * um * vm && u.gx * v.gx + u.gy * v.gy > 0.0;
    };
    sameDirection = sameDirection && aligned(a, b) && aligned(a, c) && aligned(a, d) && aligned(a, e);
  }
  CHECK(valid > 10);
  CHECK(ordered);
  CHECK(sameDirection);
}

// #227: the QP slope-target projection toward a free neighbour is capped by the fed strip's secant
// corridor. Every lattice vertex carries a steep 0.5 m/m slope target while the chart's own profile is
// a 0.001 m/m plane. Uncapped, the opposing steep pulls ring the free nodes around that plane (7.1 to
// 15.1 m where the chart says 10.0 to 10.2 m); with the shallow-side corridor at 0.005 m/m they stay on
// the chart profile. Measured 2026-12-19: worst |z - zP1| 5.032 m uncapped, 0.107 m capped.
LL_TEST(local_relax_qp_slope_corridor_cap_bounds_target_projection)
{
  CdtInput in = gridInput(7, 100, 10.0); // 7x7 lattice, 100 m step, depth 10
  // make the lattice a slope: depth grows with y (deeper downward)
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    in.depth[i] = 10.0 + 0.001 * static_cast<double>(in.nodes[i].y - 1000);
  }
  const int originals = static_cast<int>(in.nodes.size());
  LiveCdt off(in);
  LiveCdt on(in);
  const std::vector<int> freeOff = seedFreeNodes(off, 10, 10.0);
  const std::vector<int> freeOn = seedFreeNodes(on, 10, 10.0);
  REQUIRE(freeOff.size() >= 6);
  LocalRelaxChartContext ctx;
  ctx.medianEdgeM = 100.0;
  ctx.smoothHaloOriginal.assign(static_cast<std::size_t>(originals), 1);
  ctx.slopeTarget.assign(static_cast<std::size_t>(originals), ContourSlopeTarget{true, 0.0, 0.5});
  // corridor caps: shallow side (index 0) = 0.005 m/m (a wide plain above); deep side = 1.0 m/m, above
  // the target's 0.5 m/m, so the deep-side pull is unchanged (infinity would mean "secant missing",
  // i.e. a ladder end, and fall back to the other side's cap)
  ctx.slopeCap.assign(static_cast<std::size_t>(originals), std::array<double, 2>{0.005, 1.0});
  const Quantizer q = metresQ();
  const std::vector<NodeBracket> brackets =
      uniformBrackets(static_cast<std::size_t>(off.vertexCount()), true, 0.0, 500.0);

  LocalRelaxParams pOff = qpParams(3, 64, 5.0);
  pOff.slopeCorridorCap = false;
  LocalRelaxer relaxOff(off, q, brackets, originals, &ctx);
  for (const int seed : freeOff)
  {
    (void)relaxOff.relax(seed, pOff);
  }

  LocalRelaxParams pOn = pOff;
  pOn.slopeCorridorCap = true;
  LocalRelaxer relaxOn(on, q, brackets, originals, &ctx);
  for (const int seed : freeOn)
  {
    (void)relaxOn.relax(seed, pOn);
  }

  REQUIRE(freeOff.size() == freeOn.size());
  // The chart's own profile is the plane the lattice samples: depth = 10 + 0.001 (y - 1000).
  double worstOff = 0.0;
  double worstOn = 0.0;
  for (std::size_t k = 0; k < freeOff.size(); ++k)
  {
    const double zP1 = 10.0 + 0.001 * static_cast<double>(off.vertex(freeOff[k]).y - 1000);
    worstOff = std::max(worstOff, std::abs(off.depth(freeOff[k]) - zP1));
    worstOn = std::max(worstOn, std::abs(on.depth(freeOn[k]) - zP1));
  }
  std::fprintf(stderr, "  local_relax_qp slope corridor cap: free=%zu worst_off=%.3f m worst_on=%.3f m\n",
               freeOff.size(), worstOff, worstOn);
  CHECK(worstOff > 2.0); // the steep target rings several metres around the chart profile
  CHECK(worstOn < 0.25); // the fed-strip corridor keeps the nodes on it
}
