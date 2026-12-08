#include <cmath>
#include <fstream>
#include <sstream>
#include <string>

#include "chart.h"
#include "debug/probe.h"
#include "densify.h"
#include "export/viewer_data.h"
#include "export/viewer_json.h"
#include "geomorph/feature_support.h"
#include "seabed.h"
#include "seabed_fixture.h"
#include "stage4.h"
#include "test_harness.h"
#include "test_scratch.h"
#include "truth_field.h"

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

} // namespace

// JSON-wrapper contains all layers; re-write byte-identical (determinism).
LL_TEST(viewer_js_fields_and_determinism)
{
  const TruthField truth = sampleSeabed(leadline::SeabedParams{}, kSpec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(kSpec).mesh;
  const ViewerData d = buildViewerData(mesh, truth, {2, 2});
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
  const ViewerData d = buildViewerData(mesh, truth, {2, 2});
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
  const Stage4Mesh mesh = leadline::buildMeshFromChart(chart);
  const std::vector<double> levels = leadline::chartLevelsUnique(chart);
  const int originalCount = static_cast<int>(mesh.tin.ct.mesh.vertices.size());

  leadline::SceneProbe probe;
  leadline::emitStripScene(probe, mesh, originalCount, levels);

  bool sawTin = false, sawContours = false, sawExtrema = false;
  for (const leadline::Surface &surface : probe.scene().surfaces)
  {
    if (surface.name == "surface/strip-tin")
    {
      sawTin = true;
      CHECK(surface.verts.size() == mesh.tin.ct.mesh.vertices.size());
      CHECK(surface.tris.size() == mesh.tin.ct.mesh.triangles.size());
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
