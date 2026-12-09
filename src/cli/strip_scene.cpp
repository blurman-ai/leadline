#include "cli/strip_scene.h"

#include "export/viewer_data.h"

namespace leadline::cli
{

// #148/#192: build the registry strip surface of `chart` and emit its viewer layers (true
// N_orig+N_ins TIN, matching product isobaths, provenance-guarded extrema soundings) into `probe`.
leadline::SurfaceBuild emitChartStripScene(const leadline::SparseChart &chart, const leadline::Quantizer &quant,
                                           leadline::SceneProbe &probe)
{
  leadline::SurfaceBuild surface =
      leadline::buildSurface(chart, leadline::surface::SurfaceMethod::Strip, leadline::SurfaceParams{});
  leadline::emitStripScene(probe, surface, chart, quant);
  return surface;
}

} // namespace leadline::cli
