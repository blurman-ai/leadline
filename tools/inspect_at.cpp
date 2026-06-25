// Measure the harness diagnostics at a viewer-selected world coordinate. The author shift-clicks the
// suspicious spot in /view (writes world x,y to feedback.json / shown in the prompt), then runs:
//   ./inspect_at --at-world <x> <y>
// and reads the numbers to see what is wrong there.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "geomorph/feature_label.h"
#include "geomorph/slope.h"
#include "interpolate/sample.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"
#include "validate/geometry_check.h"
#include "validate/geometry_profile.h"
#include "validate/label_components.h"

using namespace leadline;

namespace
{

Point faceCentroid(const TinField &tin, int f)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const auto &v = tin.ct.mesh.vertices;
  return Point{(v[t.a].x + v[t.b].x + v[t.c].x) / 3, (v[t.a].y + v[t.b].y + v[t.c].y) / 3};
}

std::vector<BathyFeature> classifyAll(const Stage4Mesh &mesh)
{
  std::vector<BathyFeature> labels;
  const FeatureLabelView view{mesh.tin, mesh.dcel, mesh.af};
  for (int f = 0; f < static_cast<int>(mesh.tin.ct.mesh.triangles.size()); ++f)
  {
    labels.push_back(classifyFace(view, f, faceCentroid(mesh.tin, f)));
  }
  return labels;
}

// Sample a z cross-section across the local gradient at `center` (face `startFace`).
std::vector<double> sampleAcross(const Stage4Mesh &mesh, Point center, int startFace, double span, bool &dirKnown)
{
  const FaceSlope fs = faceSlope(mesh.tin, startFace);
  double dx = fs.dzdx;
  double dy = fs.dzdy;
  const double mag = std::hypot(dx, dy);
  dirKnown = mag > 1e-12;
  if (dirKnown)
  {
    dx /= mag;
    dy /= mag;
  }
  else
  {
    dx = 1.0;
    dy = 0.0;
  }
  std::vector<double> z;
  for (int i = -2; i <= 2; ++i)
  {
    const double off = static_cast<double>(i) * (span / 2.0);
    const Point q{center.x + static_cast<std::int64_t>(dx * off), center.y + static_cast<std::int64_t>(dy * off)};
    const std::optional<double> zz = sampleDepth(mesh.tin, mesh.dcel, q, startFace);
    if (zz)
    {
      z.push_back(-*zz); // elevation (-depth): deeper = lower, so a channel reads as trough/local_minimum
    }
  }
  return z;
}

} // namespace

int main(int argc, char **argv)
{
  double wx = 0.0;
  double wy = 0.0;
  bool have = false;
  for (int i = 1; i < argc; ++i)
  {
    if (std::string(argv[i]) == "--at-world" && i + 2 < argc)
    {
      wx = std::atof(argv[i + 1]);
      wy = std::atof(argv[i + 2]);
      have = true;
    }
  }
  if (!have)
  {
    std::fprintf(stderr, "usage: inspect_at --at-world <x> <y>\n");
    return 2;
  }

  const SeabedParams params;
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const Stage4Mesh mesh = buildStage4Mesh(sampleSeabed(params, spec));

  const Point grid = mesh.quant.toGrid(wx, wy);
  const int face = locateFace(mesh.dcel, grid, 0);
  std::printf("=== measurement at world (%.1f, %.1f) -> grid (%lld, %lld) ===\n", wx, wy,
              static_cast<long long>(grid.x), static_cast<long long>(grid.y));
  if (face < 0)
  {
    std::printf("point is outside the mesh — no face located\n");
    return 0;
  }

  const std::vector<BathyFeature> labels = classifyAll(mesh);
  const BathyFeature label = labels[static_cast<std::size_t>(face)];
  const std::optional<double> z = sampleDepth(mesh.tin, mesh.dcel, grid, face);
  const LabelComponent comp = componentAt(mesh.tin, mesh.dcel, labels, face);

  bool dirKnown = false;
  const double span = 80000.0; // fixed ~80 m local window (feature sigmas are 38-70 m)
  const std::vector<double> prof = sampleAcross(mesh, grid, face, span, dirKnown);
  const ProfileDescriptor d = classifyProfile(detrendProfile(prof));

  const auto smoke = geometrySmokeCheck(mesh.tin, mesh.dcel);

  std::printf("face %d   z = %.3f   label = %s\n", face, z ? *z : 0.0, featureName(label));
  std::printf("component: faces=%d label=%s touchesFrame=%s touchesWall=%s oneFaceWide=%s elong=%.2f\n", comp.faces,
              featureName(comp.label), comp.touchesDomainFrame ? "yes" : "no", comp.touchesWall ? "yes" : "no",
              comp.oneFaceWide ? "yes" : "no", comp.elongation);
  std::printf("component bbox(world): [%.1f,%.1f] [%.1f,%.1f]\n",
              mesh.quant.toWorldX(static_cast<std::int64_t>(comp.bboxMinX)),
              mesh.quant.toWorldX(static_cast<std::int64_t>(comp.bboxMaxX)),
              mesh.quant.toWorldY(static_cast<std::int64_t>(comp.bboxMinY)),
              mesh.quant.toWorldY(static_cast<std::int64_t>(comp.bboxMaxY)));
  std::printf("cross-section elev across (dir=%s): elev=[", dirKnown ? "gradient" : "unknown");
  for (std::size_t i = 0; i < prof.size(); ++i)
  {
    std::printf("%s%.2f", i ? "," : "", prof[i]);
  }
  std::printf("]  shape=%s center=%s spike=%d (detrended)\n", profileShapeName(d.shape), centerRoleName(d.centerRole),
              d.spike ? 1 : 0);
  std::printf("smoke (whole mesh): %zu violations\n", smoke.size());
  return 0;
}
