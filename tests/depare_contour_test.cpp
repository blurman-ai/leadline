#include <cstdint>
#include <optional>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "chart_quantizer.h"
#include "densify.h"
#include "depare_contour.h"
#include "geomorph/confidence.h"
#include "geomorph/contour_graph.h"
#include "geomorph/depth_evidence.h"
#include "interpolate/sample.h"
#include "point.h"
#include "quantizer.h"
#include "test_harness.h"
#include "tin_build.h"

using leadline::CdtInput;
using leadline::Contour;
using leadline::DeparePolygon;
using leadline::DepareRestoration;
using leadline::Point;
using leadline::restoreDepareIsobaths;
using leadline::Segment;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::withRestoredIsobaths;

namespace
{

// Rectangular area [x0,x1]×[y0,y1] as 4 boundary segments, depth range [zmin,zmax].
DeparePolygon rectArea(std::int64_t x0, std::int64_t y0, std::int64_t x1, std::int64_t y1, double zmin, double zmax)
{
  DeparePolygon dp;
  dp.zmin = zmin;
  dp.zmax = zmax;
  dp.boundary = {Segment{Point{x0, y0}, Point{x1, y0}}, Segment{Point{x1, y0}, Point{x1, y1}},
                 Segment{Point{x1, y1}, Point{x0, y1}}, Segment{Point{x0, y1}, Point{x0, y0}}};
  return dp;
}

SparseChart meetingAreasChart()
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  chart.depare.push_back(rectArea(0, 0, 10, 10, 0.0, 5.0));
  chart.depare.push_back(rectArea(0, 10, 10, 20, 5.0, 10.0));
  return chart;
}

int countAtLevel(const std::vector<Contour> &cs, double level)
{
  for (const Contour &c : cs)
  {
    if (c.level == level)
    {
      return static_cast<int>(c.segments.size());
    }
  }
  return 0;
}

} // namespace

// Two adjacent areas [0,5] and [5,10], sharing edge, give EXACTLY one isobath at level 5 at junction;
// outer (one-sided) edges produce no isobaths.
LL_TEST(depare_shared_edge_makes_isobath_at_meeting_value)
{
  const SparseChart chart = meetingAreasChart();
  const std::vector<Contour> cs = restoreDepareIsobaths(chart).contours;
  CHECK(cs.size() == 1);
  CHECK(countAtLevel(cs, 5.0) == 1); // exactly the junction edge (0,10)-(10,10)
  CHECK(countAtLevel(cs, 0.0) == 0); // outer edges — not isobaths
  CHECK(countAtLevel(cs, 10.0) == 0);
}

// Non-meeting ranges on shared edge ([0,5] and [7,10]) do NOT produce isobath (S-58 Check 44).
LL_TEST(depare_nonmeeting_ranges_make_no_isobath)
{
  SparseChart chart = meetingAreasChart();
  chart.depare[1].zmin = 7.0;
  const std::vector<Contour> cs = restoreDepareIsobaths(chart).contours;
  CHECK(cs.empty());
}

// Isobath lies at junction of ranges of both areas (bracket): level = max(zmin) = min(zmax),
// not shallower than shallow area and not deeper than deep area.
LL_TEST(depare_isobath_brackets_both_ranges)
{
  SparseChart chart = meetingAreasChart();
  chart.depare[0].zmin = 2.0;
  chart.depare[0].zmax = 8.0;
  chart.depare[1].zmin = 8.0;
  chart.depare[1].zmax = 15.0;
  const std::vector<Contour> cs = restoreDepareIsobaths(chart).contours;
  REQUIRE(cs.size() == 1);
  const double lv = cs[0].level;
  CHECK(lv == 8.0);
  CHECK(lv >= 2.0 && lv <= 8.0);  // in range of shallow area
  CHECK(lv >= 8.0 && lv <= 15.0); // and in range of deep area
}

namespace
{

struct Endpoints
{
  std::int64_t ax = 0;
  std::int64_t ay = 0;
  std::int64_t bx = 0;
  std::int64_t by = 0;
};

bool hasEndpoints(const Segment &s, Endpoints e)
{
  return s.a.x == e.ax && s.a.y == e.ay && s.b.x == e.bx && s.b.y == e.by;
}

} // namespace

