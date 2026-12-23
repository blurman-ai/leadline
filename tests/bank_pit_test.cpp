#include <cmath>
#include <cstdio>
#include <vector>

#include "cdt.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/bank_pit.h"
#include "geomorph/contour_loop.h"
#include "seabed.h"
#include "seabed_fixture.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "test_harness.h"
#include "tin_build.h"

using namespace leadline;

namespace
{
// Mini-TIN: flat triangle ABC (z=5) + neighbor ABD with apex D deeper (z=7) → bank.
TinField flatFixture(double dDepth)
{
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {500, 1000}, {500, -1000}};
  t.triangles = {{0, 1, 2}, {1, 0, 3}}; // ABC and BAD share edge AB
  return buildTinField(ConstrainedTriangulation{std::move(t), {}}, {5.0, 5.0, 5.0, dDepth});
}
} // namespace

// Manual fixture: flat face in DEEP surroundings → bank; in SHALLOW → pit (inlet→outlet).
LL_TEST(bank_pit_classifies_flat_fixture)
{
  const TinField bankTin = flatFixture(7.0); // surroundings deeper → bank
  const std::vector<FlatFeature> bank = detectFlatFeatures(bankTin, buildDcel(bankTin.ct));
  REQUIRE(bank.size() == 1);
  CHECK(bank[0].face == 0);
  CHECK(bank[0].level == 5.0);
  CHECK(bank[0].isBank); // surroundings (D=7) deeper than level (5) → bank
  CHECK(bank[0].amp > 1.99 && bank[0].amp < 2.01);

  const TinField pitTin = flatFixture(3.0); // surroundings shallower → pit
  const std::vector<FlatFeature> pit = detectFlatFeatures(pitTin, buildDcel(pitTin.ct));
  REQUIRE(pit.size() == 1);
  CHECK(!pit[0].isBank); // surroundings (D=3) shallower than level (5) → pit
}

// Bank lift with shoal-bias: shallow sounding inside → dome lifts centroid toward it, corners exact.
LL_TEST(bank_lift_domes_to_shoal_sounding)
{
  const TinField tin = flatFixture(7.0); // ABC flat z=5, neighbor D=7 → bank
  SparseChart chart;
  chart.contours = {Contour{5.0, {}}};                // level 5 isobath (PST artifact tolerable)
  chart.soundings = {Sounding{Point{500, 300}, 3.0}}; // shallow (3<5) near centroid (500,333)
  const std::vector<BankLift> lifts = detectBankLifts(tin, buildDcel(tin.ct), chart);
  REQUIRE(lifts.size() == 1);
  CHECK(lifts[0].isBank);
  CHECK(lifts[0].target == 3.0); // shoal-bias: shallowest sounding, not average

  const std::vector<Point> &V = tin.ct.mesh.vertices;
  // centroid → toward target (3); corners → exactly level (5)
  const Point cen{(V[0].x + V[1].x + V[2].x) / 3, (V[0].y + V[1].y + V[2].y) / 3};
  CHECK(std::fabs(bankDomeAt(tin, lifts[0], cen) - 3.0) < 0.05);  // ≈target (integer centroid imprecise)
  CHECK(std::fabs(bankDomeAt(tin, lifts[0], V[0]) - 5.0) < 1e-9); // corner A
  CHECK(std::fabs(bankDomeAt(tin, lifts[0], V[1]) - 5.0) < 1e-9); // corner B
  // no sounding → don't lift (don't fabricate)
  const std::vector<BankLift> none = detectBankLifts(tin, buildDcel(tin.ct), SparseChart{});
  CHECK(none.empty());
}

