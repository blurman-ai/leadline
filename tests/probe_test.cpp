#include <fstream>
#include <sstream>
#include <string>

#include "debug/probe.h"
#include "export/confidence_attributes.h"
#include "export/probe_json.h"
#include "export/viewer_data.h"
#include "export/viewer_json.h"
#include "geomorph/chart_forms.h"
#include "geomorph/confidence.h"
#include "seabed.h"
#include "seabed_fixture.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "test_harness.h"
#include "test_scratch.h"

using namespace leadline;

namespace
{

bool eqPrim(const Primitive &a, const Primitive &b)
{
  return a.kind == b.kind && a.pts == b.pts && a.layer == b.layer && a.stage == b.stage && a.color == b.color &&
         a.label == b.label && a.size == b.size;
}

std::string slurp(const std::string &path)
{
  std::ifstream in(path);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

bool hasLayer(const DebugScene &sc, const std::string &layer, Kind kind)
{
  for (const Primitive &p : sc.prims)
  {
    if (p.layer == layer && p.kind == kind && !p.pts.empty())
    {
      return true;
    }
  }
  return false;
}

std::string p_stage(const DebugScene &sc, const std::string &layer)
{
  for (const Primitive &p : sc.prims)
  {
    if (p.layer == layer)
    {
      return p.stage;
    }
  }
  return "";
}

// Fixed sequence of calls — common input for collection and determinism tests.
void drawFixture(Probe &p)
{
  p.landmark("outlet", Vec3{10, 20, 5}, 120.0);
  {
    const StageScope s = p.stage("geomorph");
    p.addPoints({Vec3{1, 2, 3}, Vec3{4, 5, 6}}, Attr{"geomorph/inserted points", "#ffd24a", 3, "-12.4"});
    p.addLine(Vec3{0, 0, 0}, Vec3{1, 1, 1}, Attr{"geomorph/TIN wireframe", "#ffffff", 0, ""});
  }
  p.addArrow(Vec3{0, 0, 0}, Vec3{2, 0, 0}, Attr{"flow/gradient", "#ffffff", 0, ""});
}

} // namespace

LL_TEST(probe_scene_collects_attributes_and_layers)
{
  SceneProbe p;
  drawFixture(p);
  const DebugScene &sc = p.scene();

  REQUIRE(sc.prims.size() == 3);
  const Primitive &pts = sc.prims[0];
  CHECK(pts.kind == Kind::Points);
  REQUIRE(pts.pts.size() == 2);
  CHECK((pts.pts[0] == Vec3{1, 2, 3}));
  CHECK(pts.layer == "geomorph/inserted points");
  CHECK(pts.color == "#ffd24a");
  CHECK(pts.size == 3);
  CHECK(pts.label == "-12.4");
  CHECK(pts.stage == "geomorph"); // stamp from scope

  CHECK(sc.prims[1].kind == Kind::Line);
  CHECK(sc.prims[1].stage == "geomorph");
  CHECK(sc.prims[1].color == "#ffffff"); // default Attr

  REQUIRE(sc.landmarks.size() == 1);
  CHECK(sc.landmarks[0].name == "outlet");
  CHECK((sc.landmarks[0].at == Vec3{10, 20, 5}));
  CHECK(sc.landmarks[0].radius == 120.0);
}

LL_TEST(probe_stage_scope_restores_and_registers)
{
  SceneProbe p;
  drawFixture(p);
  const DebugScene &sc = p.scene();

  // Arrow drawn OUTSIDE scope -> stage empty (scope restored).
  CHECK(sc.prims[2].kind == Kind::Arrow);
  CHECK(sc.prims[2].stage.empty());

  // Stage registered once, in order of appearance.
  REQUIRE(sc.stages.size() == 1);
  CHECK(sc.stages[0] == "geomorph");
}

LL_TEST(probe_null_is_noop_smoke)
{
  // NullProbe has no observable state: all methods are no-op, run does not fail.
  NullProbe n;
  drawFixture(n);
  CHECK(true);
}

LL_TEST(probe_scene_is_deterministic)
{
  SceneProbe a;
  SceneProbe b;
  drawFixture(a);
  drawFixture(b);
  const DebugScene &x = a.scene();
  const DebugScene &y = b.scene();

  REQUIRE(x.prims.size() == y.prims.size());
  REQUIRE(x.stages == y.stages);
  REQUIRE(x.landmarks.size() == y.landmarks.size());
  for (std::size_t i = 0; i < x.prims.size(); ++i)
  {
    CHECK(eqPrim(x.prims[i], y.prims[i]));
  }
}

LL_TEST(probe_coords_stored_exact)
{
  // Probe does not round: byte-exact storage of world coordinates (originals exact).
  const double tricky = 0.1 + 0.2; // != 0.3 in double — should reach as-is
  const double big = 1234567.890123;
  SceneProbe p;
  p.addPoints({Vec3{tricky, big, -42.5}}, Attr{"t/p", "#ffffff", 0, ""});
  const Vec3 &v = p.scene().prims.at(0).pts.at(0);
  CHECK(v[0] == tricky);
  CHECK(v[1] == big);
  CHECK(v[2] == -42.5);
}

// MAIN invariant (085): instrumentation does NOT affect pipeline output. Run buildViewerData with
// NullProbe and with SceneProbe -> serialized viewer_data byte-identical. And probe actually worked.
LL_TEST(probe_does_not_perturb_viewer_output)
{
  const TruthField truth = sampleSeabed(SeabedParams{}, GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0});
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0}).mesh;

  NullProbe np;
  SceneProbe sp;
  const ViewerData a = buildViewerData(mesh, leadline::classifyChart(mesh.tin, mesh.chart), truth, {4, 2}, np);
  const ViewerData b = buildViewerData(mesh, leadline::classifyChart(mesh.tin, mesh.chart), truth, {4, 2}, sp);
  const std::string nullPath = lltest::scratchPath("probe_null.tmp");
  const std::string scenePath = lltest::scratchPath("probe_scene.tmp");
  writeViewerJs(a, nullPath);
  writeViewerJs(b, scenePath);
  CHECK(slurp(nullPath) == slurp(scenePath)); // byte-identical
  CHECK(!sp.scene().prims.empty());           // probe not empty
}

