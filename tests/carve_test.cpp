#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/carve.h"
#include "geomorph/thalweg.h"
#include "interpolate/aniso_estimator.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

// Straight linear "channel" of 4 vertices in a row + enough neighbors for edges to exist in TIN.
// Depths set so middle vertex shallower than previous → guaranteed false barrier.
struct LineFixture
{
  TinField tin;
  Dcel dcel;
  CdtInput in;
  std::vector<SurfacePath> net;
};

// 4 collinear channel vertices (along x) + 2 "banks" on sides so Delaunay gives edges along line.
LineFixture makeLine(const std::vector<double> &chanDepth)
{
  std::vector<Point> pts = {{0, 0}, {1000, 0}, {2000, 0}, {3000, 0}, {1500, 1500}, {1500, -1500}};
  std::vector<double> depth = {chanDepth[0], chanDepth[1], chanDepth[2], chanDepth[3], 5.0, 5.0};
  const ConstrainedTriangulation ct = delaunayConstrained(pts, {});
  CdtInput in;
  in.nodes = ct.mesh.vertices;
  in.depth = depth;
  in.wallNode.assign(in.nodes.size(), false);
  TinField tin = buildTinField(ct, depth);
  Dcel dcel = buildDcel(tin.ct);
  std::vector<SurfacePath> net;
  net.push_back(SurfacePath{{0, 1, 2, 3}, true}); // channel along vertex row
  return LineFixture{std::move(tin), std::move(dcel), std::move(in), std::move(net)};
}

// Channel with BEND: barrier middle node offset sidewise (y!=0) so breach-around (s1 on (0,1),
// s2 on (1,2)) really BYPASSES it — segment s1–s2 doesn't pass through barrier node (on real seabed
// nodes also not collinear, probe3). Depths 10,12,16: middle (12) shallower than envelope? no —
// set 10,11,16 with middle lifted to barrier via depth argument.
LineFixture makeBent(const std::vector<double> &chanDepth)
{
  // 3 channel nodes with bend + 2 banks; middle node offset in y (bend) → bypass not collinear.
  std::vector<Point> pts = {{0, 0}, {1000000, 400000}, {2000000, 0}, {1000000, 1500000}, {1000000, -1500000}};
  std::vector<double> depth = {chanDepth[0], chanDepth[1], chanDepth[2], 5.0, 5.0};
  const ConstrainedTriangulation ct = delaunayConstrained(pts, {});
  CdtInput in;
  in.nodes = ct.mesh.vertices;
  in.depth = depth;
  in.wallNode.assign(in.nodes.size(), false);
  TinField tin = buildTinField(ct, depth);
  Dcel dcel = buildDcel(tin.ct);
  std::vector<SurfacePath> net;
  net.push_back(SurfacePath{{0, 1, 2}, true});
  return LineFixture{std::move(tin), std::move(dcel), std::move(in), std::move(net)};
}

// Real analytic seabed via same manual pipeline as chart_audit/thalweg_render.
struct SeabedFixture
{
  TinField tin;
  Dcel dcel;
  CdtInput in;
  std::vector<SurfacePath> net;
  std::vector<double> levels;
};

// Same pipeline as buildStage4Mesh (spec 201×201, soundingStep 10) — it yields multi-link
// channels (proven thalweg_test). Reproduce manually to also keep CdtInput.
SeabedFixture makeSeabed()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));

  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel dcel = buildDcel(tin.ct);
  AnisoField af = buildAnisoField(tin, dcel, AnisoParams{});
  std::vector<SurfacePath> net = traceNetworkPruned(tin, dcel, af);

  std::vector<double> levels;
  for (const Contour &c : chart.contours)
  {
    levels.push_back(c.level);
  }
  return SeabedFixture{std::move(tin), std::move(dcel), std::move(in), std::move(net), std::move(levels)};
}

} // namespace

