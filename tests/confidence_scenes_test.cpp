// #257: what the chart says about a place decides whether it can be sure. Scenes in metres, 100 grid units each, built
// by the product surface with everything on.
#include <algorithm>
#include <array>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include "chart_quantizer.h"
#include "chart_reader.h"
#include "densify.h"
#include "export/support_midpoints.h"
#include "geomorph/confidence.h"
#include "geomorph/depth_evidence.h"
#include "geomorph/flat_correct.h"
#include "interpolate/sample.h"
#include "land_mask.h"
#include "test_harness.h"
#include "tin_build.h"

using namespace leadline;

namespace
{

Point at(double x, double y) { return Point{static_cast<std::int64_t>(x * 100), static_cast<std::int64_t>(y * 100)}; }

std::vector<Point> dense(const std::vector<Point> &corners, double stepM)
{
  std::vector<Point> out;
  for (std::size_t i = 0; i + 1 < corners.size(); ++i)
  {
    const Point a = corners[i], b = corners[i + 1];
    const int n = std::max(1, static_cast<int>(dist(a, b) / (stepM * 100)));
    for (int k = 0; k < n; ++k)
      out.push_back(Point{a.x + (b.x - a.x) * k / n, a.y + (b.y - a.y) * k / n});
  }
  out.push_back(corners.back());
  return out;
}

Contour isobath(double level, const std::vector<Point> &line)
{
  Contour c;
  c.level = level;
  for (std::size_t i = 0; i + 1 < line.size(); ++i)
    c.segments.push_back({line[i], line[i + 1]});
  return c;
}

SparseChart frame()
{
  SparseChart chart;
  chart.scaleX = chart.scaleY = 100.0;
  return chart;
}

// Coast along y = 0 with a bay 200 m wide and 600 m deep, the 5 m line 400 m off, the 10 m line 800 m off.
SparseChart bay()
{
  SparseChart chart = frame();
  const std::vector<Point> coast =
      dense({at(-1000, 0), at(400, 0), at(400, -600), at(600, -600), at(600, 0), at(2000, 0)}, 50);
  chart.walls.push_back(Wall{coast, WallType::Coastline, 0.0});
  LandArea land;
  std::vector<Point> ring = coast;
  ring.insert(ring.end(), {at(2000, -1000), at(-1000, -1000), at(-1000, 0)});
  for (std::size_t i = 0; i + 1 < ring.size(); ++i)
    land.boundary.push_back({ring[i], ring[i + 1]});
  chart.land.push_back(land);
  chart.contours = {isobath(5.0, dense({at(-1000, 400), at(2000, 400)}, 50)),
                    isobath(10.0, dense({at(-1000, 800), at(2000, 800)}, 50))};
  return chart;
}

// Two 0 m lines 60 m apart, soundings of 4 m on the middle 600 m apart, the 0 m lines end in the open.
SparseChart river()
{
  SparseChart chart = frame();
  chart.contours = {isobath(0.0, dense({at(0, 0), at(1800, 0)}, 30)),
                    isobath(0.0, dense({at(0, 60), at(1800, 60)}, 30))};
  for (const double x : {300.0, 900.0, 1500.0})
    chart.soundings.push_back({at(x, 30), 4.0});
  return chart;
}

struct Built
{
  explicit Built(const SparseChart &chart)
      : surface(buildSurface(chart, surface::kDefaultSurfaceMethod, {})), dcel(buildDcel(surface.tin.ct)), field(chart)
  {
  }

  [[nodiscard]] PlaceConfidence at(Point p) const
  {
    const int f = locateFace(dcel, p, 0);
    CHECK(f >= 0);
    return field.at(surface.tin, f, {static_cast<double>(p.x), static_cast<double>(p.y)}, baryDepth(surface.tin, f, p));
  }

  SurfaceBuild surface;
  Dcel dcel;
  ConfidenceField field;
};

// What the triangles of the chart alone say, without a surface.
bool isTriangleBounded(const SparseChart &chart, Point p)
{
  const CdtInput in = cdtInputFromChart(chart);
  const TinField tin = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  const Dcel dcel = buildDcel(tin.ct);
  const int face = locateFace(dcel, p, 0);
  CHECK(face >= 0);
  return ChartedTriangles(chart, tin, dcel, quantizerFromChart(chart)).isBounded(face);
}

} // namespace