// A straight cut that is 5 m on one piece and has no common limit on the next is a seam of two source cells.
LL_TEST(depare_restoration_ignores_seam_between_source_cells)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  chart.depare.push_back(rectArea(0, 0, 10, 10, 0.0, 5.0));
  chart.depare.push_back(rectArea(10, 0, 20, 10, 5.0, 9.0));
  DeparePolygon coarse = rectArea(0, 10, 20, 20, 5.0, 18.0);
  coarse.boundary[0] = Segment{Point{0, 10}, Point{10, 10}};
  coarse.boundary.push_back(Segment{Point{10, 10}, Point{20, 10}});
  chart.depare.push_back(coarse);

  const std::vector<Contour> cs = restoreDepareIsobaths(chart).contours;
  REQUIRE(cs.size() == 1);
  REQUIRE(cs[0].segments.size() == 1); // only the border of the two fine areas, x = 10
  CHECK(cs[0].segments[0].a.x == 10 && cs[0].segments[0].b.x == 10);
}

// The chart draws another level on part of the border: the charted line stays alone there.
LL_TEST(depare_restoration_yields_to_charted_isobath_of_another_level)
{
  SparseChart chart = meetingAreasChart();
  Contour charted;
  charted.level = 4.0;
  charted.segments.push_back(Segment{Point{0, 10}, Point{4, 10}});
  chart.contours.push_back(charted);

  const DepareRestoration restored = restoreDepareIsobaths(chart);
  REQUIRE(restored.contours.size() == 1);
  REQUIRE(restored.contours[0].segments.size() == 1);
  CHECK(hasEndpoints(restored.contours[0].segments[0], Endpoints{4, 10, 10, 10}));
}

LL_TEST(depare_restoration_closes_partial_gap_in_charted_isobath)
{
  SparseChart chart = meetingAreasChart();
  Contour charted;
  charted.level = 5.0;
  charted.segments.push_back(Segment{Point{0, 10}, Point{4, 10}});
  chart.contours.push_back(charted);

  const DepareRestoration restored = restoreDepareIsobaths(chart);
  REQUIRE(restored.contours.size() == 1);
  REQUIRE(restored.contours[0].segments.size() == 1);
  CHECK(restored.contours[0].level == 5.0);
  CHECK(hasEndpoints(restored.contours[0].segments[0], Endpoints{4, 10, 10, 10}));
  CHECK(restored.contours[0].segments[0].restored);
  CHECK(restored.rejections.empty());
}

LL_TEST(depare_restoration_closes_open_isobath_chain_for_classifier)
{
  SparseChart chart = meetingAreasChart();
  Contour charted;
  charted.level = 5.0;
  charted.segments.push_back(Segment{Point{0, 0}, Point{10, 0}});
  charted.segments.push_back(Segment{Point{10, 0}, Point{10, 10}});
  charted.segments.push_back(Segment{Point{0, 0}, Point{0, 10}});
  chart.contours.push_back(charted);
  Contour distant;
  distant.level = 8.0;
  distant.segments.push_back(Segment{Point{0, 20}, Point{10, 20}});
  chart.contours.push_back(distant);

  const SparseChart model = withRestoredIsobaths(chart);
  const leadline::ContourGraph graph = leadline::buildContourGraph(model);
  REQUIRE(graph.lines.size() == 2);
  const bool closedFive = graph.lines[0].level == 5.0 ? graph.lines[0].closed : graph.lines[1].closed;
  CHECK(closedFive);
}

LL_TEST(depare_restoration_nonmeeting_ranges_restore_nothing)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  chart.depare.push_back(rectArea(0, 0, 10, 10, 0.0, 5.0));
  chart.depare.push_back(rectArea(0, 10, 10, 20, 6.0, 10.0));
  const DepareRestoration restored = restoreDepareIsobaths(chart);
  CHECK(restored.contours.empty());
  CHECK(withRestoredIsobaths(chart).contours.empty());
}

