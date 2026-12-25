#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_reader.h"
#include "contour_tin.h"
#include "dcel.h"
#include "densify.h"
#include "land_mask.h"
#include "test_harness.h"
#include "tin_build.h"
#include "validate/isobath_invariants.h"
#include "validate/isobath_land_check.h"
#include "validate/strip_bench.h"

#ifndef LEADLINE_FIXTURES_DIR
#define LEADLINE_FIXTURES_DIR "tests/fixtures"
#endif

#ifndef LEADLINE_DATA_DIR
#define LEADLINE_DATA_DIR "data"
#endif

using namespace leadline;

namespace
{

// Two triangles sharing edge (0,0)-(60,0): a dense one below (mean edge ~40 m -> stride 1) and a
// large one above (mean edge ~687 m -> stride maxStride). The level 5 isobath crosses both; the
// shared crossing at (30,0) becomes a degree-1 interior end if the large face is dropped alone.
TinField mixedDensityTin()
{
  TinField tin;
  tin.ct.mesh.vertices = {Point{0, 0}, Point{60, 0}, Point{30, -1}, Point{30, 1000}};
  tin.ct.mesh.triangles = {Triangle{0, 2, 1}, Triangle{0, 1, 3}}; // both CCW
  tin.depth = {0.0, 10.0, 9.0, 8.0};                              // level 5 straddles all three corners
  return tin;
}

// The pre-#151 densifyAdaptive body, kept only as the control that proves the checker has teeth.
std::vector<IsoLevel> legacyPerFaceThinning(const TinField &tin, double scale, const DensifyParams &p,
                                            const std::vector<double> &levels)
{
  std::vector<IsoLevel> out;
  const double base = levels.empty() ? 0.0 : levels.front();
  for (const double level : levels)
  {
    const int idx = static_cast<int>(std::lround((level - base) / p.interval));
    const IsoLevel full = contourLevel(tin, level);
    IsoLevel kept;
    kept.level = level;
    for (const IsoSeg &s : full.segs)
    {
      if (s.face >= 0 && s.face < static_cast<int>(tin.ct.mesh.triangles.size()) &&
          idx % faceStride(tin, s.face, scale, p) == 0)
      {
        kept.segs.push_back(s);
      }
    }
    out.push_back(kept);
  }
  return out;
}

TinField tinFromChart(const SparseChart &chart)
{
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return buildTinField(ct, in.depth);
}

// Soundings on a 100 m lattice (no nodes inside the LNDARE square) with depth rising with x, so
// the 14 m isobath is the vertical line x = 160 — straight through the [120,280]^2 land polygon.
SparseChart landChart()
{
  SparseChart c;
  const Point corners[4] = {Point{120, 120}, Point{280, 120}, Point{280, 280}, Point{120, 280}};
  c.land.push_back(LandArea{{Segment{corners[0], corners[1]}, Segment{corners[1], corners[2]},
                             Segment{corners[2], corners[3]}, Segment{corners[3], corners[0]}}});
  for (int x = 0; x <= 400; x += 100)
  {
    for (int y = 0; y <= 400; y += 100)
    {
      if (x > 120 && x < 280 && y > 120 && y < 280)
      {
        continue; // no soundings on land
      }
      c.soundings.push_back(Sounding{Point{x, y}, 10.0 + 10.0 * x / 400.0});
    }
  }
  return c;
}

} // namespace

// TDD control: the old per-face stride really does break a continuous isobath mid-water, and the
// invariant checker counts the resulting degree-1 interior end. This is the "green check shown red".
LL_TEST(isobath_continuity_legacy_per_face_thinning_has_dangling)
{
  const TinField tin = mixedDensityTin();
  DensifyParams p;
  const std::vector<double> levels = {4.0, 5.0}; // level 5 has lattice ordinal 1 -> dropped in the sparse face
  const std::vector<IsoLevel> legacy = legacyPerFaceThinning(tin, 1.0, p, levels);
  const IsobathInvariantStats st = checkIsobathInvariants(tin, SparseChart{}, legacy);
  std::printf("legacy per-face thinning: dangling=%ld on_land=%ld\n", st.danglingInteriorEnds, st.isobathOnLand);
  CHECK(st.danglingInteriorEnds > 0);
}