LL_TEST(confidence_empty_bay_is_assumed_and_ordinary_strip_is_not)
{
  const Built built(bay());
  for (const double y : {-50.0, -300.0, -550.0})
    for (const double x : {402.0, 500.0, 598.0}) // near the shore too: it proves the coastline, not the depth
    {
      const PlaceConfidence c = built.at(at(x, y));
      CHECK(c.evidence == EvidenceClass::Assumed);
      CHECK(c.value < 1.0 / 3.0);
    }
  const PlaceConfidence strip = built.at(at(-300, 600));
  CHECK(strip.evidence == EvidenceClass::Bounded);
  CHECK(built.at(at(-300, 408)).value > kSureConfidence);
  CHECK(built.at(at(-300, 408)).value > strip.value);
}

LL_TEST(confidence_one_sounding_in_a_bay_holds_near_it_only)
{
  SparseChart chart = bay();
  chart.soundings.push_back({at(500, -150), 3.0});
  const Built built(chart);
  const PlaceConfidence near = built.at(at(503, -153));
  CHECK(near.evidence == EvidenceClass::Measured);
  CHECK(near.value > kSureConfidence);
  const PlaceConfidence head = built.at(at(500, -560));
  CHECK(head.evidence == EvidenceClass::Assumed);
  CHECK(head.value < 1.0 / 3.0);
}

// The product lays a bed with estimated depths here, and its edges are breaklines of the mesh.
LL_TEST(confidence_estimated_bed_between_soundings_is_assumed)
{
  const Built built(river());
  const Point between = at(1200, 30);
  CHECK(*sampleDepth(built.surface.tin, built.dcel, between) > 2.0); // the bed is there
  for (const double y : {2.0, 15.0, 30.0, 45.0, 58.0})
  {
    CHECK(built.at(at(1200, y)).evidence == EvidenceClass::Assumed);
    CHECK(built.at(at(1200, y)).value < 1.0 / 3.0);
  }
}

LL_TEST(confidence_no_reading_of_the_layer_paints_an_assumed_face_sure)
{
  for (const SparseChart &chart : {bay(), river()})
  {
    const Built built(chart);
    const TinField &tin = built.surface.tin;
    const ConfidenceLayer layer = built.field.layer(tin, chart.land);
    REQUIRE(layer.faces.size() == tin.ct.mesh.triangles.size());
    REQUIRE(layer.vertices.size() == tin.depth.size());
    int assumed = 0;
    for (std::size_t f = 0; f < layer.faces.size(); ++f)
    {
      const Triangle &t = tin.ct.mesh.triangles[f];
      if (layer.faces[f].evidence != EvidenceClass::Assumed)
        continue;
      ++assumed;
      CHECK(layer.faces[f].value < kSureConfidence);
      const double mean = (layer.vertices[t.a].value + layer.vertices[t.b].value + layer.vertices[t.c].value) / 3.0;
      CHECK(mean < kSureConfidence);
    }
    CHECK(assumed > 0);
  }
}

LL_TEST(confidence_flat_faces_of_the_chart_are_never_sure_without_a_sounding)
{
  const SparseChart chart = bay();
  const Built built(chart);
  const CdtInput in = cdtInputFromChart(chart);
  TinField plain{delaunayConstrained(in.nodes, in.constraints), in.depth};
  int flat = 0;
  for (int f = 0; f < static_cast<int>(plain.ct.mesh.triangles.size()); ++f)
    if (!pointInLand(chart.land, faceCentroid(plain, f)) && isFlatFace(plain, f))
    {
      ++flat;
      CHECK(built.at(faceCentroid(plain, f)).value < kSureConfidence);
    }
  CHECK(flat > 10);
}