// Shoal-bias (042 C, core): among MULTIPLE visible local soundings bank target = SHALLOWEST, NOT
// nearest and NOT average (Calder-Mayer 2003 / IHO S-44 — safe shoal must not be cut). Scatter
// deliberately chosen so nearest sounding to centroid is NOT shallowest: "distance" criterion
// would pick 4.0, "average" would give ~3.0; shoal-bias must return shallowest 2.0.
LL_TEST(bank_lift_target_is_shallowest_not_nearest)
{
  const TinField tin = flatFixture(7.0); // ABC z=5 bank, centroid ≈(500,333)
  const Dcel dcel = buildDcel(tin.ct);
  SparseChart chart;
  chart.contours = {Contour{5.0, {}}};
  // three shallow soundings, all local and visible; NEAREST (4.0) is NOT shallowest
  chart.soundings = {
      Sounding{Point{500, 333}, 4.0}, // closest to centroid, but NOT shallowest
      Sounding{Point{500, 600}, 3.0}, //
      Sounding{Point{450, 500}, 2.0}, // SHALLOWEST (farther than nearest) — shoal-bias target
  };
  const std::vector<BankLift> lifts = detectBankLifts(tin, dcel, chart);
  REQUIRE(lifts.size() == 1);
  CHECK(lifts[0].isBank);
  const double nearest = 4.0;
  const double mean = (4.0 + 3.0 + 2.0) / 3.0;
  std::fprintf(stderr, "  shoal-bias bank: nearest=%.1f mean=%.2f shoal-bias=%.1f (level=5)\n", nearest, mean,
               lifts[0].target);
  CHECK(lifts[0].target == 2.0); // shallowest, not nearest(4.0) and not mean(3.0)

  // Symmetry for pit: target = DEEPEST of visible local, not nearest
  const TinField pitTin = flatFixture(3.0); // surroundings shallower → pit (level 5)
  SparseChart pitChart;
  pitChart.contours = {Contour{5.0, {}}};
  pitChart.soundings = {
      Sounding{Point{500, 333}, 6.0}, // nearest, but NOT deepest
      Sounding{Point{450, 500}, 8.0}, // DEEPEST — shoal-bias (least-depth symmetry)
  };
  const std::vector<BankLift> pitLifts = detectBankLifts(pitTin, buildDcel(pitTin.ct), pitChart);
  REQUIRE(pitLifts.size() == 1);
  CHECK(!pitLifts[0].isBank);
  CHECK(pitLifts[0].target == 8.0); // deepest, not nearest(6.0)
}

// Region-level extremum query (#251): shoal-bias among visible soundings, ring containment of
// the anchor, neatline support excluded. The outside shoal must not win an inside query.
LL_TEST(bank_extremum_query_ring_and_neatline)
{
  SparseChart chart;
  chart.soundings = {
      Sounding{Point{500, 500}, 3.0},                                // inside ring, shallow
      Sounding{Point{100, 100}, 2.0},                                // outside ring, shallower
      Sounding{Point{500, 400}, 1.0, SoundingRole::NeatlineSupport}, // inside, but not an observation
      Sounding{Point{550, 550}, 15.0},                               // inside ring, deep
  };
  const std::vector<Point> ring = {Point{400, 400}, Point{600, 400}, Point{600, 600}, Point{400, 600}};
  ExtremumQuery bank;
  bank.seed = Point{500, 500};
  bank.level = 10.0;
  bank.isBank = true;
  bank.radius = 1000.0;
  ExtremumQuery pit = bank;
  pit.isBank = false;

  std::vector<ExtremumQuery> free{bank, pit};
  const std::vector<int> freeHits = visibleExtremumSoundings(chart, free);
  REQUIRE(freeHits.size() == 2);
  CHECK(freeHits[0] == 1); // outside 2.0 beats inside 3.0; neatline 1.0 is not an observation
  CHECK(freeHits[1] == 3); // deepest visible

  bank.ring = &ring;
  pit.ring = &ring;
  std::vector<ExtremumQuery> bounded{bank, pit};
  const std::vector<int> boundedHits = visibleExtremumSoundings(chart, bounded);
  REQUIRE(boundedHits.size() == 2);
  CHECK(boundedHits[0] == 0); // inside shallowest, outside excluded by the ring
  CHECK(boundedHits[1] == 3);
}

// Core B4: contour-wall between face and sounding blocks line-of-sight → sounding NOT visible → no
// lift. Remove wall — same sounding visible → lift toward it. (059 B4 / monotone strip.)
LL_TEST(bank_lift_blocked_by_contour_visibility)
{
  const TinField tin = flatFixture(7.0); // ABC z=5 bank, vertices y∈[0,1000]
  const Dcel dcel = buildDcel(tin.ct);
  const Sounding shoal{Point{500, 1400}, 3.0}; // shallow (3<5), LOCAL (within kLocalRadius·edge)

  Contour wall;
  wall.level = 4.0;
  wall.segments = {Segment{Point{-10000, 1100}, Point{10000, 1100}}}; // wall between face and sounding
  SparseChart blocked;
  blocked.soundings = {shoal};
  blocked.contours = {Contour{5.0, {}}, wall};        // level-5 isobath + wall
  CHECK(detectBankLifts(tin, dcel, blocked).empty()); // blocked by contour → not visible

  SparseChart clear;
  clear.soundings = {shoal};
  clear.contours = {Contour{5.0, {}}};
  const std::vector<BankLift> lifts = detectBankLifts(tin, dcel, clear);
  REQUIRE(lifts.size() == 1);
  CHECK(lifts[0].target == 3.0); // no wall visible → lift toward it
}