// Production density-adaptive thinning keeps every segment of a level or drops the level whole,
// so the extracted isobath is 1-manifold: no degree-1 ends in open water.
LL_TEST(isobath_continuity_holds_under_adaptive_thinning)
{
  const TinField tin = mixedDensityTin();
  DensifyParams p;
  const std::vector<double> levels = {4.0, 5.0};
  const std::vector<IsoLevel> isos = densifyAdaptive(tin, 1.0, p, levels);
  const IsobathInvariantStats st = checkIsobathInvariants(tin, SparseChart{}, isos);
  std::printf("adaptive: dangling=%ld segments=%ld\n", st.danglingInteriorEnds, st.segments);
  CHECK(st.danglingInteriorEnds == 0);
  CHECK(st.segments >= 2); // the dense face is still emitted
}

// Unmasked extraction shoots the 14 m isobath through the LNDARE square; the production land mask
// removes every underwater segment that would cross it.
LL_TEST(isobath_land_mask_keeps_underwater_contours_off_lndare)
{
  const SparseChart chart = landChart();
  const TinField tin = tinFromChart(chart);
  DensifyParams p;
  p.maxDepth = 50.0;
  const std::vector<double> levels = {12.0, 14.0};

  const IsobathInvariantStats unmasked = checkIsobathInvariants(tin, chart, densifyAdaptive(tin, 1.0, p, levels));
  std::printf("unmasked land: on_land=%ld\n", unmasked.isobathOnLand);
  CHECK(unmasked.isobathOnLand > 0);

  const std::vector<bool> mask = landFaceMask(tin, chart);
  const IsobathInvariantStats masked =
      checkIsobathInvariants(tin, chart, densifyAdaptive(tin, 1.0, p, levels, mask), mask);
  std::printf("masked land: on_land=%ld dangling=%ld segments=%ld\n", masked.isobathOnLand, masked.danglingInteriorEnds,
              masked.segments);
  CHECK(masked.isobathOnLand == 0);
  CHECK(masked.danglingInteriorEnds == 0); // ends at the mask boundary are legitimate
}

namespace
{

Wall wallOf(const std::vector<Point> &line, WallType type, double height)
{
  Wall w;
  w.line = line;
  w.type = type;
  w.drySideHeightM = height;
  return w;
}

LandArea box(std::int64_t x0, std::int64_t y0, std::int64_t x1, std::int64_t y1)
{
  const Point a{x0, y0};
  const Point b{x1, y0};
  const Point c{x1, y1};
  const Point d{x0, y1};
  return LandArea{{Segment{a, b}, Segment{b, c}, Segment{c, d}, Segment{d, a}}};
}

// A creek 100 wide between two banks: each of its faces has a corner on a bank.
SparseChart creekChart(WallType north)
{
  SparseChart c;
  c.land = {box(0, -100, 400, 0), box(0, 100, 400, 200)};
  c.walls = {wallOf({Point{0, 0}, Point{400, 0}}, WallType::Coastline, 0.0),
             wallOf({Point{0, 100}, Point{400, 100}}, north, north == WallType::Quay ? 3.0 : 0.0)};
  c.soundings = {Sounding{Point{100, 50}, 5.4}, Sounding{Point{300, 50}, 5.4}};
  return c;
}

long segmentsOf(const std::vector<IsoLevel> &isos)
{
  long n = 0;
  for (const IsoLevel &level : isos)
  {
    n += static_cast<long>(level.segs.size());
  }
  return n;
}

std::vector<IsoLevel> slicedMasked(const TinField &tin, const SparseChart &chart, double level)
{
  return contourLevelsMasked(tin, {level}, isobathFaceMask(tin, chart));
}

} // namespace

