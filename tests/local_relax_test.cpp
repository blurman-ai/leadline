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
  relaxH.relax(freeH.front(), LocalRelaxParams{1000.0, 200});
  relaxB.relax(freeB.front(), LocalRelaxParams{1000.0, 96, 0.0, true});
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