// Fix 067: flat face without LOCAL sounding — NOT a bank, even if distant sounding IS visible.
LL_TEST(bank_lift_requires_local_sounding)
{
  const TinField tin = flatFixture(7.0); // ABC z=5 bank, maxEdge≈1118 (cap = 3·maxEdge)
  const Dcel dcel = buildDcel(tin.ct);
  SparseChart chart;
  chart.contours = {Contour{5.0, {}}};
  chart.soundings = {Sounding{Point{500, 9000}, 3.0}}; // shallow, VISIBLE, but far (>3·edge) → not bank
  CHECK(detectBankLifts(tin, dcel, chart).empty());
  chart.soundings = {Sounding{Point{500, 1500}, 3.0}}; // same sounding LOCAL → bank
  REQUIRE(detectBankLifts(tin, dcel, chart).size() == 1);
}

// Bank footprint (042 C/D "connect reasonable vertices"): visible vertices of own contour. On analytic
// seabed isobaths are OPEN (no closed banks, JOURNEY 23) → footprint ≈ nearly entire contour, NOT local arc.
// Documents: region-localization by contour topology requires REAL closed isobath (060). JOURNEY 30.
LL_TEST(bank_footprint_overconnects_on_open_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(spec).mesh;
  const std::vector<BankLift> lifts = detectBankLifts(mesh.tin, mesh.dcel, mesh.chart);
  std::size_t sumFp = 0;
  for (const BankLift &l : lifts)
  {
    sumFp += bankFootprint(mesh.tin, mesh.chart, l.face, l.level).size();
  }
  std::size_t maxLevelVerts = 0;
  for (const Contour &c : mesh.chart.contours)
  {
    maxLevelVerts = c.segments.size() > maxLevelVerts ? c.segments.size() : maxLevelVerts;
  }
  const double avg = lifts.empty() ? 0.0 : static_cast<double>(sumFp) / static_cast<double>(lifts.size());
  std::fprintf(stderr, "  footprint(open contour): banks=%zu avg=%.1f vs verts/level≈%zu (≈%.0f%%)\n", lifts.size(),
               avg, maxLevelVerts, maxLevelVerts ? 100.0 * avg / static_cast<double>(maxLevelVerts) : 0);
  REQUIRE(!lifts.empty());
  CHECK(avg > 0.3 * static_cast<double>(maxLevelVerts)); // NOT local: open isobath → huge footprint
}

// Measure region-lift premise on real seabed: connected components of flat faces (DCEL adjacency,
// same level). Isolated singletons vs connected banks from multiple faces — basis of 042 C/D.
LL_TEST(bank_flat_components_on_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(spec).mesh;
  const std::vector<FlatFeature> flats = detectFlatFeatures(mesh.tin, mesh.dcel);
  const std::size_t nf = mesh.tin.ct.mesh.triangles.size();
  std::vector<double> levelOf(nf, -1.0);
  std::vector<char> isFlat(nf, 0);
  for (const FlatFeature &f : flats)
  {
    isFlat[static_cast<std::size_t>(f.face)] = 1;
    levelOf[static_cast<std::size_t>(f.face)] = f.level;
  }
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  std::vector<int> comp(nf, -1);
  std::vector<int> sizes;
  for (const FlatFeature &f : flats)
  {
    if (comp[static_cast<std::size_t>(f.face)] >= 0)
    {
      continue;
    }
    std::vector<int> stack{f.face};
    comp[static_cast<std::size_t>(f.face)] = static_cast<int>(sizes.size());
    int sz = 0;
    while (!stack.empty())
    {
      const int cur = stack.back();
      stack.pop_back();
      ++sz;
      for (int e = 0; e < 3; ++e)
      {
        const HalfEdge &edge = he[static_cast<std::size_t>(3 * cur + e)];
        if (edge.twin < 0)
        {
          continue;
        }
        const int nb = he[static_cast<std::size_t>(edge.twin)].face;
        const std::size_t nbu = static_cast<std::size_t>(nb);
        if (isFlat[nbu] && comp[nbu] < 0 && levelOf[nbu] == levelOf[static_cast<std::size_t>(cur)])
        {
          comp[nbu] = comp[static_cast<std::size_t>(cur)];
          stack.push_back(nb);
        }
      }
    }
    sizes.push_back(sz);
  }
  int multi = 0;
  int maxSz = 0;
  for (const int s : sizes)
  {
    multi += s > 1 ? 1 : 0;
    maxSz = s > maxSz ? s : maxSz;
  }
  std::fprintf(stderr, "  flat components: total=%zu (of %zu faces), multi-face=%d, max size=%d\n", sizes.size(),
               flats.size(), multi, maxSz);
  CHECK(!sizes.empty());
}

