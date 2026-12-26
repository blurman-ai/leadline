#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/confidence.h"
#include "interpolate/sample.h"
#include "point.h"
#include "test_harness.h"
#include "tin_build.h"

using leadline::baryDepth;
using leadline::buildTinField;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::confidenceAt;
using leadline::ConfidenceField;
using leadline::ConfidenceLayer;
using leadline::ConstrainedTriangulation;
using leadline::Contour;
using leadline::delaunayConstrained;
using leadline::EvidenceClass;
using leadline::locateFace;
using leadline::Point;
using leadline::referenceScale;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::TinField;

namespace
{

TinField triTin()
{
  SparseChart c;
  c.soundings = {Sounding{Point{0, 0}, 10.0}, Sounding{Point{1000, 0}, 20.0}, Sounding{Point{500, 800}, 15.0}};
  CdtInput in = cdtInputFromChart(c);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return buildTinField(ct, in.depth);
}

} // namespace

// At vertex (d=0) confidence = 1; far from nodes at center — noticeably lower; always in (0,1].
LL_TEST(confidence_high_at_node_low_in_gap)
{
  const TinField tin = triTin();
  const double dRef = referenceScale(tin);
  CHECK(confidenceAt(tin, 0, Point{0, 0}, dRef) == 1.0); // at vertex
  const double centre = confidenceAt(tin, 0, Point{500, 267}, dRef);
  CHECK(centre > 0.0 && centre < 1.0);                       // in gap
  CHECK(centre < confidenceAt(tin, 0, Point{20, 16}, dRef)); // near vertex confidence higher
}

// Monotonicity: farther from nearest node → lower confidence; determinism.
LL_TEST(confidence_monotone_and_deterministic)
{
  const TinField tin = triTin();
  const double dRef = referenceScale(tin);
  CHECK(confidenceAt(tin, 0, Point{100, 50}, dRef) > confidenceAt(tin, 0, Point{300, 200}, dRef));
  CHECK(confidenceAt(tin, 0, Point{300, 200}, dRef) == confidenceAt(tin, 0, Point{300, 200}, dRef));
}

namespace
{

TinField stripTin(SparseChart &chart, CdtInput &input)
{
  // Two nested closed contour rings: 20 m outside, 10 m inside. The bottom strip between y=0 and
  // y=700 is a simple synthetic strip with an exact charted skeleton on both sides.
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  chart.originX = 0.0;
  chart.originY = 0.0;
  auto ring = [](double level, int x0, int y0, int x1, int y1)
  {
    Contour c;
    c.level = level;
    const std::vector<Point> p{Point{x0, y0}, Point{x1, y0}, Point{x1, y1}, Point{x0, y1}};
    for (int i = 0; i < 4; ++i)
    {
      c.segments.push_back(leadline::Segment{p[static_cast<std::size_t>(i)], p[static_cast<std::size_t>((i + 1) % 4)]});
    }
    return c;
  };
  chart.contours = {ring(20.0, 0, 0, 2000, 2000), ring(10.0, 700, 700, 1300, 1300)};
  input = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(input.nodes, input.constraints);
  return buildTinField(ct, input.depth);
}

} // namespace

// #171 DoD, narrowed by #257: product confidence is greatest and sure at original vertices with charted depth between
// two levels around them, least where one side of the line is an empty pocket (inside the 10 m ring), and monotone
// non-increasing with distance into a synthetic contour strip (until the strip centreline; the test stops there).
LL_TEST(product_confidence_originals_one_and_strip_monotone)
{
  SparseChart chart;
  CdtInput input;
  const TinField tin = stripTin(chart, input);
  const ConfidenceField confidence(chart);

  const ConfidenceLayer layer = confidence.layer(tin, {});
  for (std::size_t v = 0; v < layer.vertices.size(); ++v)
  {
    const bool pocket = tin.depth[v] == 10.0;
    // 10 m in 700 m: an error of 20 m in the position of the line is 0.29 m of depth, against a ruler of 1.4 m.
    CHECK(pocket ? layer.vertices[v].value < leadline::kBoundedConfidence
                 : std::abs(layer.vertices[v].value - 0.96) < 0.01);
    CHECK(layer.vertices[v].evidence == (pocket ? EvidenceClass::Assumed : EvidenceClass::Measured));
  }

  double previous = 2.0;
  for (const int y : {20, 100, 200, 300})
  {
    const Point q{1000, y};
    const leadline::Dcel dcel = leadline::buildDcel(tin.ct);
    const int face = locateFace(dcel, q, 0);
    REQUIRE(face >= 0);
    const double depth = leadline::baryDepth(tin, face, q);
    const double c = confidence.atGrid(tin, face, {1000.0, static_cast<double>(y)}, depth);
    CHECK(c > 0.0 && c < 1.0);
    CHECK(c <= previous);
    previous = c;
  }
}