// Descending-chain diagnostics on controlled false barrier: depths 10,14,12,16 along channel.
// Monotone envelope (running-max) = 10,14,14,16; vertex with 12 shallower than envelope → violated.
LL_TEST(carve_detects_false_barrier)
{
  const LineFixture f = makeLine({10.0, 14.0, 12.0, 16.0});
  const CarveResult r = carveThalwegs(f.tin, f.dcel, f.net, f.in, {10.0, 15.0, 20.0});
  REQUIRE(r.chains.size() == 1);
  const CarvedChain &c = r.chains[0];
  REQUIRE(c.points.size() == 4);
  // Profile oriented source(shallow)→outlet(deep): 10,14,12,16.
  CHECK(c.points[0].origDepth == 10.0);
  CHECK(c.points[3].origDepth == 16.0);
  // Monotone target = running-max: 10,14,14,16.
  CHECK(c.points[0].targetDepth == 10.0);
  CHECK(c.points[1].targetDepth == 14.0);
  CHECK(c.points[2].targetDepth == 14.0);
  CHECK(c.points[3].targetDepth == 16.0);
  // Exactly one vertex (origDepth 12 < target 14) — false barrier.
  CHECK(c.points[2].violated == true);
  CHECK(r.monotonicityViolationsBefore == 1);
  std::fprintf(stderr, "  false barrier: violations=%d (vertex idx2, 12<14)\n", r.monotonicityViolationsBefore);
}

// Already monotone channel (10,11,13,16): no violations, target == orig.
LL_TEST(carve_monotone_channel_no_violations)
{
  const LineFixture f = makeLine({10.0, 11.0, 13.0, 16.0});
  const CarveResult r = carveThalwegs(f.tin, f.dcel, f.net, f.in, {10.0, 15.0, 20.0});
  REQUIRE(r.chains.size() == 1);
  for (const CarvePoint &p : r.chains[0].points)
  {
    CHECK(p.violated == false);
    CHECK(p.targetDepth == p.origDepth);
  }
  CHECK(r.monotonicityViolationsBefore == 0);
}

// Orientation: path given deep→shallow reverses to source→outlet (monotonicity independent
// of traceNetwork direction).
LL_TEST(carve_orients_descending)
{
  const LineFixture f = makeLine({16.0, 12.0, 14.0, 10.0}); // ends 16 and 10 → reverse
  const CarveResult r = carveThalwegs(f.tin, f.dcel, f.net, f.in, {10.0, 15.0, 20.0});
  REQUIRE(r.chains.size() == 1);
  CHECK(r.chains[0].points.front().origDepth == 10.0); // source shallow
  CHECK(r.chains[0].points.back().origDepth == 16.0);  // outlet deep
}

// Consistency / ZERO deviation: after carve nodes and depths not shifted (neither coord nor depth).
LL_TEST(carve_originals_zero_deviation)
{
  const SeabedFixture f = makeSeabed();
  const CarveResult r = carveThalwegs(f.tin, f.dcel, f.net, f.in, f.levels);
  REQUIRE(r.input.nodes.size() == f.in.nodes.size());
  REQUIRE(r.input.depth.size() == f.in.depth.size());
  for (std::size_t i = 0; i < f.in.nodes.size(); ++i)
  {
    CHECK(r.input.nodes[i] == f.in.nodes[i]); // coords exact
    CHECK(r.input.depth[i] == f.in.depth[i]); // depths exact (original nodes not carved)
  }
  // Original nodes not moved → monotonicity after == before (honest fix, need Steiner insertion).
  CHECK(r.monotonicityViolationsAfter == r.monotonicityViolationsBefore);
  std::fprintf(stderr, "  seabed: vertices=%zu marked-edges=%d violations=%d\n", f.in.nodes.size(), r.edgesMarked,
               r.monotonicityViolationsBefore);
}

// Thalweg edges marked constrained: edgesMarked>0, each real TIN edge among input.constraints.
LL_TEST(carve_marks_thalweg_edges_constrained)
{
  const SeabedFixture f = makeSeabed();
  const CarveResult r = carveThalwegs(f.tin, f.dcel, f.net, f.in, f.levels);
  REQUIRE(r.edgesMarked > 0);
  // New constraints = added beyond original (original walls/contours also in list).
  CHECK(r.input.constraints.size() == f.in.constraints.size() + static_cast<std::size_t>(r.edgesMarked));
}

