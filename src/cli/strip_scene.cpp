#include "cli/strip_scene.h"

#include "export/viewer_data.h"
#include "stage4.h"

namespace leadline::cli
{

// #148: build the default-parameter strip surface of `chart` and emit its viewer layers (true
// N_orig+N_ins TIN, strip-densified isobaths, provenance-guarded extrema soundings) into `probe`.
// This is lab strip evidence, not the #161 registry strip build.
leadline::StripSurface emitChartStripScene(const leadline::SparseChart &chart, const leadline::Quantizer &quant,
                                           leadline::SceneProbe &probe)
{
  const leadline::StripSurface strip = leadline::buildStripSurface(chart);
  const leadline::Stage4Mesh stripMesh = leadline::buildMeshFromCdtInput(strip.input, quant, chart);
  leadline::emitStripScene(probe, stripMesh, strip.originalNodeCount, leadline::densifiedLevels(chart, {}));
  return strip;
}

} // namespace leadline::cli
