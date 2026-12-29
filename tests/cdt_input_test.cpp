#include <vector>

#include "cdt_input.h"
#include "chart.h"
#include "chart_audit.h"
#include "point.h"
#include "test_harness.h"

using leadline::auditChartIngest;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::ChartIngestAudit;
using leadline::Contour;
using leadline::Point;
using leadline::Segment;
using leadline::SharedFeature;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::Wall;
using leadline::WallType;

namespace
{

// Small chart: 2 soundings, level 10 contour from two adjacent segments (shared vertex),
// one wall polyline.
SparseChart tinyChart()
{
  SparseChart chart;
  chart.soundings = {Sounding{Point{0, 50}, 12.0}, Sounding{Point{40, 50}, 18.0}};
  Contour c;
  c.level = 10.0;
  c.segments = {Segment{Point{0, 0}, Point{10, 0}}, Segment{Point{10, 0}, Point{20, 0}}};
  chart.contours = {c};
  chart.walls = {Wall{{Point{5, 5}, Point{5, 15}}}};
  return chart;
}

int countWallConstraints(const CdtInput &in)
{
  int n = 0;
  for (const auto &c : in.constraints)
  {
    if (c.wall)
    {
      ++n;
    }
  }
  return n;
}

} // namespace

// Shared vertex of adjacent contour segments deduplicated to single node.
LL_TEST(cdt_input_dedups_shared_contour_vertex)
{
  const CdtInput in = cdtInputFromChart(tinyChart());
  // 2 soundings + 3 contour vertices (0,0)(10,0)(20,0) + 2 wall vertices = 7
  CHECK(in.nodes.size() == 7);
  CHECK(in.depth.size() == in.nodes.size());
}

// Contour segments → regular constraints; wall link → wall-constraint.
LL_TEST(cdt_input_flags_walls)
{
  const CdtInput in = cdtInputFromChart(tinyChart());
  CHECK(in.constraints.size() == 3); // 2 contour + 1 wall
  CHECK(countWallConstraints(in) == 1);
}

// Node depth = contour level / sounding value.
LL_TEST(cdt_input_carries_node_depth)
{
  const CdtInput in = cdtInputFromChart(tinyChart());
  CHECK(in.depth[0] == 12.0); // first sounding
  CHECK(in.depth[2] == 10.0); // first contour vertex → level 10
}

namespace
{

SparseChart sharedLevelChart(bool higherFirst)
{
  SparseChart chart;
  Contour low;
  low.level = 10.0;
  low.segments = {Segment{Point{0, 0}, Point{10, 0}}, Segment{Point{10, 0}, Point{20, 0}}};
  Contour high;
  high.level = 20.0;
  high.segments = {Segment{Point{10, 0}, Point{10, 10}}};
  chart.contours = higherFirst ? std::vector<Contour>{high, low} : std::vector<Contour>{low, high};
  return chart;
}

double depthAt(const CdtInput &in, Point p)
{
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    if (in.nodes[i] == p)
    {
      return in.depth[i];
    }
  }
  return -1000.0;
}

} // namespace

// A charted contour junction (lower contour passes through, higher contour branch starts there) has
// one TIN node; the shallower depth wins regardless of chart block order, and the higher branch is
// audited as a mixed-depth constraint (still committed, never silently dropped).
LL_TEST(cdt_input_shared_level_junction_is_explicit_and_order_independent)
{
  for (const bool higherFirst : {false, true})
  {
    const SparseChart chart = sharedLevelChart(higherFirst);
    const CdtInput in = cdtInputFromChart(chart);
    CHECK(depthAt(in, Point{10, 0}) == 10.0);
    CHECK(in.constraints.size() == 3);
    const ChartIngestAudit audit = auditChartIngest(chart);
    CHECK(audit.contourSegments == 3);
    CHECK(audit.contourConstraints == 3);
    CHECK(audit.uncommittedSegments == 0);
    CHECK(audit.mixedDepthSegments == 1);
    REQUIRE(audit.conflicts.size() == 1);
    CHECK(audit.conflicts[0].pos == (Point{10, 0}));
    CHECK(audit.conflicts[0].contourLevel == 20.0);
    CHECK(audit.conflicts[0].nodeDepth == 10.0);
    CHECK(audit.conflicts[0].shared == SharedFeature::ContourLevel);
  }
}

// A contour vertex sharing an exact coordinate with a sounding keeps the shallower depth (shoal-safe)
// and names the sounding as the cause when it wins.
LL_TEST(cdt_input_shared_sounding_resolves_to_shallower_depth)
{
  SparseChart chart;
  Contour c;
  c.level = 10.0;
  c.segments = {Segment{Point{0, 0}, Point{10, 0}}};
  chart.contours = {c};
  chart.soundings = {Sounding{Point{0, 0}, 15.0}};
  CHECK(depthAt(cdtInputFromChart(chart), Point{0, 0}) == 10.0);
  CHECK(auditChartIngest(chart).conflicts.empty());

  chart.soundings[0].depth = 6.0;
  CHECK(depthAt(cdtInputFromChart(chart), Point{0, 0}) == 6.0);
  const ChartIngestAudit audit = auditChartIngest(chart);
  CHECK(audit.mixedDepthSegments == 1);
  REQUIRE(audit.conflicts.size() == 1);
  CHECK(audit.conflicts[0].shared == SharedFeature::Sounding);
  CHECK(audit.conflicts[0].nodeDepth == 6.0);
}

