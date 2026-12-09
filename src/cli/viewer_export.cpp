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

// Flat-floors study (backlog/glm/flat_floors) + SURFACE_IDENTITY_AUDIT slice 2: the static scene
// carries the REGISTRY product surfaces, emitted first so the viewer's default-visible surface
// (the first in the list) is the product `canonical`, not the raw P1 reference. Isobaths come from
// the same SurfaceBuild (one surface, one name). Confidence is a 1.0 placeholder until #171's
// per-segment confidence is threaded into the scene.
struct ProductSurfaceSpec
{
  leadline::surface::SurfaceMethod method = leadline::surface::SurfaceMethod::Canonical;
  const char *name = "surface/canonical";
  const char *contourLayer = "map/contours-canonical";
  const char *color = "#ff9f40";
};

void emitProductSurface(leadline::SceneProbe &probe, const leadline::SparseChart &chart,
                        const leadline::Quantizer &quant, const ProductSurfaceSpec &spec)
{
  const leadline::SurfaceBuild b = leadline::buildSurface(chart, spec.method, leadline::SurfaceParams{});
  leadline::Surface s;
  s.name = spec.name;
  s.verts.reserve(b.tin.ct.mesh.vertices.size());
  s.z.reserve(b.tin.depth.size());
  for (const leadline::Point &v : b.tin.ct.mesh.vertices)
    s.verts.push_back({static_cast<double>(quant.toWorldX(v.x)), static_cast<double>(quant.toWorldY(v.y))});
  for (const double d : b.tin.depth)
    s.z.push_back(d);
  s.confidence.assign(s.z.size(), 1.0);
  s.tris.reserve(b.tin.ct.mesh.triangles.size());
  for (const leadline::Triangle &t : b.tin.ct.mesh.triangles)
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
  std::printf("viewer-export: product surface %s nodes=%zu isobath_levels=%zu\n", spec.name,
              b.tin.ct.mesh.vertices.size(), b.isobaths.size());
}

void emitProductSurfaces(leadline::SceneProbe &probe, const Stage4Mesh &mesh)
{
  // Emitted FIRST so the viewer's default-visible surface (first in the list) is the product
  // `canonical` (flat-floors run 2026-12-09; SURFACE_IDENTITY_AUDIT slice 2). naive stays available
  // as the raw-P1 reference; lab estimator fields are labelled.
  emitProductSurface(probe, mesh.chart, mesh.quant, {});
  emitProductSurface(probe, mesh.chart, mesh.quant,
                     {leadline::surface::SurfaceMethod::Tension, "surface/tension", "map/contours-tension", "#b197fc"});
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
void emitViewerOverlays(const Stage4Mesh &mesh, const leadline::TruthField &truth, leadline::SceneProbe &probe)
{
  leadline::emitRawContours(probe, buildStage4Mesh(truth, 0.0));
  leadline::emitUpscaleScene(mesh, truth, probe);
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
  std::printf("viewer-export: wrote probe_scene.js (base+upscale: geomorph/thalweg+Steiner) to %s\n", outdir);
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
    emitProductSurfaces(probe, mesh); // product first: the default-visible surface is `canonical`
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
    writeViewerExportArtifacts(mesh, data, probe, argv[2]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "viewer-export: %s\n", e.what());
    return 3;
  }
  return 0;
}

} // namespace leadline::cli
