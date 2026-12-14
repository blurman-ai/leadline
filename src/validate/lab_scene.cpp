#include "validate/lab_scene.h"

#include <utility>

#include "chart_ops.h"
#include "quantizer.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "seabed_verif.h"
#include "stage4.h"

namespace leadline
{

LabScene buildLabScene(const std::string &name)
{
  const GridSpec spec{401, 401, 0.0, 0.0, 2.5, 2.5};
  if (name == "v2")
  {
    const VerifSeabedParams p;
    TruthField truth = sampleVerifSeabed(p, spec);
    const Quantizer quant(1000.0, 0.0, 0.0);
    ChartBuildOptions opts;
    // Metric isobath suite from OUR real US4 harbour charts (data/enc/US409860, US456612:
    // 5/10/20/30/50 m) so the deep shelf-break contours (20/30/50) are present and bunched — the
    // fixture is no longer a <18 m "very gentle" toy (author steer 2026-07-12).
    opts.levels = {2.0, 5.0, 10.0, 20.0, 30.0, 50.0};
    opts.soundingStep = 10;
    opts.depareZmin = 2.0;
    opts.depareZmax = 30.0;
    // Real-chart look (#123, author 2026-07-12): generalize the marching-squares isobaths to the
    // IHO/ENC 0.3 mm vertex density at a harbour scale (1:20 000 -> 6 m) + Chaikin corner-smoothing,
    // so the contours are not densely subdivided. docs/refs/CHART_STANDARDS_GENERALIZATION_DIGEST.md.
    opts.targetScaleDenom = 20000.0;
    opts.smoothContourCorners = true;
    Stage4Mesh mesh = buildMeshFromChart(buildVerifChart(truth, p, quant, opts));
    return LabScene{std::move(mesh), std::move(truth)};
  }
  TruthField truth = sampleSeabed(SeabedParams{}, spec);
  Stage4Mesh mesh = buildStage4Mesh(truth);
  return LabScene{std::move(mesh), std::move(truth)};
}

} // namespace leadline