// BASE (buildViewerData without upscale phase): only naive + contours + dem. No geomorph/thalweg/soundings/
// landmarks — phase not called, none present.
LL_TEST(probe_base_scene_naive_contours_dem)
{
  const TruthField truth = sampleSeabed(SeabedParams{}, GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0});
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0}).mesh;
  SceneProbe sp;
  const ViewerData d = buildViewerData(mesh, leadline::classifyChart(mesh.tin, mesh.chart), truth, {}, sp);
  CHECK(!d.surface.empty());
  const DebugScene &sc = sp.scene();

  CHECK(hasLayer(sc, "map/contours", Kind::Line)); // contours (source, ingest stage)
  CHECK(p_stage(sc, "map/contours") == "ingest");
  CHECK(hasLayer(sc, "map/soundings", Kind::Points)); // soundings — in base (ingest, before geomorph)
  // naive — surface; dem — regular grid (Grid), more compact than triangulation
  bool naive = false;
  for (const Surface &s : sc.surfaces)
  {
    naive = naive || s.name == "surface/naive";
  }
  CHECK(naive);
  bool dem = false;
  for (const Grid &g : sc.grids)
  {
    dem = dem || g.name == "dem/true bottom";
  }
  CHECK(dem);
  CHECK(sc.landmarks.empty());                   // no upscale phase -> no landmarks
  CHECK(!hasLayer(sc, "TIN/edges", Kind::Line)); // edges — in upscale phase

  // Synth soundings in extrema: pits (local depth maximum) and banks (minimum) present,
  // and each pit strictly deeper than each bank in its vicinity — check layers non-empty.
  CHECK(hasLayer(sc, "map/soundings-pits", Kind::Points));
  CHECK(hasLayer(sc, "map/soundings-banks", Kind::Points));
}