LL_TEST(depare_restoration_wrong_side_sounding_suppresses_piece)
{
  SparseChart chart = meetingAreasChart();
  chart.soundings.push_back(Sounding{Point{5, 9}, 6.0});

  const DepareRestoration restored = restoreDepareIsobaths(chart);
  CHECK(restored.contours.empty());
  REQUIRE(restored.rejections.size() == 1);
  CHECK(restored.rejections[0].sounding.pos.x == 5);
  CHECK(restored.rejections[0].sounding.pos.y == 9);
  CHECK(restored.rejections[0].level == 5.0);
}

LL_TEST(depare_restoration_never_leaves_the_contour_frame)
{
  SparseChart chart = meetingAreasChart();
  chart.contours.push_back(Contour{1.0,
                                   {Segment{Point{0, 0}, Point{20, 0}}, Segment{Point{20, 0}, Point{20, 20}},
                                    Segment{Point{20, 20}, Point{0, 20}}, Segment{Point{0, 20}, Point{0, 0}}}});
  chart.depare.clear();
  const DeparePolygon shallow = rectArea(-10, 5, 10, 15, 0.0, 5.0);
  const DeparePolygon deep = rectArea(-10, -5, 10, 5, 5.0, 10.0);
  chart.depare = {shallow, deep};
  const DepareRestoration out = restoreDepareIsobaths(chart);
  CHECK(out.contours.empty());
  CHECK(out.frameEdges == 1);
}

LL_TEST(depare_restoration_never_duplicates_charted_isobath)
{
  SparseChart chart = meetingAreasChart();
  Contour charted;
  charted.level = 5.0;
  charted.segments.push_back(Segment{Point{0, 10}, Point{10, 10}});
  chart.contours.push_back(charted);

  const DepareRestoration restored = restoreDepareIsobaths(chart);
  CHECK(restored.contours.empty());
  const SparseChart model = withRestoredIsobaths(chart);
  REQUIRE(model.contours.size() == 1);
  CHECK(model.contours[0].segments.size() == 1);
  CHECK(!(model.contours[0].segments[0].restored));
}

LL_TEST(depare_restoration_chart_without_depare_is_unchanged)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  chart.soundings.push_back(Sounding{Point{1, 1}, 3.0});
  const CdtInput before = cdtInputFromChart(chart);
  const SparseChart model = withRestoredIsobaths(chart);
  const CdtInput after = cdtInputFromChart(model);
  CHECK(model.contours.empty());
  CHECK(after.nodes.size() == before.nodes.size());
  CHECK(after.constraints.size() == before.constraints.size());
}

namespace
{

bool sameEndpoints(const Point &a0, const Point &b0, const Point &a1, const Point &b1)
{
  return (a0 == a1 && b0 == b1) || (a0 == b1 && b0 == a1);
}

bool hasConstraint(const CdtInput &in, const Point &a, const Point &b)
{
  for (const leadline::ConstraintSegment &c : in.constraints)
  {
    if (sameEndpoints(in.nodes[static_cast<std::size_t>(c.u)], in.nodes[static_cast<std::size_t>(c.v)], a, b))
    {
      return true;
    }
  }
  return false;
}

} // namespace

LL_TEST(depare_restoration_zero_level_beside_drying_ground)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  chart.depare.push_back(rectArea(0, 0, 10, 10, -2.0, 0.0));
  chart.depare.push_back(rectArea(0, 10, 10, 20, 0.0, 5.0));

  const DepareRestoration restored = restoreDepareIsobaths(chart);
  REQUIRE(restored.contours.size() == 1);
  CHECK(restored.contours[0].level == 0.0);
  CHECK(hasEndpoints(restored.contours[0].segments[0], Endpoints{0, 10, 10, 10}));
}

