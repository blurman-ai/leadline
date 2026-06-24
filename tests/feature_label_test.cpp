#include <cmath>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/feature_label.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/sample.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

struct Mesh
{
  TinField tin;
  Dcel dcel;
  AnisoField af;
  Quantizer quant;
};

Mesh analyticMesh()
{
  const SeabedParams p;
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(p, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 6;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(p, quant));
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel d = buildDcel(tin.ct);
  AnisoField af = buildAnisoField(tin, d, AnisoParams{});
  return Mesh{std::move(tin), std::move(d), std::move(af), quant};
}

BathyFeature classAt(const Mesh &m, double wx, double wy)
{
  const Point q = m.quant.toGrid(wx, wy);
  const int f = locateFace(m.dcel, q, 0);
  return f < 0 ? BathyFeature::Unknown : classifyFace(FeatureLabelView{m.tin, m.dcel, m.af}, f, q);
}

} // namespace

LL_TEST(feature_label_classifies_corridor_shapes)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();
  const double cx400 = p.channelX0 + p.channelAmp * std::sin(p.channelWave * 400.0);
  CHECK(classAt(m, cx400, 400.0) == BathyFeature::Channel);
  CHECK(classAt(m, p.bankX, p.bankY) == BathyFeature::Bank);
  CHECK(classAt(m, 850.0, 650.0) == BathyFeature::Slope);
}

LL_TEST(feature_label_does_not_turn_wall_faces_into_horizontal_wall)
{
  const Mesh m = analyticMesh();
  int wallFace = -1;
  for (int h = 0; h < static_cast<int>(m.dcel.halfEdges.size()); ++h)
  {
    if (m.dcel.halfEdges[static_cast<std::size_t>(h)].wall)
    {
      wallFace = m.dcel.halfEdges[static_cast<std::size_t>(h)].face;
      break;
    }
  }
  REQUIRE(wallFace >= 0);
  const Triangle &t = m.tin.ct.mesh.triangles[static_cast<std::size_t>(wallFace)];
  const std::vector<Point> &v = m.tin.ct.mesh.vertices;
  const Point q{
      (v[static_cast<std::size_t>(t.a)].x + v[static_cast<std::size_t>(t.b)].x + v[static_cast<std::size_t>(t.c)].x) /
          3,
      (v[static_cast<std::size_t>(t.a)].y + v[static_cast<std::size_t>(t.b)].y + v[static_cast<std::size_t>(t.c)].y) /
          3};
  CHECK(classifyFace(FeatureLabelView{m.tin, m.dcel, m.af}, wallFace, q) != BathyFeature::Wall);
}
#include <cmath>