// A sounding close by does not help where the chart's own triangle passes it by and stays on the level of the lines.
LL_TEST(confidence_flat_face_beside_a_sounding_is_not_sure)
{
  SparseChart chart = frame();
  const std::vector<Point> ring = {at(0, 0), at(2400, 0), at(2400, 400), at(0, 400), at(0, 0)};
  chart.contours = {isobath(0.0, dense(ring, 400))};
  chart.soundings.push_back({at(705, 200), 1.0}); // outside the circle of the square from 800 to 1200
  const CdtInput in = cdtInputFromChart(chart);
  const TinField plain{delaunayConstrained(in.nodes, in.constraints), in.depth};
  REQUIRE(isFlatFace(plain, locateFace(buildDcel(plain.ct), at(812, 200), 0)));
  const Built built(chart);
  CHECK(built.at(at(710, 200)).evidence == EvidenceClass::Measured);
  CHECK(built.at(at(812, 200)).evidence == EvidenceClass::Assumed);
  CHECK(built.at(at(812, 200)).value < kSureConfidence);
  // Nor does a support point of the neatline, on a vertex the line has anyway: nobody measured there.
  SparseChart supported = chart;
  supported.soundings.push_back({at(800, 0), 0.0, SoundingRole::NeatlineSupport});
  const Built with(supported);
  for (const Point p : {at(710, 200), at(812, 200), at(805, 10)})
  {
    CHECK(with.field.at(built.surface.tin, locateFace(built.dcel, p, 0), {double(p.x), double(p.y)}, 0.5).value ==
          built.field.at(built.surface.tin, locateFace(built.dcel, p, 0), {double(p.x), double(p.y)}, 0.5).value);
    CHECK(with.at(p).evidence == built.at(p).evidence);
  }
}

LL_TEST(confidence_sounding_beside_the_coast_counts_the_coast_alone_does_not)
{
  SparseChart chart = bay();
  chart.soundings.push_back({at(1500, 20), 0.3});
  const Built with(chart);
  const Built without(bay());
  CHECK(with.at(at(1500, 15)).evidence == EvidenceClass::Measured);
  CHECK(with.at(at(1500, 15)).value > without.at(at(1500, 15)).value);
  // A shore is no second level (#257, review): the strip up to the 5 m line is assumed and never green, the line holds
  // the water beside it only.
  for (const double y : {15.0, 200.0, 380.0, 395.0})
  {
    CHECK(without.at(at(1500, y)).evidence == EvidenceClass::Assumed);
    CHECK(without.at(at(1500, y)).value < kSureConfidence);
  }
  CHECK(without.at(at(1500, 15)).value < 1.0 / 3.0);
  CHECK(without.at(at(1500, 395)).value > without.at(at(1500, 300)).value);
}

// The interior of a depth area is no depth evidence; a restored border is no charted depth either.
LL_TEST(confidence_depth_area_border_is_not_charted_evidence)
{
  SparseChart chart = frame();
  const auto area = [](double x0, double x1, double zmin, double zmax)
  {
    const std::vector<Point> ring = dense({at(x0, 0), at(x1, 0), at(x1, 1000), at(x0, 1000), at(x0, 0)}, 100);
    DeparePolygon out{zmin, zmax, {}};
    for (std::size_t i = 0; i + 1 < ring.size(); ++i)
      out.boundary.push_back({ring[i], ring[i + 1]});
    return out;
  };
  chart.depare = {area(0, 1000, 0.0, 10.0), area(1000, 2000, 10.0, 20.0)};
  chart.walls.push_back(
      Wall{dense({at(0, 0), at(2000, 0), at(2000, 1000), at(0, 1000), at(0, 0)}, 100), WallType::Coastline, 0.0});
  const Built built(chart);
  const std::vector<double> &depth = built.surface.input.depth; // the surface does use the border
  CHECK(std::find(depth.begin(), depth.end(), 10.0) != depth.end());
  for (const double x : {500.0, 995.0, 1000.0, 1005.0, 1500.0})
  {
    CHECK(built.at(at(x, 500)).evidence == EvidenceClass::Assumed);
    CHECK(built.at(at(x, 500)).value < 1.0 / 3.0);
  }
}

