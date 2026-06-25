// #100 inspection package CLI. Builds the analytic-seabed mesh, runs the hard smoke pre-gate (P5),
// classifies faces, finds suspicious components, and writes the inspection package to disk.
// Usage: ./geometry_inspection_export --run-id <id> --hypothesis current_089 --max-cases 30
#include "validate/geometry_inspection_export.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "geomorph/feature_label.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"
#include "validate/geometry_check.h"
#include "validate/geometry_inspection_case.h"
#include "validate/geometry_profile.h"
#include "validate/label_components.h"

using namespace leadline;

namespace
{

std::string argValue(int argc, char **argv, const std::string &key, const std::string &def)
{
  for (int i = 1; i + 1 < argc; ++i)
  {
    if (key == argv[i])
    {
      return argv[i + 1];
    }
  }
  return def;
}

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

} // namespace

int main(int argc, char **argv)
{
  const std::string runId = argValue(argc, argv, "--run-id", "run");
  const std::string hyp = argValue(argc, argv, "--hypothesis", "current_089");
  const int maxCases = std::atoi(argValue(argc, argv, "--max-cases", "30").c_str());

  const SeabedParams params;
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(params, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);

  // Hard pre-gate (P5): a valid mesh must pass smoke before any package is generated.
  const auto violations = geometrySmokeCheck(mesh.tin, mesh.dcel);
  if (!violations.empty())
  {
    std::fprintf(stderr, "smoke pre-gate FAILED: %zu violations — package not generated\n", violations.size());
    writeViolations(stderr, violations);
    return 1;
  }

  // Hard pre-gate (P2): the cross-section descriptors must classify CALIB scenes as their known
  // truth, else the summariser is lying and the package must not be trusted.
  if (!descriptorCalibrationPasses())
  {
    std::fprintf(stderr, "descriptor calibration FAILED (P2) — package not generated\n");
    return 1;
  }

  const std::vector<BathyFeature> labels = classifyAll(mesh);
  const std::vector<LabelComponent> components = computeLabelComponents(mesh.tin, mesh.dcel, labels);
  const std::vector<InspectionCase> cases = selectInspectionCases(components, maxCases);

  InspectionExportConfig cfg;
  cfg.runId = runId;
  cfg.hypothesis = hyp;
  cfg.outDir = "build/audit/" + runId + "/inspection";
  const int written = writeInspectionPackage(cfg, cases, components);

  std::printf("smoke pre-gate: clean\n");
  std::printf("descriptor calibration: passed\n");
  std::printf("inspection package: %d cases -> %s\n", written, cfg.outDir.c_str());
  std::printf("index: %s/inspection_cases.jsonl\n", cfg.outDir.c_str());
  return 0;
}