// A quay can meet an original isobath without replacing its wet elevation.
LL_TEST(cdt_input_shared_quay_preserves_wet_contour_depth)
{
  SparseChart chart;
  Contour c;
  c.level = 10.0;
  c.segments = {Segment{Point{0, 0}, Point{10, 0}}};
  chart.contours = {c};
  Wall wall;
  wall.type = WallType::Quay;
  wall.drySideHeightM = 3.0;
  wall.line = {Point{0, 0}, Point{0, 10}};
  chart.walls = {wall};
  CHECK(depthAt(cdtInputFromChart(chart), Point{0, 0}) == 10.0);
  const ChartIngestAudit audit = auditChartIngest(chart);
  CHECK(audit.mixedDepthSegments == 0);
  CHECK(audit.conflicts.empty());
}

// A zero-length charted segment is not a constraint; the audit counts it as degenerate instead of
// letting it disappear.
LL_TEST(cdt_input_audit_counts_degenerate_segment)
{
  SparseChart chart;
  Contour c;
  c.level = 10.0;
  c.segments = {Segment{Point{5, 5}, Point{5, 5}}};
  chart.contours = {c};
  const CdtInput in = cdtInputFromChart(chart);
  CHECK(in.constraints.empty());
  const ChartIngestAudit audit = auditChartIngest(chart);
  CHECK(audit.contourSegments == 1);
  CHECK(audit.degenerateSegments == 1);
  CHECK(audit.contourConstraints == 0);
  CHECK(audit.uncommittedSegments == 0);
}

// #263: A LAND edge shared with DEPARE/DRGARE and lacking a WALL is added as a wall constraint
// regardless of segment direction, with foot depth = max(0, DRVAL1). Unshared LAND edges (neatline)
// are not added.
LL_TEST(cdt_input_adds_bare_land_depare_shore_at_zero_m)
{
  SparseChart chart;
  leadline::LandArea land;
  land.boundary = {Segment{Point{0, 0}, Point{10, 0}}, Segment{Point{10, 10}, Point{10, 0}},
                   Segment{Point{10, 10}, Point{0, 10}}, Segment{Point{0, 10}, Point{0, 0}}};
  leadline::DeparePolygon dep;
  dep.zmin = 5.0;
  dep.zmax = 10.0;
  dep.boundary = {Segment{Point{10, 0}, Point{20, 0}}, Segment{Point{20, 0}, Point{20, 10}},
                  Segment{Point{20, 10}, Point{10, 10}}, Segment{Point{10, 0}, Point{10, 10}}};
  chart.land = {land};
  chart.depare = {dep};
  const CdtInput in = cdtInputFromChart(chart);
  CHECK(countWallConstraints(in) == 1);
  CHECK(in.nodes.size() == 2);
  CHECK(depthAt(in, Point{10, 0}) == 5.0);
  CHECK(depthAt(in, Point{10, 10}) == 5.0);
}

// #263: Drying DRVAL1 <= 0 maps to 0 m; a shared vertex takes the shallower DRVAL1; a shallower
// sounding wins over DRVAL1.
LL_TEST(cdt_input_bare_shore_uses_shallower_foot_or_sounding)
{
  SparseChart chart;
  leadline::LandArea land;
  land.boundary = {Segment{Point{0, 0}, Point{10, 0}}, Segment{Point{10, 0}, Point{20, 0}},
                   Segment{Point{20, 0}, Point{30, 0}}};
  leadline::DeparePolygon drying;
  drying.zmin = -2.0;
  drying.zmax = 0.0;
  drying.boundary = {Segment{Point{0, 0}, Point{10, 0}}};
  leadline::DeparePolygon shallow;
  shallow.zmin = 2.0;
  shallow.zmax = 5.0;
  shallow.boundary = {Segment{Point{10, 0}, Point{20, 0}}};
  leadline::DeparePolygon deep;
  deep.zmin = 10.0;
  deep.zmax = 15.0;
  deep.boundary = {Segment{Point{20, 0}, Point{30, 0}}};
  chart.land = {land};
  chart.depare = {drying, shallow, deep};
  chart.soundings = {Sounding{Point{30, 0}, 6.0}};
  const CdtInput in = cdtInputFromChart(chart);
  CHECK(countWallConstraints(in) == 3);
  CHECK(depthAt(in, Point{0, 0}) == 0.0);
  CHECK(depthAt(in, Point{10, 0}) == 0.0);
  CHECK(depthAt(in, Point{20, 0}) == 2.0);
  CHECK(depthAt(in, Point{30, 0}) == 6.0);
}