LL_TEST(confidence_restored_isobath_is_lower_than_charted)
{
  const auto area = [](double x0, double x1, double zmin, double zmax)
  {
    const std::vector<Point> ring = {at(x0, 0), at(x1, 0), at(x1, 1000), at(x0, 1000), at(x0, 0)};
    DeparePolygon out{zmin, zmax, {}};
    for (std::size_t i = 0; i + 1 < ring.size(); ++i)
      out.boundary.push_back({ring[i], ring[i + 1]});
    return out;
  };
  SparseChart chart = frame();
  chart.depare = {area(0, 500, 10.0, 15.0), area(500, 1000, 15.0, 20.0)};
  chart.contours = {isobath(10.0, dense({at(100, 0), at(100, 1000)}, 100)),
                    isobath(20.0, dense({at(900, 0), at(900, 1000)}, 100))};
  const Built built(chart);
  const PlaceConfidence restored = built.at(at(500, 500));
  const PlaceConfidence charted = built.at(at(100, 500));
  CHECK(restored.value < charted.value);
  CHECK(static_cast<int>(restored.evidence) < static_cast<int>(charted.evidence));
}

LL_TEST(charted_triangles_do_not_count_restored_line_vertices)
{
  SparseChart chart;
  chart.scaleX = chart.scaleY = 1.0;
  Segment restored{Point{0, 10}, Point{20, 10}};
  restored.restored = true;
  chart.contours.push_back(Contour{5.0, {restored}});
  chart.contours.push_back(Contour{10.0, {Segment{Point{0, 100}, Point{20, 100}}}});
  chart.soundings.push_back(Sounding{Point{10, 0}, 5.0});
  CHECK(!isTriangleBounded(chart, Point{10, 5}));
}

// Soundings 500 m apart on a level ground limit the depth between them, but it is not measured there.
LL_TEST(confidence_between_soundings_that_agree_is_bounded)
{
  SparseChart chart = frame();
  for (int i = 0; i < 9; ++i)
    for (int k = 0; k < 9; ++k)
      chart.soundings.push_back({at(500.0 * i, 500.0 * k), 20.0});
  const Built built(chart);
  CHECK(built.at(at(1505, 1505)).evidence == EvidenceClass::Measured);
  CHECK(built.at(at(1505, 1505)).value > kSureConfidence);
  for (const double off : {30.0, 100.0, 250.0})
  {
    CHECK(built.at(at(1500 + off, 1500 + off)).evidence == EvidenceClass::Bounded);
    CHECK(built.at(at(1500 + off, 1500 + off)).value < kSureConfidence);
  }
}

// Isobaths at 10 and 20 m far off, soundings between them that differ by more or less than the interval.
LL_TEST(confidence_between_soundings_that_differ_by_more_than_an_interval_is_assumed)
{
  const auto between = [](double other)
  {
    SparseChart chart = frame();
    chart.contours = {isobath(20.0, dense({at(-9000, -9000), at(9000, -9000)}, 500)),
                      isobath(30.0, dense({at(-9000, -9900), at(9000, -9900)}, 500))};
    chart.soundings = {{at(0, 0), 15.0}, {at(1000, 0), other}, {at(500, 800), other}};
    return isTriangleBounded(chart, at(500, 250));
  };
  CHECK(between(24.0));
  CHECK(!between(26.0));
}

// Soundings along the middle of a channel agree with its banks and with each other; up and down the channel nothing
// tells the depth. The same soundings beside one bank of open water limit it.
LL_TEST(confidence_channel_between_soundings_is_assumed_open_water_is_not)
{
  const auto beside = [](bool channel, Point p)
  {
    SparseChart chart = frame();
    chart.contours = {isobath(5.0, dense({at(0, 0), at(4000, 0)}, 50)),
                      isobath(5.0, dense({at(0, channel ? 200 : 5000), at(4000, channel ? 200 : 5000)}, 50)),
                      isobath(10.0, dense({at(0, 9000), at(4000, 9000)}, 50))};
    for (int i = 0; i < 9; ++i)
      chart.soundings.push_back({at(200.0 + 450 * i, 100), 7.0});
    for (int i = 0; i < 9 && !channel; ++i)
      chart.soundings.push_back({at(200.0 + 450 * i, 600), 7.0});
    return isTriangleBounded(chart, p);
  };
  for (const Point p : {at(1130, 40), at(1330, 60)}) // beside a sounding, and between two
  {
    CHECK(!beside(true, p));
    CHECK(beside(false, p));
  }
}