// #261: a face that only shares a corner or an edge with the shore is water. The closed mask left the creek empty.
LL_TEST(isobath_runs_through_a_creek_where_every_face_touches_the_shore)
{
  const SparseChart chart = creekChart(WallType::Coastline);
  const TinField tin = tinFromChart(chart);
  const std::vector<bool> shore = shoreFaceMask(tin, chart);
  CHECK(std::all_of(shore.begin(), shore.end(), [](bool b) { return b; }));
  const std::vector<IsoLevel> isos = slicedMasked(tin, chart, 2.0);
  CHECK(segmentsOf(isos) > 0);
  const IsobathInvariantStats st = checkIsobathInvariants(tin, chart, isos);
  CHECK(st.isobathOnLand == 0);
  CHECK(st.danglingInteriorEnds == 0);
}

// The corner of a quay holds the height of its top: an isobath next to it would draw a slope that nobody charted.
LL_TEST(isobath_keeps_off_the_faces_of_a_quay)
{
  const SparseChart chart = creekChart(WallType::Quay);
  const TinField tin = tinFromChart(chart);
  const std::vector<IsoLevel> isos = slicedMasked(tin, chart, 2.0);
  CHECK(segmentsOf(isos) > 0);
  for (const IsoSeg &s : isos.front().segs)
  {
    CHECK(std::max(s.ay, s.by) <= 50.0);
  }
}

// Land that enters a face by less than any tolerance closes it; land that ends on its edge does not.
LL_TEST(land_face_mask_is_exact_at_the_shore)
{
  TinField tin;
  tin.ct.mesh.vertices = {Point{0, 0}, Point{400000000, 1}, Point{0, 400000000}};
  tin.ct.mesh.triangles = {Triangle{0, 1, 2}};
  tin.depth = {5.0, 5.0, 5.0};
  const auto landUpTo = [](Point tip)
  {
    SparseChart c;
    const Point a{-10, -10};
    const Point b{400000000, -10};
    c.land = {LandArea{{Segment{a, b}, Segment{b, tip}, Segment{tip, a}}}};
    return c;
  };
  CHECK(!landFaceMask(tin, landUpTo(Point{0, 0})).front());
  CHECK(shoreFaceMask(tin, landUpTo(Point{0, 0})).front());
  CHECK(landFaceMask(tin, landUpTo(Point{200000000, 1})).front()); // half a grid unit above the edge
  SparseChart inside;
  inside.land = {box(100, 100, 101, 101)};
  CHECK(landFaceMask(tin, inside).front());
  SparseChart around;
  around.land = {box(-10, -10, 400000010, 400000010)};
  CHECK(landFaceMask(tin, around).front());
}

