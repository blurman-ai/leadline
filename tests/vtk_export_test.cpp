#include <cmath>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <utility>

#include "export/viewer_data.h"
#include "export/vtk_export.h"
#include "geomorph/chart_forms.h"
#include "seabed.h"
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
using leadline::ViewerVertex;
using leadline::writeVtkBundle;

namespace
{

ViewerData smallData()
{
  const GridSpec spec{81, 81, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(leadline::SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  return buildViewerData(mesh, leadline::classifyChart(mesh.tin, mesh.chart), truth, {2, 2});
}

std::string readFile(const std::string &path)
{
  std::ifstream in(path);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

long headerCount(const std::string &content, const std::string &key)
{
  std::istringstream in(content);
  std::string line;
  while (std::getline(in, line))
  {
    if (line.rfind(key, 0) == 0)
    {
      std::istringstream ls(line);
      std::string k;
      long n = -1;
      ls >> k >> n;
      return n;
    }
  }
  return -1;
}

} // namespace

// Toggle z_naive<->z_geomorph must be "live": surfaces diverge in face interior.
LL_TEST(vtk_live_toggle)
{
  const ViewerData d = smallData();
  REQUIRE(!d.surface.empty());
  double maxDiff = 0.0;
  for (const ViewerVertex &v : d.surface)
  {
    maxDiff = std::max(maxDiff, std::fabs(v.zNaive - v.zGeo));
  }
  CHECK(maxDiff > 1e-3); // else display-refine skipped — toggle dead
}

// CONSISTENCY: at ORIGINAL nodes (soundings/contours) both surfaces equal. WALL nodes — not
// originals: vertical fault (054) gives them two z, zNaive!=zGeo there legitimate — exclude them and
// check discontinuity is actually connected (at least one wall-node zGeo differs from naive).
LL_TEST(vtk_consistency_at_nodes)
{
  const ViewerData d = smallData();
  using Key = std::pair<long long, long long>;
  const auto key = [](double x, double y) { return Key{std::llround(x * 1e6), std::llround(y * 1e6)}; };
  std::set<Key> wall;
  for (const leadline::ViewerEdge &e : d.edges)
  {
    if (e.type == 2)
    {
      wall.insert(key(d.tinNodes[static_cast<std::size_t>(e.a)][0], d.tinNodes[static_cast<std::size_t>(e.a)][1]));
      wall.insert(key(d.tinNodes[static_cast<std::size_t>(e.b)][0], d.tinNodes[static_cast<std::size_t>(e.b)][1]));
    }
  }
  REQUIRE(!wall.empty()); // fixture has wall
  std::set<Key> nodes;
  for (const leadline::ViewerPt &p : d.tinNodes)
  {
    const Key k = key(p[0], p[1]);
    if (wall.count(k) == 0)
    {
      nodes.insert(k);
    }
  }
  int matched = 0;
  bool faultLive = false;
  for (const ViewerVertex &v : d.surface)
  {
    const Key k = key(v.x, v.y);
    if (nodes.count(k) != 0)
    {
      ++matched;
      CHECK(std::fabs(v.zNaive - v.zGeo) < 1e-6); // original reproduced by both surfaces
    }
    if (wall.count(k) != 0 && std::fabs(v.zNaive - v.zGeo) > 0.05)
    {
      faultLive = true; // at wall geomorph holds side-dependent depth, naive blurred
    }
  }
  CHECK(matched > 0);
  CHECK(faultLive);
}

// .vtk headers consistent with data; re-write byte-identical (determinism).
LL_TEST(vtk_counts_and_determinism)
{
  const ViewerData d = smallData();
  const std::string dir = lltest::scratchDir("vtk");
  writeVtkBundle(d, dir);
  const std::string surf1 = readFile(dir + "/tin_surface.vtk");
  const std::string sparse1 = readFile(dir + "/sparse.vtk");
  CHECK(headerCount(surf1, "POINTS") == static_cast<long>(d.surface.size()));
  CHECK(headerCount(surf1, "CELLS") == static_cast<long>(d.tris.size()));
  CHECK(headerCount(readFile(dir + "/tin_edges.vtk"), "LINES") == static_cast<long>(d.edges.size()));

  writeVtkBundle(d, dir);
  CHECK(readFile(dir + "/tin_surface.vtk") == surf1);
  CHECK(readFile(dir + "/sparse.vtk") == sparse1);
}

LL_TEST(vtk_sparse_marks_restored_contour_separately)
{
  ViewerData d;
  d.soundings.push_back({0.0, 0.0, 7.0});
  d.contours.push_back({10.0, 0.0, 20.0, 0.0, 5.0, false});
  d.contours.push_back({10.0, 10.0, 20.0, 10.0, 5.0, true});
  d.walls.push_back({leadline::ViewerPt{0.0, 10.0}, leadline::ViewerPt{0.0, 20.0}});
  const std::string dir = lltest::scratchDir("vtk-restored");
  writeVtkBundle(d, dir);
  const std::string sparse = readFile(dir + "/sparse.vtk");
  const std::size_t at = sparse.find("SCALARS feature int 1\nLOOKUP_TABLE default\n");
  REQUIRE(at != std::string::npos);
  std::istringstream tail(sparse.substr(at + std::string("SCALARS feature int 1\nLOOKUP_TABLE default\n").size()));
  std::vector<int> features;
  int feature = -1;
  while (tail >> feature)
  {
    features.push_back(feature);
  }
  REQUIRE(features.size() == 4);
  CHECK(features[0] == 0);
  CHECK(features[1] == 1);
  CHECK(features[2] == 3);
  CHECK(features[3] == 2);
}

// Per-face slope/aspect go as CELL_DATA parallel to tris; aspect — compass [0,360) or -1 (flat),
// slope — non-negative angle. This is input layer for 054/025 and its visibility in viewer (024 / 053-1).

LL_TEST(vtk_surface_slope_aspect_cell_data)
{
  const ViewerData d = smallData();
  REQUIRE(d.triSlopeDeg.size() == d.tris.size());
  REQUIRE(d.triAspectDeg.size() == d.tris.size());
  for (std::size_t i = 0; i < d.tris.size(); ++i)
  {
    CHECK(d.triSlopeDeg[i] >= 0.0);
    const double a = d.triAspectDeg[i];
    CHECK(a == -1.0 || (a >= 0.0 && a < 360.0));
  }
  const std::string dir = lltest::scratchDir("vtk");
  writeVtkBundle(d, dir);
  const std::string surf = readFile(dir + "/tin_surface.vtk");
  CHECK(surf.find("SCALARS slope_deg double") != std::string::npos);
  CHECK(surf.find("SCALARS aspect_deg double") != std::string::npos);
  CHECK(headerCount(surf, "CELL_DATA") == static_cast<long>(d.tris.size()));
}

// #257: the confidence and its class once per vertex and once per face, the number of a face in the third of its class.
LL_TEST(vtk_confidence_and_class_per_vertex_and_per_face)
{
  const ViewerData d = smallData();
  REQUIRE(d.triConfidence.size() == d.tris.size());
  REQUIRE(d.triEvidence.size() == d.tris.size());
  for (std::size_t i = 0; i < d.tris.size(); ++i)
  {
    CHECK(static_cast<int>(d.triEvidence[i]) == std::min(2, static_cast<int>(d.triConfidence[i] * 3.0)));
  }
  const std::string dir = lltest::scratchDir("vtk");
  writeVtkBundle(d, dir);
  const std::string surf = readFile(dir + "/tin_surface.vtk");
  const std::size_t cells = surf.find("CELL_DATA");
  for (const std::string name : {"SCALARS confidence double", "SCALARS evidence double"})
  {
    CHECK(surf.find(name) < cells);
    CHECK(surf.find(name, cells) != std::string::npos);
  }
}
