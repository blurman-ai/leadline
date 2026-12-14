#include <array>
#include <cstddef>
#include <fstream>
#include <vector>

#include "cdt_input.h"
#include "chart_reader.h"
#include "chart_writer.h"
#include "densify.h"
#include "point.h"
#include "service/service_worker.h"
#include "test_harness.h"
#include "test_scratch.h"

using leadline::buildSurface;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::Point;
using leadline::readChart;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::SurfaceBuild;
using leadline::SurfaceParams;
using leadline::Wall;
using leadline::WallType;
using leadline::writeChart;

namespace
{

SparseChart wallChart(Wall wall)
{
  SparseChart c;
  for (int j = 0; j < 5; ++j)
  {
    for (int i = 0; i < 5; ++i)
    {
      c.soundings.push_back(Sounding{Point{i * 100, j * 100}, 10.0 + i});
    }
  }
  c.walls = {std::move(wall)};
  return c;
}

Wall verticalWall(WallType type, double drySideHeightM)
{
  Wall wall{{Point{250, 50}, Point{250, 350}}};
  wall.type = type;
  wall.drySideHeightM = drySideHeightM;
  return wall;
}

std::vector<double> originalWallDepths(const SurfaceBuild &surface)
{
  std::vector<double> out;
  for (std::size_t i = 0; i < static_cast<std::size_t>(surface.originalNodeCount); ++i)
  {
    if (surface.input.wallNode[i])
    {
      out.push_back(surface.input.depth[i]);
    }
  }
  return out;
}

void requireWallDepth(const std::vector<double> &depths, double expected)
{
  REQUIRE(!depths.empty());
  for (const double depth : depths)
  {
    CHECK(depth == expected);
  }
}

} // namespace

// The chart format carries wall type and dry-side height; round-trip must preserve both rather than
// re-inferring wall semantics downstream.
LL_TEST(wall_type_and_height_roundtrip)
{
  const SparseChart fixture = readChart(LEADLINE_FIXTURES_DIR "/synthetic/quay_typed.chart");
  REQUIRE(fixture.walls.size() == 1);
  CHECK(fixture.walls[0].type == WallType::Quay);
  CHECK(fixture.walls[0].drySideHeightM == 4.25);

  const std::string path = lltest::scratchPath("wall_type_roundtrip.chart");
  writeChart(fixture, path);
  const SparseChart back = readChart(path);
  REQUIRE(back.walls.size() == 1);
  CHECK(back.walls[0].type == WallType::Quay);
  CHECK(back.walls[0].drySideHeightM == 4.25);
}

// Legacy untyped WALL blocks mean COALNE in the ENC corpus, so they assemble at the zero datum.
LL_TEST(wall_depth_legacy_wall_is_coastline_zero)
{
  const std::string path = lltest::scratchPath("legacy_wall.chart");
  {
    std::ofstream out(path);
    out << "# leadline sparse chart v1\nMETA 1.0 0.0 0.0\nSOUNDING 3\n0 0 10\n200 0 12\n0 200 14\n"
           "WALL 2\n100 0\n100 200\n";
  }
  const SparseChart chart = readChart(path);
  REQUIRE(chart.walls.size() == 1);
  CHECK(chart.walls[0].type == WallType::Coastline);
  const CdtInput input = cdtInputFromChart(chart);
  for (std::size_t i = 0; i < input.wallNode.size(); ++i)
  {
    if (input.wallNode[i])
    {
      CHECK(input.depth[i] == 0.0);
    }
  }
}

// Type is authoritative for COALNE: even a malformed nonzero height cannot move coastline nodes off
// the zero datum. QUAY alone carries a top height.
LL_TEST(wall_depth_coastline_type_forces_zero)
{
  const SparseChart chart = wallChart(verticalWall(WallType::Coastline, 5.0));
  const CdtInput input = cdtInputFromChart(chart);
  for (std::size_t i = 0; i < input.wallNode.size(); ++i)
  {
    if (input.wallNode[i])
    {
      CHECK(input.depth[i] == 0.0);
    }
  }
}

