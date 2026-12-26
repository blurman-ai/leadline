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
    {"closed_equal_level_10m.chart", 500, 500, 10.0, 5},
    {"horseshoe_bank_open_deeper.chart", 500, 500, 7.0, 9},
    {"horseshoe_spur_open_shallower.chart", 500, 500, 7.0, 9},
    {"horseshoe_bank_open_edge.chart", 500, 500, 7.0, 8},
    {"horseshoe_pit_open_shallower.chart", 500, 500, 13.0, 9},
    {"horseshoe_channel_head_open_deeper.chart", 500, 500, 13.0, 9},
    {"horseshoe_pit_open_edge.chart", 500, 500, 13.0, 8},
    {"channel_u_continuous.chart", 500, 450, 14.0, 6},
    {"channel_floor_deepest_no_ring.chart", 800, 500, 14.6, 3},
    {"ordinary_even_slope.chart", 750, 750, 12.5, 9},
    {"ordinary_slope_foot.chart", 750, 550, 16.0, 9},
    {"ordinary_flat_floor.chart", 500, 500, 10.0, 5},
    {"ordinary_channel_middle.chart", 800, 500, 14.0, 3},
    {"ordinary_winding_isobath.chart", 1000, 250, 7.5, 6},
};

enum class Transform : std::uint8_t
{
  Identity = 0,
  Rotate90 = 1,
  MirrorX = 2,
};

Point applyTransform(Point p, Transform tf)
{
  if (tf == Transform::Rotate90)
  {
    return Point{-p.y, p.x};
  }
  if (tf == Transform::MirrorX)
  {
    return Point{-p.x, p.y};
  }
  return p;
}

SparseChart transformChart(const SparseChart &src, Transform tf)
{
  if (tf == Transform::Identity)
  {
    return src;
  }
  SparseChart out = src;
  for (Contour &c : out.contours)
  {
    for (Segment &seg : c.segments)
    {
      seg.a = applyTransform(seg.a, tf);
      seg.b = applyTransform(seg.b, tf);
    }
  }
  for (Sounding &s : out.soundings)
  {
    s.pos = applyTransform(s.pos, tf);
  }
  return out;
}

bool hasSounding(const SparseChart &chart, const LandformSceneSpec &spec, Transform tf)
{
  const Point target = applyTransform(Point{spec.x, spec.y}, tf);
  for (const Sounding &s : chart.soundings)
  {
    if (s.pos.x == target.x && s.pos.y == target.y && std::abs(s.depth - spec.depth) < 1e-9)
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

void checkSceneOrientation(const SparseChart &baseChart, const LandformSceneSpec &spec, Transform tf)
{
  const SparseChart chart = transformChart(baseChart, tf);
  CHECK(!chart.contours.empty());
  CHECK(chart.soundings.size() == spec.soundingCount);
  CHECK(hasSounding(chart, spec, tf));

  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  const TinField tin = buildTinField(ct, in.depth);
  CHECK(meshValid(tin));
  CHECK(sceneSoundingsPreserved(tin, chart));
}

} // namespace

LL_TEST(landform_scenes_parse_and_triangulate)
{
  const std::string base = LEADLINE_FIXTURES_DIR "/synthetic/landform/";
  constexpr Transform kTransforms[] = {Transform::Identity, Transform::Rotate90, Transform::MirrorX};
  for (const LandformSceneSpec &spec : kScenes)
  {
    const SparseChart chart = readChart(base + spec.file);
    for (Transform tf : kTransforms)
    {
      checkSceneOrientation(chart, spec, tf);
    }
  }
}
