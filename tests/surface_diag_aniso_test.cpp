#include <cmath>
#include <cstdint>

#include "cdt_input.h"
#include "chart.h"
#include "geomorph/slope.h"
#include "geomorph/wall_zdouble.h"
#include "point.h"
#include "quantizer.h"
#include "stage4.h"
#include "test_harness.h"
#include "validate/surface_diag.h"

using leadline::buildMeshFromCdtInput;
using leadline::buildWallField;
using leadline::CdtInput;
using leadline::edgeDihedral;
using leadline::faceSlope;
using leadline::HalfEdge;
using leadline::Point;
using leadline::Quantizer;
using leadline::SparseChart;
using leadline::Stage4Mesh;
using leadline::WallField;

namespace
{

constexpr double kDeg = 57.29577951308232;

// Angle (deg) between the surface normals (-gx,-gy,1) of two WORLD gradients — the same geometry
// dihedralDeg uses internally. Replicated here so the test is an independent oracle.
double dihedralOf(double gx1, double gy1, double gx2, double gy2)
{
  const double dot = gx1 * gx2 + gy1 * gy2 + 1.0;
  const double na = std::sqrt(gx1 * gx1 + gy1 * gy1 + 1.0);
  const double nb = std::sqrt(gx2 * gx2 + gy2 * gy2 + 1.0);
  return std::acos(std::max(-1.0, std::min(1.0, dot / (na * nb)))) * kDeg;
}

// Four world soundings forming a convex quad, depths NOT symmetric in x vs y so the surface slopes
// differently along each axis — the only configuration in which an axis confusion is observable.
Stage4Mesh buildQuad(const Quantizer &quant)
{
  const double wx[4] = {0.0, 200.0, 200.0, 0.0};
  const double wy[4] = {0.0, 0.0, 100.0, 100.0};
  const double wz[4] = {10.0, 12.0, 30.0, 11.0};
  CdtInput in;
  for (int i = 0; i < 4; ++i)
  {
    in.nodes.push_back(quant.toGrid(wx[i], wy[i]));
    in.depth.push_back(wz[i]);
    in.wallNode.push_back(false);
  }
  SparseChart chart;
  chart.scaleX = quant.scaleX();
  chart.scaleY = quant.scaleY();
  return buildMeshFromCdtInput(in, quant, chart);
}

// Naive world dihedral of the single interior edge (the quad's diagonal), via the public API.
double interiorNaiveDihedral(const Stage4Mesh &mesh, const WallField &wf)
{
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  for (int h = 0; h < static_cast<int>(he.size()); ++h)
  {
    if (he[static_cast<std::size_t>(h)].twin < 0)
    {
      continue;
    }
    const auto dih = edgeDihedral(mesh, wf, h, 5.0);
    if (dih)
    {
      return dih->second; // naive (per-face world gradients) component
    }
  }
  return -1.0;
}

} // namespace

// GATE (135): the naive world dihedral is a physical quantity — dz per world metre — so it must be
// computed with the y-slope scaled by scaleY, not scaleX. This pins that against an independent
// per-axis reference; swapping the axes in surface_diag.cpp's gridGradToWorld makes it FAIL.
LL_TEST(surface_diag_naive_dihedral_is_per_axis)
{
  const Quantizer aniso(200.0, 100.0, 0.0, 0.0); // scaleX = 2 * scaleY
  const Stage4Mesh mesh = buildQuad(aniso);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  REQUIRE(mesh.tin.ct.mesh.triangles.size() == 2);

  const double got = interiorNaiveDihedral(mesh, wf);
  REQUIRE(got >= 0.0);

  // Independent reference: world gradient of each face, y-slope through scaleY (correct per-axis).
  const auto s0 = faceSlope(mesh.tin, 0);
  const auto s1 = faceSlope(mesh.tin, 1);
  const double expect = dihedralOf(s0.dzdx * aniso.scaleX(), s0.dzdy * aniso.scaleY(), s1.dzdx * aniso.scaleX(),
                                   s1.dzdy * aniso.scaleY());
  CHECK(std::fabs(got - expect) < 1e-9);

  // Teeth: had the y-slope gone through scaleX (the old single-scale bug), the dihedral would differ
  // by an order that is nowhere near the tolerance above — prove the two are genuinely distinguishable.
  const double wrong = dihedralOf(s0.dzdx * aniso.scaleX(), s0.dzdy * aniso.scaleX(), s1.dzdx * aniso.scaleX(),
                                  s1.dzdy * aniso.scaleX());
  CHECK(std::fabs(got - wrong) > 1.0);
}