// An end on the shore itself is not on land: the rounded point says nothing there, the face does.
LL_TEST(isobath_that_ends_on_the_shore_is_not_on_land)
{
  SparseChart chart = creekChart(WallType::Coastline);
  TinField tin = tinFromChart(chart);
  IsoLevel along;
  along.level = 1.0;
  for (int f = 0; f < static_cast<int>(tin.ct.mesh.triangles.size()); ++f)
  {
    const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    for (const auto &[a, b] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
    {
      const Point p = tin.ct.mesh.vertices[static_cast<std::size_t>(a)];
      const Point q = tin.ct.mesh.vertices[static_cast<std::size_t>(b)];
      if (p.y == q.y && !landFaceMask(tin, chart)[static_cast<std::size_t>(f)])
      {
        IsoSeg s;
        s.ax = static_cast<double>(p.x);
        s.ay = static_cast<double>(p.y);
        s.bx = static_cast<double>(q.x);
        s.by = static_cast<double>(q.y);
        s.face = f;
        along.segs.push_back(s);
      }
    }
  }
  REQUIRE(along.segs.size() >= 2); // one on either bank: the even-odd ray calls one of them land
  const LandQuery land(chart.land);
  CHECK(std::any_of(along.segs.begin(), along.segs.end(),
                    [&land](const IsoSeg &s) { return land.contains(0.5 * (s.ax + s.bx), s.ay); }));
  CHECK(checkIsobathInvariants(tin, chart, {along}).isobathOnLand == 0);
}

// The line crosses a strip of land between its ends and its middle; the land polygons alone tell.
LL_TEST(isobath_over_a_strip_of_land_is_found_wherever_it_crosses)
{
  const auto over = [](const LandArea &land)
  {
    IsoLevel level;
    level.level = 1.0;
    level.segs.resize(1);
    level.segs[0].bx = 100.0;
    level.segs[0].face = -1; // no face to ask
    return isobathSegmentsOnLand({land}, {level});
  };
  CHECK(over(box(70, -10, 80, 10)) == 1);
  CHECK(over(box(70, -10, 71, 0)) == 0);    // the shore runs along the line
  CHECK(over(box(100, -10, 120, 10)) == 0); // it ends on the shore
  CHECK(over(box(-10, -10, 110, 10)) == 1);
}

// A sounding a hair inside the area: a ray cast in doubles puts it outside, and the chart lost the end of its data.
LL_TEST(isobath_end_of_the_data_is_found_by_exact_signs)
{
  const std::array<Point, 3> corner = {Point{0, 0}, Point{0, 77950281}, Point{416983867, 77950281}};
  const auto pastTheArea = [&corner](Point sounding)
  {
    SparseChart mesh;
    for (const Point &p : corner)
    {
      mesh.soundings.push_back({p, 1.0});
    }
    mesh.soundings.push_back({Point{416983867, 0}, 1.0});
    mesh.contours.push_back({1.0, {{corner[0], corner[2]}}}); // the edge of the area is an edge of the mesh
    const TinField tin = tinFromChart(mesh);
    SparseChart chart;
    chart.soundings = {{sounding, 1.0}};
    DeparePolygon area;
    area.boundary = {{corner[0], corner[1]}, {corner[1], corner[2]}, {corner[2], corner[0]}};
    chart.depare = {area};
    const std::vector<bool> mask = isobathFaceMask(tin, chart);
    return std::count(mask.begin(), mask.end(), true);
  };
  CHECK(pastTheArea(Point{354949714, 66353905}) == 1);
  CHECK(pastTheArea(Point{354950714, 66353905}) == 1);
  CHECK(pastTheArea(Point{0, 0}) == 1);                // on the boundary
  CHECK(pastTheArea(Point{354950715, 66353905}) == 0); // outside: the areas do not cover the chart
}

// Depth areas end where the data end, but only on a chart whose soundings all lie in them.
LL_TEST(isobath_stops_where_the_charted_areas_end)
{
  SparseChart chart;
  chart.soundings = {Sounding{Point{0, 0}, 0.0}, Sounding{Point{200, 10}, 10.0}, Sounding{Point{0, 200}, 0.0},
                     Sounding{Point{10, 100}, 0.0}, Sounding{Point{200, 190}, 10.0}};
  // A notch between the arms of the area: the hull closes it, the chart has nothing there.
  DeparePolygon area;
  area.zmax = 10.0;
  const std::vector<Point> ring = {Point{-1, -1},   Point{201, -1},  Point{201, 11}, Point{11, 100},
                                   Point{201, 189}, Point{201, 201}, Point{-1, 201}};
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    area.boundary.push_back(Segment{ring[i], ring[(i + 1) % ring.size()]});
  }
  chart.depare = {area};
  const TinField tin = tinFromChart(chart);
  const auto inNotch = [&]()
  {
    const std::vector<IsoLevel> isos = slicedMasked(tin, chart, 9.0);
    return std::any_of(isos.front().segs.begin(), isos.front().segs.end(),
                       [](const IsoSeg &s) { return std::max(s.ay, s.by) > 60.0 && std::min(s.ay, s.by) < 140.0; });
  };
  CHECK(!inNotch());
  chart.soundings.push_back(Sounding{Point{190, 100}, 10.0});
  CHECK(inNotch()); // a sounding outside: these areas do not tell where the data end
}

