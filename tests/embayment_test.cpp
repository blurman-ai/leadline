#include <cstdio>
#include <sstream>
#include <vector>

#include "chart_reader.h"
#include "geomorph/embayment.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

SparseChart fixtureChart(const char *relative)
{
  return readChart(std::string(LEADLINE_FIXTURES_DIR) + "/synthetic/regions/" + relative);
}

std::vector<Segment> ringSegments(const std::vector<Point> &ring)
{
  std::vector<Segment> out;
  for (std::size_t i = 0; i + 1 < ring.size(); ++i)
  {
    out.push_back({ring[i], ring[i + 1]});
  }
  return out;
}

std::vector<Point> bayCoast()
{
  return {{0, 500},   {100, 500}, {200, 500}, {300, 580}, {400, 720}, {500, 760},
          {600, 720}, {700, 580}, {800, 500}, {900, 500}, {1000, 500}};
}

LandArea mainlandNorthOf(const std::vector<Point> &coast)
{
  std::vector<Point> ring{{0, 1000}, {1000, 1000}};
  for (auto it = coast.rbegin(); it != coast.rend(); ++it)
  {
    ring.push_back(*it);
  }
  ring.push_back(ring.front());
  return LandArea{ringSegments(ring)};
}

SparseChart bayChart() { return fixtureChart("evidence_empty_bay.chart"); }

SparseChart straightCoastChart()
{
  SparseChart chart;
  const std::vector<Point> coast{{0, 500}, {200, 500}, {400, 500}, {600, 500}, {800, 500}, {1000, 500}};
  chart.walls.push_back({coast, WallType::Coastline, 0.0});
  chart.land.push_back(mainlandNorthOf(coast));
  return chart;
}

void addContourLine(SparseChart &chart, double level, const std::vector<Point> &line)
{
  Contour contour;
  contour.level = level;
  for (std::size_t i = 0; i + 1 < line.size(); ++i)
  {
    contour.segments.push_back({line[i], line[i + 1]});
  }
  chart.contours.push_back(contour);
}

std::vector<Point> verticalLine(int x, int y0, int y1, int step)
{
  std::vector<Point> out;
  for (int y = y0; y <= y1; y += step)
  {
    out.push_back({x, y});
  }
  return out;
}

SparseChart corridorChart(bool farFrame)
{
  SparseChart chart;
  addContourLine(chart, 10.0, verticalLine(100, 100, 1100, 100));
  addContourLine(chart, 10.0, verticalLine(160, 100, 1100, 100));
  if (farFrame)
  {
    chart.soundings.push_back({{-500, -500}, 12.0, SoundingRole::Cartographic});
    chart.soundings.push_back({{700, 1500}, 12.0, SoundingRole::Cartographic});
  }
  return chart;
}

} // namespace

LL_TEST(embayment_detects_evidence_empty_bay)
{
  const SparseChart chart = bayChart();
  const WaterCompartmentSet result = detectWaterCompartments(chart);
  std::fprintf(stderr, "  bay candidates=%zu coastChains=%d noEvidence=%d rejected=%d\n", result.compartments.size(),
               result.coastChains, result.chainsWithoutWaterSideEvidence, result.rejectedClosureCrossings);
  REQUIRE(result.compartments.size() == 1);
  const WaterCompartment &bay = result.compartments.front();
  CHECK(bay.kind == WaterCompartmentKind::Embayment);
  CHECK(bay.mechanism == CompartmentMechanism::CoastlineBend);
  CHECK(bay.evidence == CompartmentEvidence::EvidenceEmpty);
  CHECK(bay.closures.size() == 1);
  CHECK(bay.basePoints.size() == 2);
  REQUIRE(bay.headPoints.size() == 1);
  CHECK(bay.headPoints.front().pos.x == 500);
  CHECK(bay.headPoints.front().pos.y == 760);
  CHECK(bay.widthM > 590.0 && bay.widthM < 610.0);
  CHECK(bay.indentDepthM > 250.0 && bay.indentDepthM < 270.0);
  CHECK(bay.areaM2 > 80000.0);
  CHECK(!bay.boundarySegments.empty());
  CHECK(bay.boundarySegments.back().source == CompartmentBoundarySource::MouthClosure);
}

LL_TEST(embayment_rejects_straight_coast)
{
  const WaterCompartmentSet result = detectWaterCompartments(straightCoastChart());
  CHECK(result.compartments.empty());
}

LL_TEST(embayment_reports_sparse_soundings_as_evidence_class)
{
  SparseChart chart = bayChart();
  chart.soundings.push_back({{500, 550}, 4.0, SoundingRole::Cartographic});
  const WaterCompartmentSet result = detectWaterCompartments(chart);
  REQUIRE(result.compartments.size() == 1);
  CHECK(result.compartments.front().evidence == CompartmentEvidence::SoundingsOnly);
}

LL_TEST(embayment_preserves_island_hole)
{
  SparseChart chart = bayChart();
  const std::vector<Point> island{{470, 530}, {530, 530}, {530, 570}, {470, 570}, {470, 530}};
  chart.land.push_back(LandArea{ringSegments(island)});
  const WaterCompartmentSet result = detectWaterCompartments(chart);
  REQUIRE(result.compartments.size() == 1);
  REQUIRE(result.compartments.front().holes.size() == 1);
  CHECK(result.compartments.front().holes.front().source == CompartmentBoundarySource::LandArea);
  CHECK(result.compartments.front().holes.front().ring.size() == 4);
}