// 061 region-lift: dome CONNECTED over closed loop region (not point-wise). Square ring 1000×1000,
// level 10, amp 4. Check: peak at center = level−amp; ADJACENT interior nodes ALL lifted (connected,
// not single peak); on contour → level (bracket, originals-exact); outside loop → level; determinism.
LL_TEST(region_dome_connected_over_loop)
{
  std::vector<Point> ring = {Point{0, 0}, Point{1000, 0}, Point{1000, 1000}, Point{0, 1000}};
  ContourLoop loop;
  loop.level = 10.0;
  loop.ring = ring;
  const double amp = 4.0;
  const RegionDome dome = buildRegionDome(loop, amp);
  CHECK(dome.center.x == 500 && dome.center.y == 500); // ring centroid
  CHECK(dome.level == 10.0);

  // peak at center = level − amp = 6
  CHECK(std::fabs(regionDomeAt(dome, ring, Point{500, 500}) - 6.0) < 1e-9);

  // CONNECTIVITY: walk 9×9 grid inside loop, count how many nodes lifted. ALL should be lifted
  // (not point-wise) — except points at boundary. Count strictly interior (not on contour).
  int inside = 0;
  int lifted = 0;
  for (int gy = 1; gy <= 9; ++gy)
  {
    for (int gx = 1; gx <= 9; ++gx)
    {
      const Point q{gx * 100, gy * 100}; // 100..900, all strictly interior
      if (!pointInLoop(ring, q))
      {
        continue;
      }
      ++inside;
      if (regionDomeAt(dome, ring, q) < loop.level - 1e-9)
      {
        ++lifted;
      }
    }
  }
  std::fprintf(stderr, "  region-dome connectivity: interior nodes=%d lifted=%d\n", inside, lifted);
  REQUIRE(inside == 81);
  CHECK(lifted == 81); // ALL interior nodes lifted → connected dome, not point peak

  // smooth to 0 on contour: point close to edge (y≈1000) → lift nearly 0
  const double nearEdge = loop.level - regionDomeAt(dome, ring, Point{500, 990});
  CHECK(nearEdge >= 0.0 && nearEdge < 0.2); // ~0 at boundary

  // profile monotonicity by radius: center lifted more than middle-to-edge
  const double atCenter = loop.level - regionDomeAt(dome, ring, Point{500, 500});
  const double atMid = loop.level - regionDomeAt(dome, ring, Point{500, 750});
  CHECK(atCenter > atMid && atMid > nearEdge); // monotone decay center→edge

  // outside loop → level (don't touch originals outside region)
  CHECK(std::fabs(regionDomeAt(dome, ring, Point{2000, 2000}) - 10.0) < 1e-12);

  // bracket: everywhere inside lift in [level−amp, level], i.e. zregion ∈ [6,10]
  for (int gy = 1; gy <= 9; ++gy)
  {
    for (int gx = 1; gx <= 9; ++gx)
    {
      const double z = regionDomeAt(dome, ring, Point{gx * 100, gy * 100});
      CHECK(z >= loop.level - amp - 1e-9 && z <= loop.level + 1e-9);
    }
  }

  // determinism: same input → same output
  CHECK(regionDomeAt(dome, ring, Point{300, 400}) == regionDomeAt(dome, ring, Point{300, 400}));
  // amp ≤ 0 → flat (no shoal-bias = nothing to lift)
  const RegionDome flat = buildRegionDome(loop, 0.0);
  CHECK(std::fabs(regionDomeAt(flat, ring, Point{500, 500}) - 10.0) < 1e-12);
}

// Measure on real seabed + determinism. Print — report (whether flat faces exist on fixture).
LL_TEST(bank_pit_on_seabed_deterministic)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(spec).mesh;
  const std::vector<FlatFeature> a = detectFlatFeatures(mesh.tin, mesh.dcel);
  const std::vector<FlatFeature> b = detectFlatFeatures(mesh.tin, mesh.dcel);
  int banks = 0;
  int pits = 0;
  for (const FlatFeature &f : a)
  {
    (f.isBank ? banks : pits)++;
  }
  const std::vector<BankLift> lifts = detectBankLifts(mesh.tin, mesh.dcel, mesh.chart);
  int lb = 0;
  int lp = 0;
  double maxAmp = 0.0;
  for (const BankLift &l : lifts)
  {
    (l.isBank ? lb : lp)++;
    const double amp = l.target > l.level ? l.target - l.level : l.level - l.target;
    maxAmp = amp > maxAmp ? amp : maxAmp;
  }
  std::fprintf(stderr,
               "  bank/pit on seabed: flat=%zu (banks=%d pits=%d)  WITH LIFT (has sounding)=%zu "
               "(banks=%d pits=%d) maxAmp=%.2fm\n",
               a.size(), banks, pits, lifts.size(), lb, lp, maxAmp);
  CHECK(a.size() == b.size()); // determinism
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].face == b[i].face && a[i].isBank == b[i].isBank);
  }
}