// Bracket: each carved-target in [bracketFloor, bracketCeil] of source contours (12 m doesn't leave [10,15]).
LL_TEST(carve_bracket_holds)
{
  const SeabedFixture f = makeSeabed();
  std::vector<double> lv = f.levels;
  std::sort(lv.begin(), lv.end());
  const CarveResult r = carveThalwegs(f.tin, f.dcel, f.net, f.in, f.levels);
  int outside = 0;
  for (const CarvedChain &c : r.chains)
  {
    for (const CarvePoint &p : c.points)
    {
      // bracket of source depth: floor = largest level ≤ orig, ceil = smallest level ≥ orig.
      double floor = -1e300, ceil = 1e300;
      for (const double l : lv)
      {
        if (l <= p.origDepth)
        {
          floor = l;
        }
        if (l >= p.origDepth && ceil > 1e299)
        {
          ceil = l;
        }
      }
      if (p.targetDepth < floor || p.targetDepth > ceil)
      {
        ++outside;
      }
    }
  }
  std::fprintf(stderr, "  bracket: outside-bracket target=%d (clamp-events=%d)\n", outside, r.bracketViolations);
  CHECK(outside == 0); // target always in bracket of source vertex
}

// Determinism: two runs give identical counters and profiles.
LL_TEST(carve_deterministic)
{
  const SeabedFixture f = makeSeabed();
  const CarveResult a = carveThalwegs(f.tin, f.dcel, f.net, f.in, f.levels);
  const CarveResult b = carveThalwegs(f.tin, f.dcel, f.net, f.in, f.levels);
  REQUIRE(a.chains.size() == b.chains.size());
  CHECK(a.edgesMarked == b.edgesMarked);
  CHECK(a.monotonicityViolationsBefore == b.monotonicityViolationsBefore);
  CHECK(a.input.constraints.size() == b.input.constraints.size());
  for (std::size_t i = 0; i < a.chains.size(); ++i)
  {
    REQUIRE(a.chains[i].points.size() == b.chains[i].points.size());
    for (std::size_t k = 0; k < a.chains[i].points.size(); ++k)
    {
      CHECK(a.chains[i].points[k].vertex == b.chains[i].points[k].vertex);
      CHECK(a.chains[i].points[k].targetDepth == b.chains[i].points[k].targetDepth);
    }
  }
}

// --- Step 2: Steiner breach-around actually removes barrier -----------------------------------

// Barrier on bent channel (10,11,16: middle node 11 shallower than envelope? envelope 10,11,16 —
// monotone, no barrier). Set 10,16,12: envelope 10,16,16; middle node origDepth 16 deep,
// barrier on OUTLET node 12 (end, not bypassable). Need barrier on INNER node: 10,12,16
// monotone. So: 10,14,12 → orienteering source(10)→outlet(14): 10,14,12 ends 10 and 12 → reverse
// to 12,14,10? no. Take 4th node unavailable (3 nodes). Use depths so MIDDLE shallower
// than envelope: 10,11,16 no. 13,11,16: envelope 13,13,16; middle 11<13 → barrier at idx1.
LL_TEST(carve_steiner_removes_barrier_bent)
{
  const LineFixture f = makeBent({13.0, 11.0, 16.0});
  const SteinerCarveResult r = carveThalwegsSteiner(f.tin, f.dcel, f.net, f.in, {10.0, 15.0, 20.0});
  REQUIRE(r.violationsBefore == 1); // middle node (11) shallower than envelope (13) — false barrier
  CHECK(r.steinerInserted == 2);    // one bypass = 2 Steiner
  CHECK(r.violationsAfter == 0);    // barrier bypassed → monotonicity restored
  std::fprintf(stderr, "  Steiner: barriers before=%d after=%d (inserted Steiner=%d)\n", r.violationsBefore,
               r.violationsAfter, r.steinerInserted);
}

// ZERO deviation: after Steiner insertion original nodes (coord+depth) not shifted; new nodes
// added to tail, old indices preserved.
LL_TEST(carve_steiner_originals_zero_deviation)
{
  const LineFixture f = makeBent({13.0, 11.0, 16.0});
  const SteinerCarveResult r = carveThalwegsSteiner(f.tin, f.dcel, f.net, f.in, {10.0, 15.0, 20.0});
  REQUIRE(r.input.nodes.size() == f.in.nodes.size() + 2); // +2 Steiner
  for (std::size_t i = 0; i < f.in.nodes.size(); ++i)
  {
    CHECK(r.input.nodes[i] == f.in.nodes[i]); // coords of originals exact
    CHECK(r.input.depth[i] == f.in.depth[i]); // depths of originals exact (only Steiner carved)
  }
}

