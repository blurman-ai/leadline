#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "chart.h"
#include "chart_quantizer.h"
#include "chart_reader.h"
#include "cli/strip_scene.h"
#include "cli/viewer_export.h"
#include "debug/probe.h"
#include "densify.h"
#include "export/viewer_data.h"
#include "export/viewer_json.h"
#include "geomorph/chart_forms.h"
#include "geomorph/feature_support.h"
#include "seabed.h"
#include "seabed_fixture.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "test_harness.h"
#include "test_scratch.h"

using leadline::buildStage4Mesh;
using leadline::buildViewerData;
using leadline::GridSpec;
using leadline::sampleSeabed;
using leadline::Stage4Mesh;
using leadline::TruthField;
using leadline::ViewerData;
using leadline::writeSectionGolden;
using leadline::writeViewerJs;

namespace
{

const GridSpec kSpec{81, 81, 0.0, 0.0, 10.0, 10.0};

std::string slurp(const std::string &path)
{
  std::ifstream in(path);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

bool has(const std::string &s, const std::string &sub) { return s.find(sub) != std::string::npos; }

bool sameTinGeometry(const leadline::TinField &a, const leadline::TinField &b)
{
  if (a.ct.mesh.vertices.size() != b.ct.mesh.vertices.size() ||
      a.ct.mesh.triangles.size() != b.ct.mesh.triangles.size() || a.depth.size() != b.depth.size())
  {
    return false;
  }
  for (std::size_t i = 0; i < a.ct.mesh.vertices.size(); ++i)
  {
    if (a.ct.mesh.vertices[i].x != b.ct.mesh.vertices[i].x || a.ct.mesh.vertices[i].y != b.ct.mesh.vertices[i].y ||
        a.depth[i] != b.depth[i])
    {
      return false;
    }
  }
  for (std::size_t i = 0; i < a.ct.mesh.triangles.size(); ++i)
  {
    const leadline::Triangle &ta = a.ct.mesh.triangles[i];
    const leadline::Triangle &tb = b.ct.mesh.triangles[i];
    if (ta.a != tb.a || ta.b != tb.b || ta.c != tb.c)
    {
      return false;
    }
  }
  return true;
}

bool sameIsobathGeometry(const std::vector<leadline::IsoLevel> &a, const std::vector<leadline::IsoLevel> &b)
{
  if (a.size() != b.size())
  {
    return false;
  }
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    if (a[i].level != b[i].level || a[i].segs.size() != b[i].segs.size())
    {
      return false;
    }
    for (std::size_t j = 0; j < a[i].segs.size(); ++j)
    {
      const leadline::IsoSeg &sa = a[i].segs[j];
      const leadline::IsoSeg &sb = b[i].segs[j];
      if (sa.ax != sb.ax || sa.ay != sb.ay || sa.bx != sb.bx || sa.by != sb.by || sa.face != sb.face)
      {
        return false;
      }
    }
  }
  return true;
}

void checkSceneSurfaceMatches(const leadline::Surface &surface, const leadline::TinField &tin,
                              const leadline::Quantizer &quant)
{
  CHECK(surface.verts.size() == tin.ct.mesh.vertices.size());
  CHECK(surface.tris.size() == tin.ct.mesh.triangles.size());
  CHECK(surface.z.size() == tin.depth.size());
  if (surface.verts.size() != tin.ct.mesh.vertices.size() || surface.tris.size() != tin.ct.mesh.triangles.size() ||
      surface.z.size() != tin.depth.size())
  {
    return;
  }
  for (std::size_t i = 0; i < surface.verts.size(); ++i)
  {
    const leadline::Point &p = tin.ct.mesh.vertices[i];
    CHECK(surface.verts[i][0] == quant.toWorldX(p.x));
    CHECK(surface.verts[i][1] == quant.toWorldY(p.y));
    CHECK(surface.z[i] == tin.depth[i]);
  }
  for (std::size_t i = 0; i < surface.tris.size(); ++i)
  {
    const leadline::Triangle &t = tin.ct.mesh.triangles[i];
    CHECK(surface.tris[i][0] == t.a);
    CHECK(surface.tris[i][1] == t.b);
    CHECK(surface.tris[i][2] == t.c);
  }
}

void checkStripContourPoints(const leadline::Primitive &layer, const std::vector<leadline::IsoLevel> &isobaths,
                             const leadline::Quantizer &quant)
{
  std::size_t expectedPoints = 0;
  for (const leadline::IsoLevel &level : isobaths)
  {
    expectedPoints += level.segs.size() * 2;
  }
  CHECK(layer.pts.size() == expectedPoints);
  if (layer.pts.size() != expectedPoints)
  {
    return;
  }
  std::size_t at = 0;
  for (const leadline::IsoLevel &level : isobaths)
  {
    for (const leadline::IsoSeg &seg : level.segs)
    {
      const std::array<double, 2> a{quant.originX() + seg.ax / quant.scaleX(),
                                    quant.originY() + seg.ay / quant.scaleY()};
      const std::array<double, 2> b{quant.originX() + seg.bx / quant.scaleX(),
                                    quant.originY() + seg.by / quant.scaleY()};
      for (const std::array<double, 2> &p : {a, b})
      {
        CHECK(std::abs(layer.pts[at][0] - p[0]) < 1e-9);
        CHECK(std::abs(layer.pts[at][1] - p[1]) < 1e-9);
        CHECK(layer.pts[at][2] == level.level);
        ++at;
      }
    }
  }
}

} // namespace