LL_TEST(depare_restoration_piece_reaches_shore_end)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  chart.depare.push_back(rectArea(0, 0, 5, 10, 0.0, 5.0));
  chart.depare.push_back(rectArea(5, 0, 10, 10, 5.0, 10.0));
  leadline::Wall shore;
  shore.line = {Point{5, 10}, Point{5, 20}};
  chart.walls.push_back(shore);

  const DepareRestoration restored = restoreDepareIsobaths(chart);
  REQUIRE(restored.contours.size() == 1);
  REQUIRE(restored.contours[0].segments.size() == 1);
  const Segment piece = restored.contours[0].segments[0];
  CHECK(sameEndpoints(piece.a, piece.b, Point{5, 0}, Point{5, 10}));
}

LL_TEST(depare_restoration_never_uses_chart_frame_edge)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  chart.depare.push_back(rectArea(0, 0, 10, 10, 0.0, 5.0));
  chart.depare.push_back(rectArea(0, 0, 10, 10, 5.0, 10.0));

  const DepareRestoration restored = restoreDepareIsobaths(chart);
  CHECK(restored.contours.empty());
  CHECK(restored.frameEdges == 4);
}

LL_TEST(depare_restoration_level_inside_neighbour_range_restores_nothing)
{
  SparseChart insideDeep = meetingAreasChart();
  insideDeep.depare[0].zmin = 10.0;
  insideDeep.depare[0].zmax = 20.0;
  insideDeep.depare[1].zmin = 13.0;
  insideDeep.depare[1].zmax = 13.0;
  SparseChart insideNonzero = meetingAreasChart();
  insideNonzero.depare[0].zmin = 10.0;
  insideNonzero.depare[0].zmax = 20.0;
  insideNonzero.depare[1].zmin = 13.0;
  insideNonzero.depare[1].zmax = 18.0;
  SparseChart boundaryExact = insideDeep;
  boundaryExact.depare[0].zmax = 13.0;
  SparseChart bothExact = boundaryExact;
  bothExact.depare[0].zmin = 13.0;

  CHECK(restoreDepareIsobaths(insideDeep).contours.empty());
  CHECK(restoreDepareIsobaths(insideNonzero).contours.empty());
  CHECK(restoreDepareIsobaths(boundaryExact).contours.empty());
  CHECK(restoreDepareIsobaths(bothExact).contours.empty());
}

LL_TEST(depare_restoration_enters_cdt_once_and_as_exact_constraint)
{
  const SparseChart chart = meetingAreasChart();
  const CdtInput direct = cdtInputFromChart(chart);
  const CdtInput merged = cdtInputFromChart(withRestoredIsobaths(chart));

  CHECK(hasConstraint(direct, Point{0, 10}, Point{10, 10}));
  CHECK(direct.nodes.size() == merged.nodes.size());
  CHECK(direct.constraints.size() == merged.constraints.size());
}

LL_TEST(depare_restoration_holds_surface_on_piece)
{
  SparseChart chart = meetingAreasChart();
  chart.soundings = {Sounding{Point{0, 0}, 2.0}, Sounding{Point{10, 0}, 2.0}, Sounding{Point{0, 20}, 8.0},
                     Sounding{Point{10, 20}, 8.0}};

  const leadline::SurfaceBuild surface =
      leadline::buildSurface(chart, leadline::surface::SurfaceMethod::Naive, leadline::SurfaceParams{});
  const leadline::Dcel dcel = leadline::buildDcel(surface.tin.ct);
  const leadline::Quantizer quant = leadline::quantizerFromChart(chart);
  const std::optional<double> depth = leadline::sampleDepth(surface.tin, dcel, quant.toGrid(5.0, 10.0));
  REQUIRE(depth.has_value());
  CHECK(*depth == 5.0);
}

LL_TEST(depth_evidence_split_restored_piece_is_not_charted)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  Segment restored{Point{0, 10}, Point{10, 10}};
  restored.restored = true;
  chart.contours.push_back(Contour{5.0, {restored, Segment{Point{5, 0}, Point{5, 10}}}});

  leadline::DepthEvidenceMap evidence(chart);
  int hint = 0;
  const leadline::DepthEvidence at = evidence.at({6.0, 10.0}, {6.0, 11.0}, hint);
  CHECK(at.isobathM == 1.0);
}
