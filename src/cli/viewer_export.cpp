#include "cli/viewer_export.h"

#include <cstdio>
#include <exception>
#include <string>
#include <vector>

#include "cdt_input.h"
#include "cli/display_mesh.h"
#include "debug/insert_probe_sink.h"
#include "debug/probe.h"
#include "export/probe_json.h"
#include "export/viewer_data.h"
#include "export/viewer_json.h"
#include "geomorph/chart_forms.h"
#include "interpolate/curved_tin.h"
#include "interpolate/refine.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "validate/upscale_audit.h"

namespace leadline::cli
{
namespace
{

// Flat-floors study (backlog/glm/flat_floors) + SURFACE_IDENTITY_AUDIT slice 2: the static scene
// carries the REGISTRY product surfaces, emitted first so the viewer's default-visible surface
// (the first in the list) follows `surface::kDefaultSurfaceMethod`, not the raw P1 reference.
// Isobaths come from the same SurfaceBuild (one surface, one name). Confidence is a 1.0 placeholder
// until #171's per-segment confidence is threaded into the scene.
struct ProductSurfaceSpec
{
  leadline::surface::SurfaceMethod method = leadline::surface::kDefaultSurfaceMethod;
  std::string name;
  std::string contourLayer;
  const char *color = "#ff9f40";
  const char *surfaceColor = "#ff9f40";
};

// Viewer layer token for a product method: the registry summaryPrefix without its trailing '-'
// (`tension-` -> `tension`), falling back to the registry name when the prefix is empty (`naive`).
std::string productLayerToken(leadline::surface::SurfaceMethod method)
{
  const leadline::SurfaceMethodInfo &info = leadline::surfaceMethodInfo(method);
  std::string token = info.summaryPrefix;
  if (!token.empty() && token.back() == '-')
    token.pop_back();
  return token.empty() ? std::string(info.name) : token;
}

ProductSurfaceSpec productSurfaceSpec(leadline::surface::SurfaceMethod method)
{
  const std::string token = productLayerToken(method);
  const char *color = method == leadline::surface::SurfaceMethod::Tension ? "#b197fc" : "#ff9f40";
  return ProductSurfaceSpec{method, "surface/" + token, "map/contours-" + token, color, color};
}

std::vector<ProductSurfaceSpec> productSurfaceSpecs(leadline::surface::SurfaceMethod primary)
{
  std::vector<ProductSurfaceSpec> specs{productSurfaceSpec(primary)};
  if (primary != leadline::surface::SurfaceMethod::Canonical)
    specs.push_back(productSurfaceSpec(leadline::surface::SurfaceMethod::Canonical));
  return specs;
}

void emitProductSurface(leadline::SceneProbe &probe, const leadline::SparseChart &chart,
                        const leadline::Quantizer &quant, const ProductSurfaceSpec &spec)
{
  const leadline::SurfaceBuild b = leadline::buildSurface(chart, spec.method, leadline::SurfaceParams{});
  const leadline::TinField tin = leadline::drawTin(b.tin, {.undrawn = &b.landMask}).tin;
  leadline::Surface s;
  s.name = spec.name;
  s.color = spec.surfaceColor;
  s.verts.reserve(tin.ct.mesh.vertices.size());
  s.z.reserve(tin.depth.size());
  for (const leadline::Point &v : tin.ct.mesh.vertices)
    s.verts.push_back({static_cast<double>(quant.toWorldX(v.x)), static_cast<double>(quant.toWorldY(v.y))});
  for (const double d : tin.depth)
    s.z.push_back(d);
  s.confidence.assign(s.z.size(), 1.0);
  s.tris.reserve(tin.ct.mesh.triangles.size());
  for (const leadline::Triangle &t : tin.ct.mesh.triangles)
    s.tris.push_back({t.a, t.b, t.c});
  probe.addSurface(std::move(s));

  std::vector<leadline::Vec3> iso;
  for (const leadline::IsoLevel &lvl : b.isobaths)
    for (const leadline::IsoSeg &seg : lvl.segs)
    {
      iso.push_back({quant.toWorldX(seg.ax), quant.toWorldY(seg.ay), lvl.level});
      iso.push_back({quant.toWorldX(seg.bx), quant.toWorldY(seg.by), lvl.level});
    }
  probe.addSegments(iso, leadline::Attr{spec.contourLayer, spec.color, 0, ""});
  std::printf("viewer-export: product surface %s nodes=%zu isobath_levels=%zu\n", spec.name.c_str(),
              b.tin.ct.mesh.vertices.size(), b.isobaths.size());
}

// Optional `--surface <name>`: override the default-visible surface; registry lookup is the CLI
// name parser, so every registered method stays reachable and unknown names fail loudly.
bool parseViewerSurfaceOption(int argc, char **argv, leadline::surface::SurfaceMethod &method, std::string &error)
{
  for (int i = 3; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg != "--surface")
    {
      error = "unknown argument: " + arg;
      return false;
    }
    if (i + 1 >= argc)
    {
      error = "--surface requires a method name";
      return false;
    }
    const leadline::SurfaceMethodInfo *info = leadline::findSurfaceMethod(argv[++i]);
    if (info == nullptr)
    {
      error = "unknown surface method: " + std::string(argv[i]);
      return false;
    }
    method = info->method;
  }
  return true;
}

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
void emitViewerOverlays(const Stage4Mesh &mesh, const leadline::ChartForms &forms, const leadline::TruthField &truth,
                        leadline::SceneProbe &probe)
{
  leadline::emitRawContours(probe, buildStage4Mesh(truth, 0.0));
  leadline::emitUpscaleScene(mesh, forms, truth, probe, false);
  upscalePhasesToProbe(mesh, probe);
  leadline::emitCorrespondence(probe, mesh);
  leadline::emitSlopeLines(probe, mesh);
  leadline::emitThalweg(probe, mesh);
}

void writeViewerExportArtifacts(const Stage4Mesh &mesh, const leadline::ViewerData &data,
                                const leadline::SceneProbe &probe, const char *outdir)
{
  leadline::writeSectionGolden(mesh, data, {11.0, 12.0, 13.0, 14.0}, std::string(outdir) + "/section_golden.txt");
  leadline::writeProbeJs(probe.scene(), std::string(outdir) + "/probe_scene.js");
  std::printf("viewer-export: wrote probe_scene.js (product surface + canonical alternative + naive reference) to %s\n",
              outdir);
}

void buildViewerExportScene(const Stage4Mesh &mesh, const leadline::TruthField &truth,
                            leadline::surface::SurfaceMethod primary, const char *outdir)
{
  leadline::SceneProbe probe;
  // Primary product surface first: the viewer's default-visible surface follows the registry
  // default (`surface::kDefaultSurfaceMethod`); canonical stays as the comparison alternative.
  emitViewerProductSurfaces(probe, mesh.chart, mesh.quant, primary);
  leadline::ViewerOptions opts;
  opts.truthStride = 3;
  // #148: strip layers alongside naive; extrema soundings re-emitted provenance-guarded from the
  // strip TIN, so the base must not double-emit them.
  opts.extremaSoundings = false;
  // Base (DEM+contours+naive) plus non-surface diagnostics. Lab estimator fields and experimental
  // surfaces stay out of the static product scene.
  const leadline::ChartForms forms = leadline::classifyChart(mesh.tin, mesh.chart);
  const leadline::ViewerData data = leadline::buildViewerData(mesh, forms, truth, opts, probe);
  // 086 raw-contour underlay, upscale/geomorph phase + Steiner, and 092 correspondence layers.
  emitViewerOverlays(mesh, forms, truth, probe);
  writeViewerExportArtifacts(mesh, data, probe, outdir);
}

} // namespace

