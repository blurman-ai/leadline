// #257: what the chart says about a place decides whether it can be sure. Scenes in metres, 100 grid units each, built
// by the product surface with everything on.
#include <algorithm>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include "chart_reader.h"
#include "densify.h"
#include "geomorph/confidence.h"
#include "geomorph/depth_evidence.h"
#include "geomorph/flat_correct.h"
#include "interpolate/sample.h"
#include "land_mask.h"
#include "test_harness.h"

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
  REQUIRE(built.at(at(903, 31)).evidence == EvidenceClass::Measured);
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
  chart.soundings.push_back({at(705, 200), 4.0}); // outside the circle of the square from 800 to 1200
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
  chart.soundings.push_back({at(1500, 20), 1.0});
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
  CHECK(without.at(at(1500, 395)).value > 1.0 / 3.0);
}

// The border of two depth areas is no isobath: nobody charted a depth there.
LL_TEST(confidence_depth_areas_are_no_evidence)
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

// Soundings 500 m apart on a level ground: the place between them is an interpolation, however good.
LL_TEST(confidence_between_soundings_is_assumed)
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
    CHECK(built.at(at(1500 + off, 1500 + off)).evidence == EvidenceClass::Assumed);
    CHECK(built.at(at(1500 + off, 1500 + off)).value < kSureConfidence);
  }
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
  CHECK(Built(chart).at(at(800, -3)).evidence == EvidenceClass::Bounded);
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
  CHECK(built.at(at(3000, 1125)).value < 1.0 / 3.0);
}

// On a cliff the depth beside a line is not that of the line: 20 m of error in its position are metres of depth.
LL_TEST(confidence_beside_a_line_on_a_steep_slope_is_not_sure)
{
  const auto beside = [](double strip)
  {
    SparseChart chart = frame();
    for (int i = 0; i < 4; ++i)
      chart.contours.push_back(isobath(20.0 + 10.0 * i, dense({at(0, strip * i), at(3000, strip * i)}, 25)));
    return Built(chart).at(at(1500, strip + 2)).value;
  };
  CHECK(beside(60) < 1.0 / 3.0);
  CHECK(beside(400) > kSureConfidence);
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