LL_TEST(cdt_input_bare_shore_preserves_a_charted_contour)
{
  SparseChart chart;
  const Segment edge{{0, 0}, {10, 0}};
  chart.land = {leadline::LandArea{{edge}}};
  chart.depare = {leadline::DeparePolygon{2.0, 10.0, {edge}}};
  chart.contours = {Contour{5.0, {edge}}};
  const CdtInput in = cdtInputFromChart(chart);
  CHECK(countWallConstraints(in) == 1);
  CHECK(depthAt(in, edge.a) == 5.0);
  CHECK(depthAt(in, edge.b) == 5.0);
}

// #263: Existing WALL on a LAND/DEPARE edge is not duplicated and keeps its quay dry-side height.
LL_TEST(cdt_input_does_not_duplicate_existing_wall_on_land_depare_edge)
{
  SparseChart chart;
  leadline::LandArea land;
  land.boundary = {Segment{Point{10, 0}, Point{10, 10}}};
  leadline::DeparePolygon dep;
  dep.zmin = 5.0;
  dep.zmax = 10.0;
  dep.boundary = {Segment{Point{10, 0}, Point{10, 10}}};
  Wall quay;
  quay.type = WallType::Quay;
  quay.drySideHeightM = 3.0;
  quay.line = {Point{10, 0}, Point{10, 10}};
  chart.land = {land};
  chart.depare = {dep};
  chart.walls = {quay};
  const CdtInput in = cdtInputFromChart(chart);
  CHECK(countWallConstraints(in) == 1);
  CHECK(depthAt(in, Point{10, 0}) == -3.0);
  CHECK(depthAt(in, Point{10, 10}) == -3.0);
}

// #263: A chart without LAND behaves exactly as before (no shore constraints added from DEPARE).
LL_TEST(cdt_input_without_land_adds_no_shore_constraints)
{
  SparseChart chart;
  leadline::DeparePolygon dep;
  dep.zmin = 5.0;
  dep.zmax = 10.0;
  dep.boundary = {Segment{Point{10, 0}, Point{10, 10}}};
  chart.depare = {dep};
  const CdtInput in = cdtInputFromChart(chart);
  CHECK(countWallConstraints(in) == 0);
  CHECK(in.nodes.empty());
}

// #263: Two DEPARE areas sharing the exact same shore edge yield the shallower DRVAL1 regardless of order.
LL_TEST(cdt_input_two_depare_sharing_whole_edge_takes_shallower)
{
  for (const bool deepFirst : {false, true})
  {
    SparseChart chart;
    leadline::LandArea land;
    land.boundary = {Segment{Point{10, 0}, Point{10, 10}}};
    leadline::DeparePolygon shallow;
    shallow.zmin = 3.0;
    shallow.zmax = 5.0;
    shallow.boundary = {Segment{Point{10, 0}, Point{10, 10}}};
    leadline::DeparePolygon deep;
    deep.zmin = 10.0;
    deep.zmax = 15.0;
    deep.boundary = {Segment{Point{10, 10}, Point{10, 0}}};
    chart.land = {land};
    chart.depare = deepFirst ? std::vector<leadline::DeparePolygon>{deep, shallow}
                             : std::vector<leadline::DeparePolygon>{shallow, deep};
    const CdtInput in = cdtInputFromChart(chart);
    CHECK(countWallConstraints(in) == 1);
    CHECK(depthAt(in, Point{10, 0}) == 3.0);
    CHECK(depthAt(in, Point{10, 10}) == 3.0);
    CHECK(in.partialShoreOverlaps == 0);
  }
}

// #263: Collinear partial overlaps are counted exactly and never emit duplicate constraints over a WALL.
LL_TEST(cdt_input_counts_partial_overlap_and_skips_wall_overlap)
{
  SparseChart splitDep;
  splitDep.land = {leadline::LandArea{{Segment{Point{0, 0}, Point{10, 0}}}}};
  splitDep.depare = {
      leadline::DeparePolygon{4.0, 8.0, {Segment{Point{0, 0}, Point{5, 0}}, Segment{Point{5, 0}, Point{10, 0}}}}};
  const CdtInput inSplit = cdtInputFromChart(splitDep);
  CHECK(inSplit.constraints.empty());
  CHECK(inSplit.partialShoreOverlaps == 1);

  SparseChart partWall;
  partWall.land = {leadline::LandArea{{Segment{Point{0, 0}, Point{10, 0}}}}};
  partWall.depare = {leadline::DeparePolygon{4.0, 8.0, {Segment{Point{0, 0}, Point{10, 0}}}}};
  partWall.walls = {Wall{{Point{0, 0}, Point{5, 0}}, WallType::Coastline, 0.0}};
  const CdtInput inWall = cdtInputFromChart(partWall);
  CHECK(countWallConstraints(inWall) == 1);
  CHECK(inWall.partialShoreOverlaps == 1);
}