// The converter leaves out an area without a range: that is a gap amid the data, and the isobath crosses it.
LL_TEST(isobath_crosses_a_gap_between_the_charted_areas)
{
  SparseChart chart;
  for (int x = 0; x <= 400; x += 100)
  {
    for (int y = 0; y <= 400; y += 100)
    {
      chart.soundings.push_back(Sounding{Point{x, y}, 0.05 * x});
    }
  }
  DeparePolygon area;
  area.zmax = 20.0;
  area.boundary = box(-1, -1, 401, 401).boundary;
  const LandArea hole = box(110, 110, 190, 190);
  area.boundary.insert(area.boundary.end(), hole.boundary.begin(), hole.boundary.end());
  chart.depare = {area};
  const TinField tin = tinFromChart(chart);
  CHECK(segmentsOf(slicedMasked(tin, chart, 7.5)) == segmentsOf({contourLevel(tin, 7.5)}));
}

// Synthetic curved-slope scene through the production strip path: no land, so the check is pure
// continuity (every degree-1 end is on the TIN frame or a wall).
LL_TEST(isobath_invariants_hold_on_synthetic_curvy)
{
  const SparseChart chart = buildCurvyScene().chart;
  DensifyParams p;
  StripSurface surf;
  const std::vector<IsoLevel> isos = densifyChartStrip(chart, p, true, surf);
  const IsobathInvariantStats st = checkIsobathInvariants(surf.tin, chart, isos);
  std::printf("curvy: levels=%ld segments=%ld dangling=%ld on_land=%ld\n", st.levels, st.segments,
              st.danglingInteriorEnds, st.isobathOnLand);
  CHECK(st.danglingInteriorEnds == 0);
  CHECK(st.isobathOnLand == 0);
}

// The invariant survives real (committed, tiny) ENC geometry through the naive TIN path.
LL_TEST(isobath_continuity_holds_on_real_enc_fixture)
{
  const SparseChart chart = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  const TinField tin = tinFromChart(chart);
  DensifyParams p;
  const std::vector<double> levels = densifiedLevels(chart, p);
  REQUIRE(!levels.empty());
  const std::vector<IsoLevel> isos = densifyAdaptive(tin, chart.scaleX, p, levels);
  const IsobathInvariantStats st = checkIsobathInvariants(tin, chart, isos);
  std::printf("fixture: levels=%ld segments=%ld dangling=%ld on_land=%ld\n", st.levels, st.segments,
              st.danglingInteriorEnds, st.isobathOnLand);
  CHECK(st.danglingInteriorEnds == 0);
  CHECK(st.isobathOnLand == 0);
}

namespace
{

bool fileExists(const std::string &path)
{
  std::ifstream f(path);
  return f.good();
}

struct RealCase
{
  const char *name;
  double interval;
  double maxDepth;
};

} // namespace

// Production strip path on the five real ENC charts used by the #151 gate. data/ is gitignored, so
// each chart is checked when present and skipped (CI) otherwise. Same interval/cap as the gate runs.
LL_TEST(isobath_invariants_hold_on_real_enc_charts)
{
  const RealCase cases[] = {{"JP44MONC", 2.0, 40.0},
                            {"GR4APP12", 5.0, 60.0},
                            {"NO5D1211", 2.5, 50.0},
                            {"US5BALAD", 0.9, 15.0},
                            {"trench_80", 5.0, 300.0}};
  int checked = 0;
  for (const RealCase &c : cases)
  {
    const std::string path = std::string(LEADLINE_DATA_DIR) + "/enc/crossband/" + c.name + ".chart";
    if (!fileExists(path))
    {
      std::printf("real %s: skipped (missing %s)\n", c.name, path.c_str());
      continue;
    }
    const SparseChart chart = readChart(path);
    DensifyParams p;
    p.interval = c.interval;
    p.maxDepth = c.maxDepth;
    StripSurface surf;
    const std::vector<IsoLevel> isos = densifyChartStrip(chart, p, true, surf);
    const IsobathInvariantStats st = checkIsobathInvariants(surf.tin, chart, isos);
    std::printf("real %s: levels=%ld segments=%ld dangling=%ld on_land=%ld\n", c.name, st.levels, st.segments,
                st.danglingInteriorEnds, st.isobathOnLand);
    CHECK(st.danglingInteriorEnds == 0);
    CHECK(st.isobathOnLand == 0);
    ++checked;
  }
  std::printf("real charts verified: %d/5\n", checked);
}
