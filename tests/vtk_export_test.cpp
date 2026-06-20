#include <cmath>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <utility>

#include "export/viewer_data.h"
#include "export/vtk_export.h"
#include "seabed.h"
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
using leadline::ViewerVertex;
using leadline::writeVtkBundle;

namespace
{

ViewerData smallData()
{
  const GridSpec spec{81, 81, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(leadline::SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  return buildViewerData(mesh, truth, 2, 2);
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

// Тумблер z_naive<->z_geomorph обязан быть «живым»: поверхности расходятся в интерьере граней.
LL_TEST(vtk_live_toggle)
{
  const ViewerData d = smallData();
  REQUIRE(!d.surface.empty());
  double maxDiff = 0.0;
  for (const ViewerVertex &v : d.surface)
  {
    maxDiff = std::max(maxDiff, std::fabs(v.zNaive - v.zGeo));
  }
  CHECK(maxDiff > 1e-3); // иначе display-рефайн пропущен — тумблер мёртвый
}

// CONSISTENCY: в исходных узлах (display-вершина совпала с узлом CDT) обе поверхности равны.
LL_TEST(vtk_consistency_at_nodes)
{
  const ViewerData d = smallData();
  std::set<std::pair<long long, long long>> nodes;
  for (const leadline::ViewerPt &p : d.tinNodes)
  {
    nodes.insert({std::llround(p[0] * 1e6), std::llround(p[1] * 1e6)});
  }
  int matched = 0;
  for (const ViewerVertex &v : d.surface)
  {
    const std::pair<long long, long long> key{std::llround(v.x * 1e6), std::llround(v.y * 1e6)};
    if (nodes.count(key) != 0)
    {
      ++matched;
      CHECK(std::fabs(v.zNaive - v.zGeo) < 1e-6);
    }
  }
  CHECK(matched > 0);
}

// Заголовки .vtk согласованы с данными; повторная запись байт-идентична (детерминизм).
LL_TEST(vtk_counts_and_determinism)
{
  const ViewerData d = smallData();
  writeVtkBundle(d, ".");
  const std::string surf1 = readFile("./tin_surface.vtk");
  const std::string sparse1 = readFile("./sparse.vtk");
  CHECK(headerCount(surf1, "POINTS") == static_cast<long>(d.surface.size()));
  CHECK(headerCount(surf1, "CELLS") == static_cast<long>(d.tris.size()));
  CHECK(headerCount(readFile("./tin_edges.vtk"), "LINES") == static_cast<long>(d.edges.size()));

  writeVtkBundle(d, ".");
  CHECK(readFile("./tin_surface.vtk") == surf1);
  CHECK(readFile("./sparse.vtk") == sparse1);
}

// Per-face slope/aspect едут как CELL_DATA параллельно tris; aspect — compass [0,360) или -1 (flat),
// slope — неотрицательный угол. Это слой-вход для 054/025 и его видимость во вьювере (024 / 053-1).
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
  writeVtkBundle(d, ".");
  const std::string surf = readFile("./tin_surface.vtk");
  CHECK(surf.find("SCALARS slope_deg double") != std::string::npos);
  CHECK(surf.find("SCALARS aspect_deg double") != std::string::npos);
  CHECK(headerCount(surf, "CELL_DATA") == static_cast<long>(d.tris.size()));
}
