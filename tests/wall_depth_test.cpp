#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "point.h"
#include "test_harness.h"

using leadline::buildDcel;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::ConstrainedTriangulation;
using leadline::Dcel;
using leadline::delaunayConstrained;
using leadline::Point;
using leadline::resolveWallNodeDepth;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::Wall;

namespace
{

// Сетка соундингов 5x5 (глубина 10+i) + вертикальная стена x=250. У узлов стены глубины нет
// (заглушка 0) -> resolveWallNodeDepth должен взять глубину ближайшего соундинга (10..14).
SparseChart wallChart()
{
  SparseChart c;
  for (int j = 0; j < 5; ++j)
  {
    for (int i = 0; i < 5; ++i)
    {
      c.soundings.push_back(Sounding{Point{i * 100, j * 100}, 10.0 + i});
    }
  }
  c.walls = {Wall{{Point{250, 50}, Point{250, 350}}}};
  return c;
}

CdtInput resolvedInput()
{
  CdtInput in = cdtInputFromChart(wallChart());
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  const Dcel d = buildDcel(ct);
  resolveWallNodeDepth(d, in);
  return in;
}

} // namespace

// «Зубы»: до фикса узлы стены = 0 (шип), после — реальная глубина соседа; не-стенные не тронуты.
LL_TEST(wall_depth_fix_kills_zero_spike)
{
  CdtInput in = cdtInputFromChart(wallChart());
  int wallIdx = -1;
  for (std::size_t i = 0; i < in.wallNode.size(); ++i)
  {
    if (in.wallNode[i])
    {
      wallIdx = static_cast<int>(i);
      break;
    }
  }
  REQUIRE(wallIdx >= 0);
  CHECK(in.depth[static_cast<std::size_t>(wallIdx)] == 0.0); // заглушка до фикса

  const std::vector<double> before = in.depth;
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);

  for (std::size_t i = 0; i < in.wallNode.size(); ++i)
  {
    if (in.wallNode[i])
    {
      CHECK(in.depth[i] != 0.0);                         // шип убит
      CHECK(in.depth[i] >= 10.0 && in.depth[i] <= 14.0); // глубина реального соундинга
    }
    else
    {
      CHECK(in.depth[i] == before[i]); // не-стенные не изменены
    }
  }
}

// Детерминизм: два прогона дают идентичные глубины.
LL_TEST(wall_depth_is_deterministic)
{
  const CdtInput a = resolvedInput();
  const CdtInput b = resolvedInput();
  REQUIRE(a.depth.size() == b.depth.size());
  for (std::size_t i = 0; i < a.depth.size(); ++i)
  {
    CHECK(a.depth[i] == b.depth[i]);
  }
}
