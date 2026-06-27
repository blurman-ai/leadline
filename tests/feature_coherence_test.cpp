#include <utility>
#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "geomorph/feature_coherence.h"
#include "geomorph/feature_label.h"
#include "test_harness.h"
#include "tin_field.h"

using namespace leadline;

namespace
{

// Single triangle: face 0, all edges boundary (twin=-1) -> component of size 1.
TinField singleTriangleTin()
{
  ConstrainedTriangulation ct;
  ct.mesh.vertices = {Point{0, 0}, Point{100, 0}, Point{50, 100}};
  ct.mesh.triangles.push_back(Triangle{0, 1, 2});
  TinField tin;
  tin.ct = std::move(ct);
  tin.depth.resize(3, 10.0);
  return tin;
}

Dcel singleTriangleDcel()
{
  Dcel d;
  d.vertices = {Point{0, 0}, Point{100, 0}, Point{50, 100}};
  d.halfEdges.push_back(HalfEdge{0, -1, 1, 0, false, false});
  d.halfEdges.push_back(HalfEdge{1, -1, 2, 0, false, false});
  d.halfEdges.push_back(HalfEdge{2, -1, 0, 0, false, false});
  return d;
}

struct TwoTriangleMesh
{
  TinField tin;
  Dcel dcel;
};

// Two adjacent faces, shared edge 1-2 (he[1]<->he[4] twins) -> connected component of size 2.
TwoTriangleMesh twoTriangleMeshShared()
{
  ConstrainedTriangulation ct;
  ct.mesh.vertices = {Point{0, 0}, Point{100, 0}, Point{50, 100}, Point{150, 0}};
  ct.mesh.triangles.push_back(Triangle{0, 1, 2});
  ct.mesh.triangles.push_back(Triangle{1, 3, 2});
  TinField tin;
  tin.ct = std::move(ct);
  tin.depth.resize(4, 10.0);

  Dcel d;
  d.vertices = {Point{0, 0}, Point{100, 0}, Point{50, 100}, Point{150, 0}};
  d.halfEdges.push_back(HalfEdge{0, -1, 1, 0, false, false});
  d.halfEdges.push_back(HalfEdge{1, 4, 2, 0, false, false});
  d.halfEdges.push_back(HalfEdge{2, -1, 0, 0, false, false});
  d.halfEdges.push_back(HalfEdge{1, -1, 4, 1, false, false});
  d.halfEdges.push_back(HalfEdge{3, 1, 5, 1, false, false});
  d.halfEdges.push_back(HalfEdge{2, -1, 3, 1, false, false});
  return TwoTriangleMesh{std::move(tin), std::move(d)};
}

} // namespace

// Single Channel face (component of size 1 < minFaces) -> demoted to Slope.
LL_TEST(coherence_isolated_channel_demoted)
{
  const TinField tin = singleTriangleTin();
  const Dcel dcel = singleTriangleDcel();
  const std::vector<BathyFeature> in{BathyFeature::Channel};
  const std::vector<BathyFeature> out = coherentFeatureLabels(tin, dcel, in);
  CHECK(out.size() == 1);
  CHECK(out[0] == BathyFeature::Slope);
  CHECK(in[0] == BathyFeature::Channel); // input not mutated
}

// Size gate both ways: connected pair of Channel (size 2) survives at minFaces=2, demoted at minFaces=3.
LL_TEST(coherence_size_gate_both_ways)
{
  const TwoTriangleMesh m = twoTriangleMeshShared();
  const std::vector<BathyFeature> in{BathyFeature::Channel, BathyFeature::Channel};

  const std::vector<BathyFeature> keep = coherentFeatureLabels(m.tin, m.dcel, in, CoherenceParams{2, 1.0});
  CHECK(keep[0] == BathyFeature::Channel && keep[1] == BathyFeature::Channel); // 2>=2, elongated pair -> kept

  const std::vector<BathyFeature> drop = coherentFeatureLabels(m.tin, m.dcel, in, CoherenceParams{3, 1.0});
  CHECK(drop[0] == BathyFeature::Slope && drop[1] == BathyFeature::Slope); // 2<3 -> demote
}

// Point/areal features (Pit/Bank/Slope/Flat) filter does NOT touch — it only handles linear Channel/Ridge.
LL_TEST(coherence_leaves_nonlinear_labels)
{
  const TinField tin = singleTriangleTin();
  const Dcel dcel = singleTriangleDcel();
  for (const BathyFeature lab : {BathyFeature::Pit, BathyFeature::Bank, BathyFeature::Slope, BathyFeature::Flat})
  {
    const std::vector<BathyFeature> out = coherentFeatureLabels(tin, dcel, std::vector<BathyFeature>{lab});
    CHECK(out[0] == lab);
  }
}
