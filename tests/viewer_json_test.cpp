#include <fstream>
#include <sstream>
#include <string>

#include "export/viewer_data.h"
#include "export/viewer_json.h"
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
