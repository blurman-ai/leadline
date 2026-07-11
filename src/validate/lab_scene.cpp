#include "validate/lab_scene.h"

#include <utility>

#include "chart.h"
#include "quantizer.h"
#include "seabed.h"
#include "seabed_verif.h"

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
    opts.levels = {2.0, 5.0, 10.0};
    opts.soundingStep = 10;
    opts.depareZmin = 2.0;
    opts.depareZmax = 10.0;
    Stage4Mesh mesh = buildMeshFromChart(buildVerifChart(truth, p, quant, opts));
    return LabScene{std::move(mesh), std::move(truth)};
  }
  TruthField truth = sampleSeabed(SeabedParams{}, spec);
  Stage4Mesh mesh = buildStage4Mesh(truth);
  return LabScene{std::move(mesh), std::move(truth)};
}

} // namespace leadline
