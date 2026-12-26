#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "chart_reader.h"
#include "test_harness.h"
#include "tin_build.h"

using namespace leadline;

namespace
{

struct LandformSceneSpec
{
  const char *file;
  std::int64_t x;
  std::int64_t y;
  double depth;
  std::size_t soundingCount;
};

constexpr LandformSceneSpec kScenes[] = {
    {"closed_bank_7m.chart", 500, 500, 7.0, 5},
    {"closed_pit_13m.chart", 500, 500, 13.0, 5},
    {"horseshoe_bank_open_deeper.chart", 500, 500, 7.0, 9},
    {"horseshoe_spur_open_shallower.chart", 500, 500, 7.0, 9},
    {"horseshoe_bank_open_edge.chart", 500, 500, 7.0, 8},
    {"horseshoe_pit_open_shallower.chart", 500, 500, 13.0, 9},
    {"horseshoe_channel_head_open_deeper.chart", 500, 500, 13.0, 9},
    {"horseshoe_pit_open_edge.chart", 500, 500, 13.0, 8},
    {"ordinary_even_slope.chart", 750, 750, 12.5, 9},
    {"ordinary_slope_foot.chart", 750, 550, 16.0, 9},
    {"ordinary_flat_floor.chart", 500, 500, 10.0, 5},
    {"ordinary_channel_middle.chart", 800, 500, 14.0, 3},
    {"ordinary_winding_isobath.chart", 1000, 250, 7.5, 6},
};

bool hasSounding(const SparseChart &chart, const LandformSceneSpec &spec)
{
  for (const Sounding &s : chart.soundings)
  {
    if (s.pos.x == spec.x && s.pos.y == spec.y && std::abs(s.depth - spec.depth) < 1e-9)
    {
      return true;
    }
  }
  return false;
}

bool meshValid(const TinField &tin)
{
  const std::size_t nVerts = tin.ct.mesh.vertices.size();
  if (tin.ct.mesh.triangles.empty() || tin.depth.size() != nVerts)
  {
    return false;
  }
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    if (t.a < 0 || t.b < 0 || t.c < 0)
    {
      return false;
    }
    if (static_cast<std::size_t>(t.a) >= nVerts || static_cast<std::size_t>(t.b) >= nVerts ||
        static_cast<std::size_t>(t.c) >= nVerts)
    {
      return false;
    }
  }
  return true;
}

bool sceneSoundingsPreserved(const TinField &tin, const SparseChart &chart)
{
  for (const Sounding &s : chart.soundings)
  {
    bool found = false;
    for (std::size_t i = 0; i < tin.ct.mesh.vertices.size(); ++i)
    {
      const Point &v = tin.ct.mesh.vertices[i];
      if (v.x == s.pos.x && v.y == s.pos.y && std::abs(tin.depth[i] - s.depth) < 1e-9)
      {
        found = true;
        break;
      }
    }
    if (!found)
    {
      return false;
    }
  }
  return true;
}

} // namespace

LL_TEST(landform_scenes_parse_and_triangulate)
{
  const std::string base = LEADLINE_FIXTURES_DIR "/synthetic/landform/";
  for (const LandformSceneSpec &spec : kScenes)
  {
    const SparseChart chart = readChart(base + spec.file);
    CHECK(!chart.contours.empty());
    CHECK(chart.soundings.size() == spec.soundingCount);
    CHECK(hasSounding(chart, spec));

    const CdtInput in = cdtInputFromChart(chart);
    const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
    const TinField tin = buildTinField(ct, in.depth);
    CHECK(meshValid(tin));
    CHECK(sceneSoundingsPreserved(tin, chart));
  }
}