// JSON-wrapper contains all layers; re-write byte-identical (determinism).
LL_TEST(viewer_js_fields_and_determinism)
{
  const TruthField truth = sampleSeabed(leadline::SeabedParams{}, kSpec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(kSpec).mesh;
  const ViewerData d = buildViewerData(mesh, leadline::classifyChart(mesh.tin, mesh.chart), truth, {2, 2});
  REQUIRE(!d.surface.empty() && !d.tris.empty());
  const std::string path = lltest::scratchPath("viewer_js.tmp");
  writeViewerJs(d, path);
  const std::string js = slurp(path);
  for (const char *key : {"LEADLINE_VIEWER_DATA", "z_naive", "z_geomorph", "confidence", "slope_deg", "aspect_deg",
                          "tin_edges", "tin_nodes", "sparse", "truth", "advisory reconstruction"})
  {
    CHECK(has(js, key));
  }
  writeViewerJs(d, path);
  CHECK(slurp(path) == js);
}

// Golden-section via production contourLevel: non-empty for level in range, deterministic,
// both surfaces present (naive and geomorph).
LL_TEST(viewer_golden_determinism)
{
  const TruthField truth = sampleSeabed(leadline::SeabedParams{}, kSpec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(kSpec).mesh;
  const ViewerData d = buildViewerData(mesh, leadline::classifyChart(mesh.tin, mesh.chart), truth, {2, 2});
  const std::string path = lltest::scratchPath("golden.tmp");
  writeSectionGolden(mesh, d, {12.0, 13.0}, path);
  const std::string g = slurp(path);
  CHECK(!g.empty());
  CHECK(has(g, "naive "));
  CHECK(has(g, "geomorph "));
  writeSectionGolden(mesh, d, {12.0, 13.0}, path);
  CHECK(slurp(path) == g);
}

// Overlay emitters are display exporters, but their layer contract is real viewer behavior: raw
// contours, correspondence methods, slope lines, thalweg scaffold, and the strip product TIN must be
// emitted under stable names with geometry in the same world frame as the mesh.
LL_TEST(viewer_overlay_emitters_write_stable_layers)
{
  const leadline::SparseChart chart =
      leadline::readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const Stage4Mesh mesh = leadline::buildMeshFromChart(chart);
  leadline::SceneProbe probe;
  leadline::emitRawContours(probe, mesh);
  leadline::emitCorrespondence(probe, mesh);
  leadline::emitSlopeLines(probe, mesh);
  leadline::emitThalweg(probe, mesh);

  bool sawRaw = false, sawCorr = false, sawSlope = false;
  for (const leadline::Primitive &prim : probe.scene().prims)
  {
    sawRaw = sawRaw || prim.layer == "map/contours-raw";
    sawCorr = sawCorr || prim.layer.rfind("corr/", 0) == 0;
    sawSlope = sawSlope || prim.layer.rfind("slopeline/", 0) == 0;
    for (const leadline::Vec3 &pt : prim.pts)
    {
      CHECK(std::isfinite(pt[0]));
      CHECK(std::isfinite(pt[1]));
      CHECK(std::isfinite(pt[2]));
    }
  }
  CHECK(sawRaw);
  CHECK(sawCorr);
  CHECK(sawSlope);
}

LL_TEST(viewer_strip_scene_emits_product_tin_contours_and_guarded_extrema)
{
  const leadline::SparseChart chart =
      leadline::readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const leadline::Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const leadline::SurfaceBuild strip = leadline::buildSurface(chart, leadline::surface::SurfaceMethod::Strip, {});

  leadline::SceneProbe probe;
  leadline::emitStripScene(probe, strip, chart, quant);

  bool sawTin = false, sawContours = false, sawExtrema = false;
  for (const leadline::Surface &surface : probe.scene().surfaces)
  {
    if (surface.name == "surface/strip-tin (lab)")
    {
      sawTin = true;
      CHECK(surface.verts.size() == strip.tin.ct.mesh.vertices.size());
      CHECK(surface.tris.size() == strip.tin.ct.mesh.triangles.size());
      CHECK(surface.z.size() == surface.verts.size());
      CHECK(surface.confidence.size() == surface.verts.size());
    }
  }
  for (const leadline::Primitive &prim : probe.scene().prims)
  {
    sawContours = sawContours || prim.layer == "contours/strip-densified";
    sawExtrema = sawExtrema || prim.layer == "map/soundings-pits" || prim.layer == "map/soundings-banks";
  }
  CHECK(sawTin);
  CHECK(sawContours);
  CHECK(sawExtrema);
}

// #192 regression: the static chart strip scene must transport the registry strip SurfaceBuild and its
// already-sliced adaptive/masked isobaths. On the pre-fix code this fails twice: the mesh is the
// default-parameter lab strip, and the contour layer is a uniform unmasked re-slice (665 vs 40 segments
// on this fixture) with fractional endpoints truncated by the integer-only world conversion.
LL_TEST(viewer_chart_strip_scene_matches_registry_surface_and_isobaths)
{
  const leadline::SparseChart chart =
      leadline::readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const leadline::Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const leadline::SurfaceBuild expected = leadline::buildSurface(chart, leadline::surface::SurfaceMethod::Strip, {});

  leadline::SceneProbe probe;
  const leadline::SurfaceBuild emitted = leadline::cli::emitChartStripScene(chart, quant, probe);
  CHECK(sameTinGeometry(emitted.tin, expected.tin));
  CHECK(sameIsobathGeometry(emitted.isobaths, expected.isobaths));

  const leadline::Surface *stripSurface = nullptr;
  for (const leadline::Surface &surface : probe.scene().surfaces)
  {
    stripSurface = surface.name == "surface/strip-tin (lab)" ? &surface : stripSurface;
  }
  REQUIRE(stripSurface != nullptr);
  checkSceneSurfaceMatches(*stripSurface, expected.tin, quant);

  const leadline::Primitive *contours = nullptr;
  for (const leadline::Primitive &prim : probe.scene().prims)
  {
    contours = prim.layer == "contours/strip-densified" ? &prim : contours;
  }
  REQUIRE(contours != nullptr);
  checkStripContourPoints(*contours, expected.isobaths, quant);

  std::size_t segments = 0;
  for (const leadline::IsoLevel &level : expected.isobaths)
  {
    segments += level.segs.size();
  }
  std::printf("viewer_chart_strip_scene_matches_registry: nodes=%zu triangles=%zu isobath_segments=%zu\n",
              expected.tin.ct.mesh.vertices.size(), expected.tin.ct.mesh.triangles.size(), segments);
}

// #211: viewer-export's first (default-visible) product surface follows the registry default, the
// canonical layer stays as the explicit comparison alternative, and an explicit primary overrides it.
LL_TEST(viewer_product_surface_default_follows_registry)
{
  using leadline::surface::SurfaceMethod;
  leadline::SparseChart chart;
  for (int j = 0; j < 5; ++j)
  {
    for (int i = 0; i < 5; ++i)
    {
      chart.soundings.push_back(leadline::Sounding{leadline::Point{i * 100, j * 100}, 10.0 + i});
    }
  }
  const leadline::Quantizer quant = leadline::quantizerFromChart(chart);
  const SurfaceMethod defaultMethod = leadline::surface::kDefaultSurfaceMethod;
  const leadline::SurfaceMethodInfo &info = leadline::surfaceMethodInfo(defaultMethod);
  std::string expectedToken = info.summaryPrefix;
  if (!expectedToken.empty() && expectedToken.back() == '-')
  {
    expectedToken.pop_back();
  }
  if (expectedToken.empty())
  {
    expectedToken = info.name;
  }

  leadline::SceneProbe probe;
  leadline::cli::emitViewerProductSurfaces(probe, chart, quant, defaultMethod);
  REQUIRE(!probe.scene().surfaces.empty());
  CHECK(probe.scene().surfaces.front().name == "surface/" + expectedToken);

  bool sawDefaultContours = false;
  bool sawCanonicalSurface = defaultMethod == SurfaceMethod::Canonical;
  bool sawCanonicalContours = defaultMethod == SurfaceMethod::Canonical;
  for (const leadline::Surface &surface : probe.scene().surfaces)
  {
    sawCanonicalSurface = sawCanonicalSurface || surface.name == "surface/canonical";
  }
  for (const leadline::Primitive &prim : probe.scene().prims)
  {
    sawDefaultContours = sawDefaultContours || prim.layer == "map/contours-" + expectedToken;
    sawCanonicalContours = sawCanonicalContours || prim.layer == "map/contours-canonical";
  }
  CHECK(sawDefaultContours);
  CHECK(sawCanonicalSurface);
  CHECK(sawCanonicalContours);

  // Explicit --surface override: the requested method is emitted first, with no duplicate canonical.
  leadline::SceneProbe overrideProbe;
  leadline::cli::emitViewerProductSurfaces(overrideProbe, chart, quant, SurfaceMethod::Canonical);
  REQUIRE(!overrideProbe.scene().surfaces.empty());
  CHECK(overrideProbe.scene().surfaces.front().name == "surface/canonical");
  CHECK(overrideProbe.scene().surfaces.size() == 1);
}
