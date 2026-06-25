// Measure the harness diagnostics at a viewer-selected world coordinate, with RADIAL cross-sections.
// The author shift-clicks the suspicious spot in /view (writes world x,y to feedback.json / shown in
// the prompt), then runs:
//   ./inspect_at --at-world <x> <y> [--rays N]
// and reads the RAW elevation profiles (>=5 directions) to judge the feature himself. The program
// serves raw numbers; the per-ray shape "hint" is non-binding (see task #103).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "geomorph/feature_label.h"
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

constexpr double kPi = 3.141592653589793;
constexpr double kSpanGrid = 80000.0; // fixed ~80 m local window (feature sigmas are 38-70 m)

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

// Sample a cross-section as elevation (= -depth) along a ray of angle `ang` through `center`,
// +/- span both ways. Centre = middle sample. Off-mesh samples are dropped.
std::vector<double> sampleRay(const Stage4Mesh &mesh, Point center, double ang, int startFace)
{
  const double dx = std::cos(ang);
  const double dy = std::sin(ang);
  std::vector<double> z;
  for (int i = -2; i <= 2; ++i)
  {
    const double off = static_cast<double>(i) * (kSpanGrid / 2.0);
    const Point q{center.x + static_cast<std::int64_t>(dx * off), center.y + static_cast<std::int64_t>(dy * off)};
    const std::optional<double> zz = sampleDepth(mesh.tin, mesh.dcel, q, startFace);
    if (zz)
    {
      z.push_back(-*zz);
    }
  }
  return z;
}

void printRadialSections(const Stage4Mesh &mesh, Point center, int face, int rays)
{
  std::printf("radial sections (%d rays, elevation = -depth; \"hint\" is a non-binding shape guess):\n", rays);
  for (int r = 0; r < rays; ++r)
  {
    const double ang = kPi * static_cast<double>(r) / static_cast<double>(rays); // 0..pi (a line is bidirectional)
    const std::vector<double> prof = sampleRay(mesh, center, ang, face);
    const ProfileDescriptor d = classifyProfile(detrendProfile(prof));
    std::printf("  %3.0f deg  elev=[", ang * 180.0 / kPi);
    for (std::size_t i = 0; i < prof.size(); ++i)
    {
      std::printf("%s%.2f", i ? "," : "", prof[i]);
    }
    std::printf("]  hint=%s/%s\n", profileShapeName(d.shape), centerRoleName(d.centerRole));
  }
}

} // namespace

int main(int argc, char **argv)
{
  double wx = 0.0;
  double wy = 0.0;
  int rays = 5;
  bool have = false;
  for (int i = 1; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--at-world" && i + 2 < argc)
    {
      wx = std::atof(argv[i + 1]);
      wy = std::atof(argv[i + 2]);
      have = true;
    }
    else if (arg == "--rays" && i + 1 < argc)
    {
      rays = std::atoi(argv[i + 1]);
    }
  }
  if (!have || rays < 1)
  {
    std::fprintf(stderr, "usage: inspect_at --at-world <x> <y> [--rays N]\n");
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
  const std::optional<double> z = sampleDepth(mesh.tin, mesh.dcel, grid, face);
  const LabelComponent comp = componentAt(mesh.tin, mesh.dcel, labels, face);
  const auto smoke = geometrySmokeCheck(mesh.tin, mesh.dcel);

  std::printf("face %d   z = %.3f   label = %s\n", face, z ? *z : 0.0,
              featureName(labels[static_cast<std::size_t>(face)]));
  std::printf("component: faces=%d label=%s touchesFrame=%s touchesWall=%s oneFaceWide=%s elong=%.2f\n", comp.faces,
              featureName(comp.label), comp.touchesDomainFrame ? "yes" : "no", comp.touchesWall ? "yes" : "no",
              comp.oneFaceWide ? "yes" : "no", comp.elongation);
  std::printf("component bbox(world): [%.1f,%.1f] [%.1f,%.1f]\n",
              mesh.quant.toWorldX(static_cast<std::int64_t>(comp.bboxMinX)),
              mesh.quant.toWorldX(static_cast<std::int64_t>(comp.bboxMaxX)),
              mesh.quant.toWorldY(static_cast<std::int64_t>(comp.bboxMinY)),
              mesh.quant.toWorldY(static_cast<std::int64_t>(comp.bboxMaxY)));
  std::printf("smoke (whole mesh): %zu violations\n", smoke.size());
  printRadialSections(mesh, grid, face, rays);
  return 0;
}