// A sounding off the mouth of a channel: the triangle to the last points of both banks crosses the channel.
LL_TEST(confidence_triangle_across_a_mouth_limits_nothing)
{
  SparseChart chart = frame();
  chart.contours = {isobath(5.0, dense({at(0, 0), at(1000, 0)}, 50)),
                    isobath(5.0, dense({at(0, 200), at(1000, 200)}, 50)),
                    isobath(10.0, dense({at(0, 9000), at(4000, 9000)}, 50))};
  chart.soundings = {{at(1300, 100), 7.0}, {at(1300, -400), 7.0}};
  CHECK(!isTriangleBounded(chart, at(1080, 100)));
  CHECK(isTriangleBounded(chart, at(1200, -100)));
}

// The same triangle limits the depth when its far side is an isobath and does not when it is the coast.
LL_TEST(confidence_triangle_on_the_coast_limits_nothing)
{
  SparseChart chart = bay();
  chart.soundings = {{at(1200, 100), 3.0}, {at(1400, 100), 3.0}};
  CHECK(!isTriangleBounded(chart, at(1200, 40)));
  chart.walls.clear();
  chart.land.clear();
  chart.contours.push_back(isobath(0.0, dense({at(-1000, 0), at(2000, 0)}, 50)));
  CHECK(isTriangleBounded(chart, at(1200, 40)));
}

// The number falls with the distance measured against the gap between the data, not in metres.
LL_TEST(confidence_inside_a_class_follows_the_local_gap)
{
  const auto across = [](double gap, double share)
  {
    SparseChart chart = frame();
    for (int i = 0; i < 4; ++i)
      chart.contours.push_back(isobath(5.0 + 5.0 * i, dense({at(0, gap * i), at(8 * gap, gap * i)}, gap / 8)));
    const PlaceConfidence c = Built(chart).at(at(4 * gap, (1.0 + share) * gap));
    CHECK(c.evidence == EvidenceClass::Bounded);
    return c.value;
  };
  double before = kSureConfidence;
  for (const double share : {0.15, 0.25, 0.35, 0.45})
  {
    const double here = across(200, share);
    CHECK(here < before);
    CHECK(here > kBoundedConfidence);
    CHECK(std::abs(across(800, share) - here) < 0.02);
    before = here;
  }
}

// Every number is in the third of its class, on faces, vertices and isobaths, means included.
LL_TEST(confidence_number_never_leaves_its_class)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_wall_sub.chart");
  const Built built(chart);
  const ConfidenceLayer layer = built.field.layer(built.surface.tin, chart.land);
  std::array<int, 4> count{};
  const auto check = [&](double value, EvidenceClass evidence)
  {
    ++count.at(static_cast<std::size_t>(evidence));
    const EvidenceClass byValue = value >= kSureConfidence      ? EvidenceClass::Measured
                                  : value >= kBoundedConfidence ? EvidenceClass::Bounded
                                                                : EvidenceClass::Assumed;
    CHECK(evidence == EvidenceClass::Land || byValue == evidence);
  };
  for (const std::vector<PlaceConfidence> &places : {layer.faces, layer.vertices})
    for (const PlaceConfidence &c : places)
      check(c.value, c.evidence);
  for (const IsoLevel &level : built.surface.isobaths)
    for (const IsoSeg &seg : level.segs)
    {
      check(seg.meanConfidence, seg.evidence);
      check(seg.minConfidence, seg.evidence);
    }
  CHECK(count[0] > 0 && count[1] > 0 && count[2] > 0);
}

