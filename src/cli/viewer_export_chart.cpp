#include <cstdio>
#include <exception>
#include <string>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "cli/strip_scene.h"
#include "dcel.h"
#include "debug/probe.h"
#include "export/probe_json.h"
#include "export/viewer_data.h"
#include "export/viewer_json.h"
#include "interpolate/aniso_estimator.h"
#include "quantizer.h"
#include "stage4.h"
#include "tin_field.h"
#include "truth_field.h"

namespace leadline::cli
{
namespace
{

// Viewer export from REAL chart (chart_audit recipe). Truth layer is empty (real map has no
// ground-truth—collectTruth with empty grid writes nothing, bbox taken from mesh).
// Chart -> Stage4Mesh (CDT + walls + anisotropy CloughTocher). Same manual pipeline as chart_audit.
leadline::Stage4Mesh buildChartMesh(const leadline::SparseChart &chart)
{
  using namespace leadline;
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel dcel = buildDcel(tin.ct);
  AnisoParams ap;
  ap.method = SurfaceMethod::CloughTocher;
  AnisoField af = buildAnisoField(tin, dcel, ap);
  return Stage4Mesh{std::move(tin), std::move(dcel), std::move(af),
                    Quantizer(chart.scaleX, chart.scaleY, chart.originX, chart.originY), chart};
}
// Scene body of viewer-export-chart (#148): naive base + strip layers alongside it.
int runViewerExportChart(const leadline::SparseChart &chart, const char *outDir)
{
  try
  {
    const leadline::Stage4Mesh mesh = buildChartMesh(chart);
    leadline::SceneProbe probe;
    // Base (DEM+contours+naive). Extrema soundings come from the strip TIN instead
    // (provenance-guarded, #148), so the base must not double-emit them.
    leadline::ViewerOptions opts;
    opts.extremaSoundings = false;
    const leadline::ViewerData data =
        leadline::buildViewerData(mesh, leadline::TruthField{leadline::GridSpec{}}, opts, probe);
    leadline::writeSectionGolden(mesh, data, {5.0, 10.0, 15.0, 20.0}, std::string(outDir) + "/section_golden.txt");
    const leadline::StripSurface strip = emitChartStripScene(chart, mesh.quant, probe);
    leadline::writeProbeJs(probe.scene(), std::string(outDir) + "/probe_scene.js");
    std::printf("viewer-export-chart: wrote probe_scene.js + section_golden.txt to %s (strip: %d->%d nodes, refined "
                "%d, relaxed %d)\n",
                outDir, strip.originalNodeCount, static_cast<int>(strip.input.nodes.size()), strip.refine.inserted,
                strip.relax.relaxed);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "viewer-export-chart: %s\n", e.what());
    return 3;
  }
  return 0;
}

} // namespace

int cmdViewerExportChart(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "viewer-export-chart: usage: viewer-export-chart <chart> <outdir>\n");
    return 2;
  }
  return runViewerExportChart(leadline::readChart(argv[2]), argv[3]);
}

} // namespace leadline::cli