// UPSCALE PHASE (emitUpscaleScene): adds geomorph/thalweg surfaces + soundings/edges + landmarks.
LL_TEST(probe_upscale_scene_adds_geomorph)
{
  const TruthField truth = sampleSeabed(SeabedParams{}, GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0});
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0}).mesh;
  SceneProbe sp;
  emitUpscaleScene(mesh, leadline::classifyChart(mesh.tin, mesh.chart), truth, sp);
  const DebugScene &sc = sp.scene();

  bool geo = false, thal = false;
  for (const Surface &s : sc.surfaces)
  {
    geo = geo || s.name == "surface/geomorph (lab)";
    thal = thal || s.name == "surface/thalweg (lab)";
  }
  CHECK(geo);
  CHECK(thal);
  CHECK(hasLayer(sc, "TIN/edges", Kind::Line)); // CDT edges — in upscale phase
  REQUIRE(!sc.landmarks.empty());
  bool deepest = false, thalweg = false;
  for (const Landmark &l : sc.landmarks)
  {
    deepest = deepest || l.name == "deepest";
    thalweg = thalweg || l.name.rfind("thalweg", 0) == 0;
  }
  CHECK(deepest);
  CHECK(thalweg);
}

// Export probe_scene.js deterministic and contains contract keys + auto-layer geomorph.
LL_TEST(probe_json_export_deterministic)
{
  const TruthField truth = sampleSeabed(SeabedParams{}, GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0});
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0}).mesh;
  SceneProbe sp;
  const ViewerData d = buildViewerData(mesh, leadline::classifyChart(mesh.tin, mesh.chart), truth, {4, 2}, sp);
  CHECK(!d.surface.empty());

  const std::string pathA = lltest::scratchPath("probe_scene_a.tmp");
  const std::string pathB = lltest::scratchPath("probe_scene_b.tmp");
  writeProbeJs(sp.scene(), pathA);
  const std::string a = slurp(pathA);
  writeProbeJs(sp.scene(), pathB);
  CHECK(a == slurp(pathB)); // re-export byte-identical

  for (const char *key : {"LEADLINE_PROBE", "\"bbox\"", "\"stages\"", "\"landmarks\"", "\"layers\"", "\"surfaces\"",
                          "\"z\"", "surface/naive", "map/contours", "\"kind\":\"points\"", "\"kind\":\"line\""})
  {
    CHECK(a.find(key) != std::string::npos);
  }
}

LL_TEST(probe_json_serializes_vertex_confidence)
{
  SceneProbe probe;
  Surface s;
  s.name = "surface/confidence-test";
  s.verts = {{0, 0}, {1, 0}, {0, 1}};
  s.tris = {{0, 1, 2}};
  s.z = {10, 11, 12};
  s.confidence = {1.0, 0.8, 0.4};
  s.support = {1.0, 0.75, 0.125};
  s.supportMidpoints = {{0, 1, 0.5}, {1, 3, 0.25}};
  s.evidence = {2, 1, 0};
  s.faceConfidence = {0.25};
  s.faceEvidence = {0};
  probe.addSurface(s);
  std::ostringstream out;
  writeProbeJson(probe.scene(), out);
  const std::string js = out.str();
  CHECK(js.find("\"_CONFIDENCE\"") != std::string::npos);
  CHECK(js.find("0.4") != std::string::npos);
  CHECK(js.find("\"_SUPPORT\":[1,0.75,0.125]") != std::string::npos);
  CHECK(js.find("\"_SUPPORT_MIDPOINTS\":[[0,1,0.5],[1,3,0.25]]") != std::string::npos);
  CHECK(js.find("\"_EVIDENCE\":[2,1,0]") != std::string::npos);
  CHECK(js.find("\"_FACE_CONFIDENCE\":[0.25]") != std::string::npos);
  CHECK(js.find("\"_FACE_EVIDENCE\":[0]") != std::string::npos);
}

// A second layer replaces the first one, on vertices and on faces (#257).
LL_TEST(probe_set_confidence_twice_keeps_one_value_per_vertex_and_face)
{
  leadline::ConfidenceLayer layer;
  layer.vertices.assign(3, {0.9, leadline::EvidenceClass::Measured, 0.7});
  layer.faces.assign(1, {0.5, leadline::EvidenceClass::Bounded});
  leadline::Surface surface;
  leadline::setConfidence(surface, layer);
  layer.faces[0] = {0.1, leadline::EvidenceClass::Assumed};
  leadline::setConfidence(surface, layer);
  CHECK(surface.confidence.size() == 3);
  CHECK(surface.evidence.size() == 3);
  CHECK(surface.support == std::vector<double>(3, 0.7));
  REQUIRE(surface.faceConfidence.size() == 1);
  REQUIRE(surface.faceEvidence.size() == 1);
  CHECK(surface.faceConfidence[0] == 0.1);
  CHECK(surface.faceEvidence[0] == 0.0);
}