void emitViewerProductSurfaces(leadline::SceneProbe &probe, const leadline::SparseChart &chart,
                               const leadline::Quantizer &quant, leadline::surface::SurfaceMethod primary)
{
  for (const ProductSurfaceSpec &spec : productSurfaceSpecs(primary))
    emitProductSurface(probe, chart, quant, spec);
}

int cmdViewerExport(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "viewer-export: usage: viewer-export <outdir> [--surface naive|canonical|strip|tension]\n");
    return 2;
  }
  leadline::surface::SurfaceMethod primary = leadline::surface::kDefaultSurfaceMethod;
  std::string parseError;
  if (!parseViewerSurfaceOption(argc, argv, primary, parseError))
  {
    std::fprintf(stderr, "viewer-export: %s\n", parseError.c_str());
    return 2;
  }
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(leadline::SeabedParams{}, spec);
  try
  {
    // Thinning contours AT SOURCE (simplification 086) -> goes into CDT/naive, not just display.
    // denom=3125 -> ε≈0.3mm×3125≈0.94 m (half the softening of 6250: DP was eating shape on bends).
    const Stage4Mesh mesh = buildDisplayMesh(truth, 3125.0);
    buildViewerExportScene(mesh, truth, primary, argv[2]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "viewer-export: %s\n", e.what());
    return 3;
  }
  return 0;
}

} // namespace leadline::cli
