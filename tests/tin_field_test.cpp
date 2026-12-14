#include <array>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "point.h"
#include "test_harness.h"
#include "tin_build.h"
#include "tin_face.h"

using leadline::buildTinField;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::ConstrainedTriangulation;
using leadline::delaunayConstrained;
using leadline::faceDepths;
using leadline::Point;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::TinField;
using leadline::Triangle;

namespace
{

SparseChart triChart()
{
  SparseChart c;
  c.soundings = {Sounding{Point{0, 0}, 10.0}, Sounding{Point{100, 0}, 20.0}, Sounding{Point{50, 80}, 15.0}};
  return c;
}

} // namespace

// Depth aligned with vertices; faceDepths returns three corner depths of face in order a,b,c.
LL_TEST(tin_field_aligns_and_face_depths)
{
  CdtInput in = cdtInputFromChart(triChart());
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  const TinField tin = buildTinField(ct, in.depth);

  REQUIRE(tin.depth.size() == tin.ct.mesh.vertices.size());
  REQUIRE(tin.ct.mesh.triangles.size() == 1); // three soundings -> one triangle

  const std::array<double, 3> fd = faceDepths(tin, 0);
  const Triangle &t = tin.ct.mesh.triangles[0];
  CHECK(fd[0] == in.depth[static_cast<std::size_t>(t.a)]);
  CHECK(fd[1] == in.depth[static_cast<std::size_t>(t.b)]);
  CHECK(fd[2] == in.depth[static_cast<std::size_t>(t.c)]);
  CHECK(fd[0] + fd[1] + fd[2] == 45.0); // {10,20,15} in some order
}