// A real chart where flat ground between lines was green hundreds of metres from any charted depth (review).
LL_TEST(confidence_is_not_sure_far_from_every_charted_depth)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_wall_sub.chart");
  const Built built(chart);
  const ConfidenceLayer layer = built.field.layer(built.surface.tin, chart.land);
  const DepthEvidenceMap map(chart);
  int hint = 0;
  int far = 0;
  for (std::size_t f = 0; f < layer.faces.size(); ++f)
  {
    const Point c = faceCentroid(built.surface.tin, static_cast<int>(f));
    const std::array<double, 2> g{static_cast<double>(c.x), static_cast<double>(c.y)};
    const DepthEvidence e = map.at(g, g, hint);
    const bool near = (e.soundingM >= 0.0 && e.soundingM < 200.0) || (e.isobathM >= 0.0 && e.isobathM < 200.0);
    far += near ? 0 : 1;
    CHECK(near || layer.faces[f].value < kSureConfidence);
  }
  CHECK(far > 0);
}

// A mere bend of a line cuts flat triangles off an ordinary slope; they stay with the slope.
LL_TEST(confidence_bend_of_an_isobath_is_not_a_pocket)
{
  SparseChart chart = frame();
  chart.contours = {isobath(5.0, {at(0, 0), at(780, 0), at(800, -8), at(820, 0), at(1600, 0)}),
                    isobath(10.0, dense({at(0, 400), at(1600, 400)}, 100))};
  CHECK(Built(chart).at(at(800, -3)).evidence != EvidenceClass::Assumed);
}

LL_TEST(confidence_sounding_behind_a_spit_does_not_count)
{
  SparseChart chart = frame();
  chart.contours = {
      isobath(0.0, dense({at(0, 0), at(990, 0), at(990, 500), at(1010, 500), at(1010, 0), at(2000, 0)}, 50)),
      isobath(0.0, dense({at(0, 700), at(2000, 700)}, 50))};
  chart.soundings.push_back({at(960, 200), 0.5});
  const Built built(chart);
  CHECK(built.at(at(965, 200)).value > kSureConfidence);
  CHECK(built.at(at(1030, 200)).value < 1.0 / 3.0);
}

// Levels a decimetre apart leave no doubt by the slope; the distance still counts (IHO S-44: 3 depths or 25 m).
LL_TEST(confidence_ends_half_a_survey_spacing_from_the_data_on_flat_ground)
{
  SparseChart chart = frame();
  chart.contours = {isobath(20.0, dense({at(0, 0), at(6000, 0)}, 100)),
                    isobath(20.1, dense({at(0, 1000), at(6000, 1000)}, 100)),
                    isobath(20.2, dense({at(0, 2000), at(6000, 2000)}, 100))};
  const Built built(chart);
  CHECK(built.at(at(3000, 1025)).value > kSureConfidence); // 60 m of spacing at 20 m of depth
  CHECK(built.at(at(3000, 1035)).value < kSureConfidence);
  CHECK(built.at(at(3000, 1035)).evidence == EvidenceClass::Bounded);
}

// On a cliff the depth beside a line is not that of the line: 20 m of error in its position are metres of depth.
LL_TEST(confidence_beside_a_line_on_a_steep_slope_is_not_sure)
{
  const auto beside = [](double strip)
  {
    SparseChart chart = frame();
    for (int i = 0; i < 4; ++i)
      chart.contours.push_back(isobath(20.0 + 10.0 * i, dense({at(0, strip * i), at(3000, strip * i)}, 25)));
    return Built(chart).at(at(1500, strip + 2)).evidence;
  };
  CHECK(beside(60) == EvidenceClass::Bounded);
  CHECK(beside(400) == EvidenceClass::Measured);
}