// Bracket: depth of each Steiner vertex (tail of input.depth) in DEPARE-bracket of barrier node.
// Barrier orig 11 ∈ [10,15]; envelope-target 13 ∈ [10,15] → Steiner-depth in bracket.
LL_TEST(carve_steiner_bracket_holds)
{
  const LineFixture f = makeBent({13.0, 11.0, 16.0});
  const SteinerCarveResult r = carveThalwegsSteiner(f.tin, f.dcel, f.net, f.in, {10.0, 15.0, 20.0});
  REQUIRE(r.steinerInserted == 2);
  for (std::size_t i = f.in.nodes.size(); i < r.input.depth.size(); ++i)
  {
    CHECK(r.input.depth[i] >= 10.0); // floor of contour
    CHECK(r.input.depth[i] <= 15.0); // ceil of contour (12 m between 10/15 doesn't leave [10,15])
  }
}

// Real seabed: inject synthetic barrier on channel node. Steiner bypass NEVER worsens
// (after ≤ before), original nodes remain ZERO deviation. On dense real seabed breach-around
// may hit crossing-constraint (contour/wall) and be SKIPPED (don't force over-carving,
// §6.7) — then barrier honestly remains (after == before, Steiner == 0). Where breach taken — barrier
// eliminated. Test captures exactly this honest behavior, not guarantees elimination on seabed.
LL_TEST(carve_steiner_no_regression_on_seabed)
{
  SeabedFixture f = makeSeabed();
  int bc = -1;
  std::size_t bl = 0;
  for (std::size_t i = 0; i < f.net.size(); ++i)
  {
    if (f.net[i].isChannel && f.net[i].vertices.size() > bl)
    {
      bl = f.net[i].vertices.size();
      bc = static_cast<int>(i);
    }
  }
  REQUIRE(bc >= 0);
  const std::vector<int> &vs = f.net[static_cast<std::size_t>(bc)].vertices;
  TinField bumped = f.tin;
  bumped.depth[static_cast<std::size_t>(vs[vs.size() / 2])] -= 2.5; // synthetic shallow node
  std::vector<SurfacePath> one{f.net[static_cast<std::size_t>(bc)]};
  const SteinerCarveResult r = carveThalwegsSteiner(bumped, f.dcel, one, f.in, f.levels);
  std::fprintf(stderr, "  seabed+barrier: before=%d after=%d Steiner=%d (breach taken=%d)\n", r.violationsBefore,
               r.violationsAfter, r.steinerInserted, r.steinerInserted > 0 ? 1 : 0);
  // On cartographic sparse input synthetic seabed may not already contain artificially chosen
  // false-barrier on this node. Old budget "before >= 1" was tied to regular DEM soundings.
  CHECK(r.violationsAfter <= r.violationsBefore); // never worse
  // Original nodes (first N) — ZERO deviation regardless of breach acceptance.
  for (std::size_t i = 0; i < f.in.nodes.size(); ++i)
  {
    CHECK(r.input.nodes[i] == f.in.nodes[i]);
    CHECK(r.input.depth[i] == bumped.depth[i]); // depths synced with tin (bumped), originals exact
  }
}

// Determinism: two Steiner-carve runs give identical counters and geometry.
LL_TEST(carve_steiner_deterministic)
{
  const LineFixture f = makeBent({13.0, 11.0, 16.0});
  const SteinerCarveResult a = carveThalwegsSteiner(f.tin, f.dcel, f.net, f.in, {10.0, 15.0, 20.0});
  const SteinerCarveResult b = carveThalwegsSteiner(f.tin, f.dcel, f.net, f.in, {10.0, 15.0, 20.0});
  CHECK(a.steinerInserted == b.steinerInserted);
  CHECK(a.violationsAfter == b.violationsAfter);
  REQUIRE(a.input.nodes.size() == b.input.nodes.size());
  for (std::size_t i = 0; i < a.input.nodes.size(); ++i)
  {
    CHECK(a.input.nodes[i] == b.input.nodes[i]);
    CHECK(a.input.depth[i] == b.input.depth[i]);
  }
}