// #208 DoD: a synthetic node pushed three local level intervals away from the chart's bracket-implied
// linear height must fall below the 0.55 hatching threshold, while the same node at the bracket-implied
// height keeps the density-driven confidence.
LL_TEST(product_confidence_hatches_spline_overshoot_three_intervals)
{
  SparseChart chart;
  CdtInput input;
  const TinField base = stripTin(chart, input);
  const int origN = static_cast<int>(input.nodes.size());
  const Point q{1000, 20};
  const leadline::Dcel baseDcel = leadline::buildDcel(base.ct);
  const int baseFace = locateFace(baseDcel, q, 0);
  REQUIRE(baseFace >= 0);
  const double zP1 = baryDepth(base, baseFace, q);

  input.nodes.push_back(q);
  input.depth.push_back(zP1 + 3.0 * 10.0); // charted rungs 10 and 20: three intervals above the bracket height
  input.wallNode.push_back(false);
  const ConstrainedTriangulation pushedCt = delaunayConstrained(input.nodes, input.constraints);
  const TinField pushedTin = buildTinField(pushedCt, input.depth);
  const ConfidenceField confidence(chart);
  CHECK(confidence.layer(pushedTin, {}).vertices.back().value < 0.55);

  input.depth[static_cast<std::size_t>(origN)] = zP1;
  const ConstrainedTriangulation okCt = delaunayConstrained(input.nodes, input.constraints);
  const TinField okTin = buildTinField(okCt, input.depth);
  CHECK(confidence.layer(okTin, {}).vertices.back().value > 0.55);
}

// #263 + #257: a bare LAND-DEPARE shore edge with DRVAL1=10 m is a limit, not a measurement:
// never Measured (green) and never counts as the second side for Bounded (amber).
LL_TEST(confidence_bare_land_shore_is_not_measured_or_bounded_side)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  chart.land = {leadline::LandArea{
      {leadline::Segment{Point{-500, 0}, Point{0, 0}}, leadline::Segment{Point{0, 0}, Point{0, 1000}},
       leadline::Segment{Point{0, 1000}, Point{-500, 1000}}, leadline::Segment{Point{-500, 1000}, Point{-500, 0}}}}};
  chart.depare = {leadline::DeparePolygon{
      10.0,
      20.0,
      {leadline::Segment{Point{0, 0}, Point{1000, 0}}, leadline::Segment{Point{1000, 0}, Point{1000, 1000}},
       leadline::Segment{Point{1000, 1000}, Point{0, 1000}}, leadline::Segment{Point{0, 1000}, Point{0, 0}}}}};
  Contour c;
  c.level = 20.0;
  c.segments = {leadline::Segment{Point{1000, 0}, Point{1000, 1000}}};
  chart.contours = {c};
  chart.soundings = {Sounding{Point{500, 500}, 15.0}};

  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  const TinField tin = buildTinField(ct, in.depth);
  const ConfidenceField confidence(chart);
  const ConfidenceLayer layer = confidence.layer(tin, {});
  for (std::size_t v = 0; v < tin.ct.mesh.vertices.size(); ++v)
  {
    const Point p = tin.ct.mesh.vertices[v];
    if (p.x == 0)
    {
      CHECK(layer.vertices[v].evidence == EvidenceClass::Assumed);
    }
  }
  const leadline::Dcel dcel = leadline::buildDcel(tin.ct);
  const int f = locateFace(dcel, Point{200, 500}, 0);
  REQUIRE(f >= 0);
  CHECK(confidence.at(tin, f, {200.0, 500.0}, baryDepth(tin, f, Point{200, 500})).evidence == EvidenceClass::Assumed);
}