// Input assembly is the single resolution point. Positive-up S-57 HEIGHT/VERLEN becomes a negative
// positive-down depth before any triangulation, solver, viewer, or exporter can see the node.
LL_TEST(wall_depth_quay_height_resolved_in_input_assembly)
{
  const SparseChart chart = wallChart(verticalWall(WallType::Quay, 3.0));
  const CdtInput input = cdtInputFromChart(chart);
  int wallNodes = 0;
  for (std::size_t i = 0; i < input.wallNode.size(); ++i)
  {
    if (!input.wallNode[i])
    {
      continue;
    }
    ++wallNodes;
    CHECK(input.depth[i] == -3.0);
  }
  CHECK(wallNodes == 2);
}

// Exact chart coincidences do not re-open the contract: a wall vertex is still the typed dry side even
// when a sounding or contour initially created the same integer-grid coordinate.
LL_TEST(wall_depth_wall_wins_exact_coordinate_coincidence)
{
  SparseChart chart = wallChart(verticalWall(WallType::Quay, 3.0));
  chart.soundings.push_back(Sounding{Point{250, 50}, 12.0});
  const CdtInput input = cdtInputFromChart(chart);
  for (std::size_t i = 0; i < input.nodes.size(); ++i)
  {
    if (input.nodes[i] == Point{250, 50})
    {
      CHECK(input.wallNode[i]);
      CHECK(input.depth[i] == -3.0);
    }
  }
}

// Every registry surface entry consumes the already-resolved contract. No surface path may repair or
// reinterpret wall nodes after assembly.
LL_TEST(wall_depth_all_surface_paths_preserve_typed_depth)
{
  const SparseChart chart = wallChart(verticalWall(WallType::Quay, 3.0));
  SurfaceParams params;
  params.tension.minSpacingM = 80.0;
  params.tension.maxSpacingM = 160.0;
  params.tension.maxFreeNodes = 100;
  params.tension.odtIters = 0;
  params.tension.harmonicWarmIters = 10;
  params.tension.pcgIters = 20;
  const std::array<leadline::surface::SurfaceMethod, 4> methods{
      leadline::surface::SurfaceMethod::Naive, leadline::surface::SurfaceMethod::Canonical,
      leadline::surface::SurfaceMethod::Strip, leadline::surface::SurfaceMethod::Tension};
  for (const leadline::surface::SurfaceMethod method : methods)
  {
    const SurfaceBuild surface = buildSurface(chart, method, params);
    requireWallDepth(originalWallDepths(surface), -3.0);
  }
}

// The viewer worker consumes the same prepared input rather than patching wall depths later. Its
// exported scene is the end-to-end evidence: with positive chart depths elsewhere, -3 can only be
// the typed quay top converted by input assembly.
LL_TEST(wall_depth_viewer_worker_export_carries_typed_quay_depth)
{
  const SparseChart chart = wallChart(verticalWall(WallType::Quay, 3.0));
  const std::string chartPath = lltest::scratchPath("wall_worker.chart");
  writeChart(chart, chartPath);

  leadline::service::ServiceWorker worker;
  const std::string prepared = worker.handleLine("{\"protocol\":1,\"id\":\"prep\",\"op\":\"prepare\",\"chart\":\"" +
                                                 chartPath + "\",\"method\":\"tension\"}");
  REQUIRE(prepared.find("\"ok\":true") != std::string::npos);
  const std::string solved =
      worker.handleLine("{\"protocol\":1,\"id\":\"solve\",\"op\":\"solve\",\"session\":\"p1\",\"tension\":{"
                        "\"odtIters\":0,\"harmonicWarmIters\":10,\"pcgIters\":20}}");
  REQUIRE(solved.find("\"ok\":true") != std::string::npos);
  const std::string exported =
      worker.handleLine("{\"protocol\":1,\"id\":\"export\",\"op\":\"export\",\"solve\":\"r1\"}");
  REQUIRE(exported.find("\"ok\":true") != std::string::npos);
  CHECK(exported.find("-3") != std::string::npos);
}
