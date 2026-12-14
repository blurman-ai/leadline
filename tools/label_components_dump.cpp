// Diagnostic dump of label components over analytic seabed OR a real chart. Per-component table + summary.
// Usage: ./label_components_dump [--chart <file>] > components.txt
#include <algorithm>
#include <cstdio>
#include <map>
#include <queue>
#include <string>
#include <utility>
#include <vector>

#include "chart_reader.h"
#include "dcel_ops.h"
#include "geomorph/feature_coherence.h"
#include "geomorph/feature_label.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "tin_face.h"
#include "validate/geometry_check.h"
#include "validate/geometry_inspection_case.h"
#include "validate/geometry_snapshot.h"
#include "validate/label_components.h"

using namespace leadline;

namespace
{

// --chart <file>: real ENC chart mesh (same loader path as inspect_at's buildMesh); default = synthetic
// analytic seabed.
struct Args
{
  std::string chart;
};

Args parseArgs(int argc, char **argv)
{
  Args a;
  for (int i = 1; i < argc; ++i)
  {
    if (std::string(argv[i]) == "--chart" && i + 1 < argc)
    {
      a.chart = argv[++i];
    }
  }
  return a;
}

Stage4Mesh buildMesh(const Args &args)
{
  if (!args.chart.empty())
  {
    return buildMeshFromChart(readChart(args.chart));
  }
  const SeabedParams params;
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  return buildStage4Mesh(sampleSeabed(params, spec));
}

// Faces where the raw per-face label differs from the coherence-filtered (production) label — quantifies
// the stale-viewer divergence between callers that skip coherentFeatureLabels and ones that don't (#111).
int countRawVsCoherent(const std::vector<BathyFeature> &raw, const std::vector<BathyFeature> &coherent)
{
  int n = 0;
  for (std::size_t i = 0; i < raw.size(); ++i)
  {
    n += (raw[i] != coherent[i]);
  }
  return n;
}

// Faces whose label X has >=2 of its (<=3) DCEL neighbors sharing one label Y != X ("sandwiched" between a
// different-label region on 2+ sides) -> per-(X,Y) counts, over the PRODUCTION (coherent) labels (#111).
std::map<std::pair<BathyFeature, BathyFeature>, int> sandwichPairs(const Dcel &dcel,
                                                                   const std::vector<BathyFeature> &lab)
{
  std::map<std::pair<BathyFeature, BathyFeature>, int> out;
  for (int f = 0; f < static_cast<int>(lab.size()); ++f)
  {
    std::map<BathyFeature, int> nb;
    for (int k = 0; k < 3; ++k)
    {
      const int g = neighborFace(dcel, 3 * f + k);
      if (g >= 0)
      {
        ++nb[lab[static_cast<std::size_t>(g)]];
      }
    }
    for (const auto &[y, cnt] : nb)
    {
      if (y != lab[static_cast<std::size_t>(f)] && cnt >= 2)
      {
        ++out[{lab[static_cast<std::size_t>(f)], y}];
      }
    }
  }
  return out;
}

void printSandwich(const std::map<std::pair<BathyFeature, BathyFeature>, int> &pairs)
{
  std::vector<std::pair<std::pair<BathyFeature, BathyFeature>, int>> v(pairs.begin(), pairs.end());
  std::sort(v.begin(), v.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
  std::printf("Sandwich faces (label X with >=2 neighbors label Y), top pairs:\n");
  for (std::size_t i = 0; i < v.size() && i < 5; ++i)
  {
    std::printf("  %-8s <- %-8s : %d\n", featureName(v[i].first.first), featureName(v[i].first.second), v[i].second);
  }
}

// {raw Channel/Ridge component count, count demoted to Slope by coherence} — checked against the ACTUAL
// coherentLabels (not a re-derived faces/elongation threshold: coherentFeatureLabels demotes a whole BFS
// run at once, so one face's before/after tells the whole component's fate). Same adjacency BFS as
// feature_coherence.cpp's bfsComponent, kept local (that one's internal to its .cpp, no header to reuse).
std::pair<int, int> channelRidgeComponentCounts(const Dcel &dcel, const std::vector<BathyFeature> &raw,
                                                const std::vector<BathyFeature> &coherent)
{
  const int n = static_cast<int>(raw.size());
  std::vector<bool> seen(static_cast<std::size_t>(n), false);
  int total = 0, demoted = 0;
  for (int f = 0; f < n; ++f)
  {
    const BathyFeature lab = raw[static_cast<std::size_t>(f)];
    const bool linear = lab == BathyFeature::Channel || lab == BathyFeature::Ridge;
    if (!linear || seen[static_cast<std::size_t>(f)])
    {
      continue;
    }
    ++total;
    demoted += (coherent[static_cast<std::size_t>(f)] != lab);
    std::queue<int> q;
    q.push(f);
    seen[static_cast<std::size_t>(f)] = true;
    while (!q.empty())
    {
      const int c = q.front();
      q.pop();
      for (int k = 0; k < 3; ++k)
      {
        const int g = neighborFace(dcel, 3 * c + k);
        if (g >= 0 && !seen[static_cast<std::size_t>(g)] && raw[static_cast<std::size_t>(g)] == lab)
        {
          seen[static_cast<std::size_t>(g)] = true;
          q.push(g);
        }
      }
    }
  }
  return {total, demoted};
}

} // namespace

int main(int argc, char **argv)
{
  const Args args = parseArgs(argc, argv);
  const Stage4Mesh mesh = buildMesh(args);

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

  // Classify each face (raw, pre-coherence — the table below is built on this, unchanged from before #111).
  std::vector<BathyFeature> rawLabels;
  for (int f = 0; f < static_cast<int>(mesh.tin.ct.mesh.triangles.size()); ++f)
  {
    const Point q = faceCentroid(mesh.tin, f);
    const FeatureLabelView view{mesh.tin, mesh.dcel, mesh.af};
    rawLabels.push_back(classifyFace(view, f, q));
  }
  // Production labels: coherentFeatureLabels demotes small/round Channel/Ridge components to Slope
  // (same pass feature_support::classifyAll and inspect_at apply) — Bank/Pit are exempt (#111).
  const std::vector<BathyFeature> coherentLabels = coherentFeatureLabels(mesh.tin, mesh.dcel, rawLabels);

  // Compute connected components (raw labels — table below).
  const std::vector<LabelComponent> components = computeLabelComponents(mesh.tin, mesh.dcel, rawLabels);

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

  // Classifier-noise diagnostics (#111): raw-vs-production divergence, adjacency "sandwiching", and
  // whether the coherence pass actually cleared out small Channel/Ridge scatter.
  const int rawVsCoherent = countRawVsCoherent(rawLabels, coherentLabels);
  std::printf("\nraw-vs-coherent label mismatches: %d (%.1f%% of faces)\n", rawVsCoherent,
              100.0 * rawVsCoherent / std::max<std::size_t>(1, rawLabels.size()));
  printSandwich(sandwichPairs(mesh.dcel, coherentLabels));

  const std::vector<LabelComponent> coherentComponents = computeLabelComponents(mesh.tin, mesh.dcel, coherentLabels);
  const auto [rawLinearComponents, demoted] = channelRidgeComponentCounts(mesh.dcel, rawLabels, coherentLabels);
  int survivorsSmall = 0;
  for (const auto &comp : coherentComponents)
  {
    const bool linear = comp.label == BathyFeature::Channel || comp.label == BathyFeature::Ridge;
    survivorsSmall += linear && comp.faces <= 2;
  }
  std::printf("Channel/Ridge raw components: %d, demoted to Slope by coherence: %d\n", rawLinearComponents, demoted);
  std::printf("Channel/Ridge coherent components with <=2 faces (should be 0): %d\n", survivorsSmall);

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
