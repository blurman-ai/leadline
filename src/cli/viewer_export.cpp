#include <cstdio>
#include <exception>
#include <string>

#include "cdt_input.h"
#include "cli/display_mesh.h"
#include "cli/strip_scene.h"
#include "debug/insert_probe_sink.h"
#include "debug/probe.h"
#include "export/probe_json.h"
#include "export/viewer_data.h"
#include "export/viewer_json.h"
#include "interpolate/refine.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"
#include "validate/upscale_audit.h"

namespace leadline::cli
{
namespace
{

// 040/085: run real Steiner-point insert operators through ProbeInsertSink hook—each draws ITS inserted
// points as its own layer. Operator doesn't know about probe (all instrumentation in sink choice, zero copy-paste).
// Currently one phase (refine, 040); carve/sliver added the same way—one sink-creation line + operator call, no edits.
void upscalePhasesToProbe(const Stage4Mesh &mesh, leadline::SceneProbe &probe)
{
  const leadline::StageScope stage = probe.stage("geomorph");
  leadline::CdtInput in = leadline::cdtInputFromChart(mesh.chart);
  leadline::ProbeInsertSink sink(in, mesh.quant, probe, "upscale/refine (Steiner)", "#ff8a3d");
  // Same params as `leadline-lab upscale-audit` (validate/upscale_audit.h) -- single source, so the
  // viewer's silent phase and the audit's instrumented run are provably the same flow (#103).
  (void)leadline::refine(mesh.tin, leadline::upscaleRefineParams(), sink);
}

// Overlays on top of the base viewer scene: raw-contour underlay (086), the upscale/geomorph phase +
// its Steiner points, and the 092 correspondence layers.
void emitViewerOverlays(const Stage4Mesh &mesh, const leadline::TruthField &truth, leadline::SceneProbe &probe)
{
  leadline::emitRawContours(probe, buildStage4Mesh(truth, 0.0));
  leadline::emitUpscaleScene(mesh, truth, probe);
  upscalePhasesToProbe(mesh, probe);
  leadline::emitCorrespondence(probe, mesh);
  leadline::emitSlopeLines(probe, mesh);
  leadline::emitThalweg(probe, mesh);
}

} // namespace

int cmdViewerExport(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "viewer-export: usage: viewer-export <outdir>\n");
    return 2;
  }
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(leadline::SeabedParams{}, spec);
  try
  {
    // Thinning contours AT SOURCE (simplification 086) -> goes into CDT/naive, not just display.
    // denom=3125 -> ε≈0.3mm×3125≈0.94 m (half the softening of 6250: DP was eating shape on bends).
    const Stage4Mesh mesh = buildDisplayMesh(truth, 3125.0);
    leadline::SceneProbe probe;
    leadline::ViewerOptions opts;
    opts.truthStride = 3;
    // #148: strip layers alongside naive; extrema soundings re-emitted provenance-guarded from the
    // strip TIN, so the base must not double-emit them.
    opts.extremaSoundings = false;
    // Base (DEM+contours+naive) + UPSCALING PHASE: geomorph/thalweg surface (naive↔geomorph toggle) and
    // inserted points (Steiner) as separate layer "upscale/refine (Steiner)"—otherwise only naive in viewer.
    const leadline::ViewerData data = leadline::buildViewerData(mesh, truth, opts, probe);
    emitChartStripScene(mesh.chart, mesh.quant, probe);
    // 086 raw-contour underlay, upscale/geomorph phase + Steiner, and 092 correspondence layers.
    emitViewerOverlays(mesh, truth, probe);
    leadline::writeSectionGolden(mesh, data, {11.0, 12.0, 13.0, 14.0}, std::string(argv[2]) + "/section_golden.txt");
    leadline::writeProbeJs(probe.scene(), std::string(argv[2]) + "/probe_scene.js");
    std::printf("viewer-export: wrote probe_scene.js (base+upscale: geomorph/thalweg+Steiner) to %s\n", argv[2]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "viewer-export: %s\n", e.what());
    return 3;
  }
  return 0;
}

} // namespace leadline::cli
