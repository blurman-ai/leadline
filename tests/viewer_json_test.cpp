#include <fstream>
#include <sstream>
#include <string>

#include "export/viewer_data.h"
#include "export/viewer_json.h"
#include "seabed.h"
#include "seabed_fixture.h"
#include "stage4.h"
#include "test_harness.h"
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

// JSON-обёртка содержит все слои; повторная запись байт-идентична (детерминизм).
LL_TEST(viewer_js_fields_and_determinism)
{
  const TruthField truth = sampleSeabed(leadline::SeabedParams{}, kSpec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(kSpec).mesh;
  const ViewerData d = buildViewerData(mesh, truth, {2, 2});
  REQUIRE(!d.surface.empty() && !d.tris.empty());
  writeViewerJs(d, "viewer_js.tmp");
  const std::string js = slurp("viewer_js.tmp");
  for (const char *key : {"LEADLINE_VIEWER_DATA", "z_naive", "z_geomorph", "confidence", "slope_deg", "aspect_deg",
                          "tin_edges", "tin_nodes", "sparse", "truth", "advisory reconstruction"})
  {
    CHECK(has(js, key));
  }
  writeViewerJs(d, "viewer_js.tmp");
  CHECK(slurp("viewer_js.tmp") == js);
}

// Golden-сечение через продакшн contourLevel: непусто для уровня внутри диапазона, детерминировано,
// и присутствуют обе поверхности (naive и geomorph).
LL_TEST(viewer_golden_determinism)
{
  const TruthField truth = sampleSeabed(leadline::SeabedParams{}, kSpec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(kSpec).mesh;
  const ViewerData d = buildViewerData(mesh, truth, {2, 2});
  writeSectionGolden(mesh, d, {12.0, 13.0}, "golden.tmp");
  const std::string g = slurp("golden.tmp");
  CHECK(!g.empty());
  CHECK(has(g, "naive "));
  CHECK(has(g, "geomorph "));
  writeSectionGolden(mesh, d, {12.0, 13.0}, "golden.tmp");
  CHECK(slurp("golden.tmp") == g);
}
