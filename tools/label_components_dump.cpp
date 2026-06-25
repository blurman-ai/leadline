// Diagnostic dump of label components over analytic seabed. Per-component table + summary.
// Usage: ./label_components_dump > components.txt
#include <cstdio>
#include <map>
#include <vector>

#include "geomorph/feature_label.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"
#include "validate/geometry_check.h"
#include "validate/geometry_inspection_case.h"
#include "validate/geometry_snapshot.h"
#include "validate/label_components.h"

using namespace leadline;

namespace
{

Point faceCentroid(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  return Point{
      (v[static_cast<std::size_t>(t.a)].x + v[static_cast<std::size_t>(t.b)].x + v[static_cast<std::size_t>(t.c)].x) /
          3,
      (v[static_cast<std::size_t>(t.a)].y + v[static_cast<std::size_t>(t.b)].y + v[static_cast<std::size_t>(t.c)].y) /
          3};
}

} // namespace

int main()
{
  const SeabedParams params;
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(params, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);

  // Smoke check geometry.
  const auto violations = geometrySmokeCheck(mesh.tin, mesh.dcel);
  std::printf("smoke: %zu violations\n", violations.size());
  if (!violations.empty())
  {
    writeViolations(stdout, violations);
  }

  // Self-diff gate: snapshot the analytic mesh and diff against an identical copy -> must be empty.
  const MeshSnapshot snap = captureSnapshot(mesh.tin);
  const MeshDiff selfDiff = diffSnapshots(snap, snap);
  const bool selfClean = selfDiff.movedSourceVertices.empty() && selfDiff.createdVertices.empty() &&
                         selfDiff.maxZDelta == 0.0 && !selfDiff.outsideLocality;
  std::printf("selfdiff: %s\n", selfClean ? "clean" : "DIRTY");
  std::printf("\n");

  // Classify each face.
  std::vector<BathyFeature> labels;
  for (int f = 0; f < static_cast<int>(mesh.tin.ct.mesh.triangles.size()); ++f)
  {
    const Point q = faceCentroid(mesh.tin, f);
    const FeatureLabelView view{mesh.tin, mesh.dcel, mesh.af};
    labels.push_back(classifyFace(view, f, q));
  }

  // Compute connected components.
  const std::vector<LabelComponent> components = computeLabelComponents(mesh.tin, mesh.dcel, labels);

  // Print header.
  std::printf("%-4s %-10s %-6s %-7s %-6s %-7s %-8s %s\n", "id", "label", "faces", "1wide", "frame", "wall", "elong",
              "bbox(world)");
  std::printf("%-4s %-10s %-6s %-7s %-6s %-7s %-8s %s\n", "--", "----------", "------", "-------", "------", "-------",
              "--------", "-------------------------------------");

  // Print components.
  for (const auto &comp : components)
  {
    const double minX = mesh.quant.toWorldX(static_cast<int>(comp.bboxMinX));
    const double minY = mesh.quant.toWorldY(static_cast<int>(comp.bboxMinY));
    const double maxX = mesh.quant.toWorldX(static_cast<int>(comp.bboxMaxX));
    const double maxY = mesh.quant.toWorldY(static_cast<int>(comp.bboxMaxY));

    std::printf("%4d %-10s %6d %7s %6s %7s %8.2f [%.1f,%.1f] [%.1f,%.1f]\n", comp.id, featureName(comp.label),
                comp.faces, comp.oneFaceWide ? "yes" : "no", comp.touchesDomainFrame ? "yes" : "no",
                comp.touchesWall ? "yes" : "no", comp.elongation, minX, maxX, minY, maxY);
  }

  // Summary.
  std::printf("\n");
  std::printf("=== SUMMARY ===\n");
  std::printf("Total components: %zu\n", components.size());

  std::map<BathyFeature, int> countPerLabel;
  int singleFace = 0;
  int touchesDomainFrame = 0;
  int touchesWall = 0;
  std::vector<const LabelComponent *> frameArtifacts;

  for (const auto &comp : components)
  {
    countPerLabel[comp.label]++;
    if (comp.oneFaceWide)
    {
      singleFace++;
    }
    if (comp.touchesDomainFrame)
    {
      touchesDomainFrame++;
    }
    if (comp.touchesWall)
    {
      touchesWall++;
    }
    if (comp.oneFaceWide && comp.touchesDomainFrame)
    {
      frameArtifacts.push_back(&comp);
    }
  }

  std::printf("Single-face components: %d\n", singleFace);
  std::printf("Components touching domain frame: %d\n", touchesDomainFrame);
  std::printf("Components touching wall: %d\n", touchesWall);
  std::printf("\nCount per label:\n");

  for (const auto &[label, count] : countPerLabel)
  {
    std::printf("  %-10s: %d\n", featureName(label), count);
  }

  if (!frameArtifacts.empty())
  {
    std::printf("\n*** SUSPICIOUS: single-face AND touching frame (frame-artifacts) ***\n");
    for (const auto *comp : frameArtifacts)
    {
      const double minX = mesh.quant.toWorldX(static_cast<int>(comp->bboxMinX));
      const double minY = mesh.quant.toWorldY(static_cast<int>(comp->bboxMinY));
      const double maxX = mesh.quant.toWorldX(static_cast<int>(comp->bboxMaxX));
      const double maxY = mesh.quant.toWorldY(static_cast<int>(comp->bboxMaxY));

      std::printf("  id=%d label=%s bbox=[%.1f,%.1f] [%.1f,%.1f]\n", comp->id, featureName(comp->label), minX, maxX,
                  minY, maxY);
    }
  }

  // Stage-5 gate: select the top suspicious inspection cases from the components.
  const auto cases = selectInspectionCases(components, 10);
  std::printf("\n=== top inspection cases (suspicion-ranked) ===\n");
  for (const auto &ic : cases)
  {
    std::printf("%s comp=%d %s faces=%d suspicion=%d reasons:", ic.id.c_str(), ic.componentId, featureName(ic.label),
                ic.faces, ic.suspicion);
    for (SelectionReason r : ic.reasons)
    {
      std::printf(" %s", selectionReasonName(r));
    }
    std::printf("\n");
  }

  return 0;
}