LL_TEST(embayment_detects_same_level_contour_corridor)
{
  const SparseChart chart = corridorChart(true);
  const WaterCompartmentSet result = detectWaterCompartments(chart);
  std::fprintf(stderr, "  corridor candidates=%zu contourLines=%d\n", result.compartments.size(), result.contourLines);
  REQUIRE(result.compartments.size() == 1);
  const WaterCompartment &corridor = result.compartments.front();
  CHECK(corridor.kind == WaterCompartmentKind::OpenCorridor);
  CHECK(corridor.mechanism == CompartmentMechanism::ContourCorridor);
  CHECK(corridor.closures.size() == 2);
  CHECK(corridor.basePoints.size() == 4);
  CHECK(corridor.widthM > 55.0 && corridor.widthM < 65.0);
  CHECK(corridor.lengthM > 995.0 && corridor.lengthM < 1005.0);
  CHECK(corridor.elongation > 5.0);
}

LL_TEST(embayment_rejects_frame_spanning_parallel_shelf)
{
  const SparseChart chart = corridorChart(false);
  const WaterCompartmentSet result = detectWaterCompartments(chart);
  CHECK(result.compartments.empty());
}

LL_TEST(embayment_marks_contour_evidence_inside_bay)
{
  SparseChart chart = bayChart();
  Contour contour;
  contour.level = 5.0;
  contour.segments.push_back({{490, 550}, {510, 550}});
  chart.contours.push_back(contour);
  const WaterCompartmentSet result = detectWaterCompartments(chart);
  REQUIRE(result.compartments.size() == 1);
  CHECK(result.compartments.front().evidence == CompartmentEvidence::ContourEvidence);
}

LL_TEST(embayment_rejects_closed_contour_rings)
{
  SparseChart chart;
  const std::vector<Point> ringA{{100, 100}, {200, 100}, {200, 200}, {100, 200}, {100, 100}};
  const std::vector<Point> ringB{{260, 100}, {360, 100}, {360, 200}, {260, 200}, {260, 100}};
  addContourLine(chart, 10.0, ringA);
  addContourLine(chart, 10.0, ringB);
  const WaterCompartmentSet result = detectWaterCompartments(chart);
  CHECK(result.compartments.empty());
}

LL_TEST(embayment_rejects_mouth_closure_crossing_island)
{
  SparseChart chart = bayChart();
  const std::vector<Point> blocker{{480, 480}, {520, 480}, {520, 520}, {480, 520}, {480, 480}};
  chart.land.push_back(LandArea{ringSegments(blocker)});
  const WaterCompartmentSet result = detectWaterCompartments(chart);
  CHECK(result.compartments.empty());
}

LL_TEST(embayment_rejects_vertex_crossing_of_closed_hole)
{
  SparseChart chart = bayChart();
  const std::vector<Point> diamond{{480, 500}, {500, 480}, {520, 500}, {500, 520}, {480, 500}};
  chart.land.push_back(LandArea{ringSegments(diamond)});
  const WaterCompartmentSet result = detectWaterCompartments(chart);
  CHECK(result.compartments.empty());
}

LL_TEST(embayment_recovers_forked_inlet_scale_hierarchy)
{
  const SparseChart chart = fixtureChart("forked_inlet_geometry.chart");
  const WaterCompartmentSet result = detectWaterCompartments(chart);
  REQUIRE(result.compartments.size() == 4);
  int root = -1;
  double largest = 0.0;
  for (const WaterCompartment &comp : result.compartments)
  {
    if (comp.parent < 0 && comp.areaM2 > largest)
    {
      root = comp.id;
      largest = comp.areaM2;
    }
  }
  REQUIRE(root >= 0);
  CHECK(result.compartments[static_cast<std::size_t>(root)].children.size() == 2);
  int leafBranches = 0;
  int grandchildren = 0;
  for (const WaterCompartment &comp : result.compartments)
  {
    if (comp.children.empty() && comp.areaM2 < 10000.0)
    {
      ++leafBranches;
    }
    if (comp.parent >= 0 && comp.parent != root)
    {
      ++grandchildren;
    }
  }
  CHECK(leafBranches == 2);
  CHECK(grandchildren == 1);
}

LL_TEST(embayment_region_fixtures_reject_flat_slope_and_closed_pit)
{
  CHECK(detectWaterCompartments(fixtureChart("flat_shelf.chart")).compartments.empty());
  CHECK(detectWaterCompartments(fixtureChart("linear_slope_stripes.chart")).compartments.empty());
  CHECK(detectWaterCompartments(fixtureChart("pit_in_shelf.chart")).compartments.empty());
}

LL_TEST(embayment_export_is_deterministic_and_carries_provenance)
{
  const SparseChart chart = bayChart();
  const WaterCompartmentSet result = detectWaterCompartments(chart);
  std::ostringstream first;
  std::ostringstream second;
  writeWaterCompartments(first, result);
  writeWaterCompartments(second, result);
  CHECK(first.str() == second.str());
  CHECK(first.str().find("COMPARTMENT 0 ") != std::string::npos);
  CHECK(first.str().find("BOUNDARY 0 0 0 ") != std::string::npos);
  CHECK(first.str().find("CLOSURE 0 1 ") != std::string::npos);
  CHECK(first.str().find("POINT 0 2 ") != std::string::npos);
}

LL_TEST(embayment_rejects_small_wall_base_pocket)
{
  SparseChart chart;
  const std::vector<Point> coast{{0, 500},   {200, 500}, {250, 500}, {250, 450},
                                 {300, 450}, {300, 500}, {500, 500}, {1000, 500}};
  chart.walls.push_back({coast, WallType::Coastline, 0.0});
  chart.land.push_back(mainlandNorthOf(coast));
  const WaterCompartmentSet result = detectWaterCompartments(chart);
  CHECK(result.compartments.empty());
}