// #315: the classes jump by a third of the scale where one ends; the support has no step anywhere and is 1 on the data,
// on a steep slope too, where the class of the same place is not "measured".
LL_TEST(confidence_support_is_one_on_charted_data_and_has_no_step)
{
  SparseChart chart = frame();
  for (int i = 0; i < 4; ++i)
    chart.contours.push_back(isobath(20.0 + 10.0 * i, dense({at(0, 60.0 * i), at(3000, 60.0 * i)}, 25)));
  chart.contours.push_back(isobath(60.0, dense({at(0, 900), at(3000, 900)}, 25)));
  const Built built(chart);
  CHECK(std::abs(built.at(at(1500, 60)).support - 1.0) < 1e-9);
  CHECK(built.at(at(1500, 60)).evidence != EvidenceClass::Measured);
  double before = 1.0;
  double greatestStep = 0.0;
  double least = 1.0;
  for (double y = 62.0; y < 900.0; y += 2.0)
  {
    const double s = built.at(at(1500, y)).support;
    greatestStep = std::max(greatestStep, std::abs(s - before));
    least = std::min(least, s);
    before = s;
  }
  CHECK(greatestStep < 0.08);
  CHECK(least < 0.2);
}

// #315: every vertex here is a charted depth, so a straight line between them would call the ground 900 m away sure. A
// flat long face beside a line is the case where halving the wrong edge never ends.
LL_TEST(confidence_support_midpoints_follow_the_support_between_far_vertices)
{
  SparseChart chart = frame();
  for (int i = 0; i < 4; ++i)
    chart.contours.push_back(isobath(20.0 + 10.0 * i, dense({at(0, 60.0 * i), at(3000, 60.0 * i)}, 25)));
  chart.contours.push_back(isobath(60.0, {at(0, 2000), at(3000, 2000)}));
  const CdtInput in = cdtInputFromChart(chart);
  const TinField tin = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  const ConfidenceField field(chart);
  const ConfidenceLayer layer = field.layer(tin, chart.land);
  CHECK(std::all_of(layer.vertices.begin(), layer.vertices.end(),
                    [](const PlaceConfidence &v) { return std::abs(v.support - 1.0) < 1e-9; }));
  const std::vector<SupportMidpoint> midpoints = supportMidpoints(field, tin, layer);
  REQUIRE(!midpoints.empty());

  const Dcel dcel = buildDcel(tin.ct);
  std::vector<std::array<double, 2>> places;
  for (const Point &v : tin.ct.mesh.vertices)
    places.push_back({static_cast<double>(v.x), static_cast<double>(v.y)});
  double least = 1.0;
  for (const SupportMidpoint &m : midpoints)
  {
    REQUIRE(m.a < static_cast<int>(places.size()));
    REQUIRE(m.b < static_cast<int>(places.size()));
    const std::array<double, 2> &a = places[static_cast<std::size_t>(m.a)];
    const std::array<double, 2> &b = places[static_cast<std::size_t>(m.b)];
    const std::array<double, 2> middle{(a[0] + b[0]) / 2, (a[1] + b[1]) / 2};
    places.push_back(middle);
    const Point p{std::llround(middle[0]), std::llround(middle[1])};
    const int face = locateFace(dcel, p, 0);
    if (face >= 0)
      CHECK(std::abs(m.support - field.supportAt(tin, face, middle)) < 1e-6);
    least = std::min(least, m.support);
  }
  CHECK(least < 0.01);
}

// #267 moves the surface where the chart says nothing: the place is assumed, a charted depth stays what it is.
LL_TEST(confidence_ground_taken_out_of_an_uncharted_extremum_is_assumed)
{
  SparseChart chart = frame();
  chart.contours = {isobath(20.0, dense({at(0, 0), at(3000, 0)}, 50)),
                    isobath(21.0, dense({at(0, 400), at(3000, 400)}, 50))};
  chart.soundings.push_back({at(1500, 200), 20.5});
  Built built(chart);
  const Point beside = at(1503, 203);
  REQUIRE(built.at(beside).evidence == EvidenceClass::Measured);
  REQUIRE(built.at(beside).value > kSureConfidence);
  built.surface.tin.limited.assign(built.surface.tin.depth.size(), 1);
  CHECK(built.at(beside).evidence == EvidenceClass::Assumed);
  CHECK(built.at(beside).value < kSureConfidence);
  CHECK(built.at(at(1500, 200)).evidence == EvidenceClass::Measured);
}

LL_TEST(confidence_land_has_its_own_class)
{
  const SparseChart chart = bay();
  const Built built(chart);
  const ConfidenceLayer layer = built.field.layer(built.surface.tin, chart.land);
  int land = 0;
  for (std::size_t f = 0; f < layer.faces.size(); ++f)
  {
    const bool dry = pointInLand(chart.land, faceCentroid(built.surface.tin, static_cast<int>(f)));
    CHECK((layer.faces[f].evidence == EvidenceClass::Land) == dry);
    land += dry ? 1 : 0;
  }
  CHECK(land > 0);
}

// #161: the layer is read from the surface and never written back.
LL_TEST(confidence_layer_leaves_the_surface_alone)
{
  const SparseChart chart = river();
  const SurfaceBuild plain = buildSurface(chart, surface::kDefaultSurfaceMethod, {});
  const Built built(chart);
  (void)built.field.layer(built.surface.tin, chart.land);
  CHECK(plain.tin.depth == built.surface.tin.depth);
  CHECK(plain.tin.ct.mesh.vertices == built.surface.tin.ct.mesh.vertices);
  std::ostringstream a, b;
  writeIso(a, plain.isobaths, chart);
  writeIso(b, built.surface.isobaths, chart);
  CHECK(a.str() == b.str());
}

// Two soundings abreast hide the banks from each other: the triangles between them and a bank count as open water. The
// rule looks at one sounding only; a wider one could not tell a channel from a bay with two rows of soundings.
LL_TEST(confidence_channel_with_soundings_abreast_is_a_known_limit)
{
  SparseChart chart = frame();
  chart.contours = {isobath(5.0, dense({at(0, 0), at(4000, 0)}, 50)),
                    isobath(5.0, dense({at(0, 200), at(4000, 200)}, 50)),
                    isobath(10.0, dense({at(0, 9000), at(4000, 9000)}, 50))};
  for (int i = 0; i < 9; ++i)
  {
    chart.soundings.push_back({at(200.0 + 450 * i, 70), 7.0});
    chart.soundings.push_back({at(200.0 + 450 * i, 130), 7.0});
  }
  CHECK(isTriangleBounded(chart, at(1130, 40)));
}

// A flat triangle belongs to the slope in front of it when its angle is over 135 degrees; exactly 135 is not over,
// whatever the scale of the chart rounds to.
LL_TEST(confidence_bend_ends_at_an_angle_of_exactly_135_degrees)
{
  const auto inBend = [](double scale, double y)
  {
    SparseChart chart = frame();
    chart.scaleX = chart.scaleY = scale;
    chart.contours = {isobath(5.0, {at(-1000, 0), at(0, 0), at(100, -100), at(200, y), at(1200, 0)}),
                      isobath(10.0, {at(-1000, 300), at(1200, 300)})};
    int hint = 0;
    const std::array<double, 2> p{10000.0, -6700.0};
    return DepthEvidenceMap(chart).at(p, p, hint).ground;
  };
  for (const double scale : {100.0, 0.7, 1.0 / 3.0, 3.0, 7.0, 11.0})
  {
    CHECK(inBend(scale, -101) == EvidenceClass::Bounded);
    CHECK(inBend(scale, -100) == EvidenceClass::Assumed);
  }
}

// Whether a place lies on a charted isobath is decided on the grid: the metres of a point on a line round off it.
LL_TEST(confidence_on_a_charted_isobath_does_not_depend_on_rounding)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_wall_sub.chart");
  const DepthEvidenceMap map(chart);
  int hint = 0;
  int places = 0;
  for (const Contour &c : chart.contours)
    for (const Segment &s : c.segments)
      for (int k = 0; k <= 4; ++k)
      {
        const std::array<double, 2> q{static_cast<double>(s.a.x) + 0.25 * k * static_cast<double>(s.b.x - s.a.x),
                                      static_cast<double>(s.a.y) + 0.25 * k * static_cast<double>(s.b.y - s.a.y)};
        const double d = map.at(q, q, hint).isobathM;
        if (d >= 0.0 && d < 1e-6)
        {
          ++places;
          CHECK(d == 0.0);
        }
      }
  CHECK(places > 100);
}
