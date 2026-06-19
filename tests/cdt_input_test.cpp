#include <vector>

#include "cdt_input.h"
#include "chart.h"
#include "point.h"
#include "test_harness.h"

using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::Contour;
using leadline::Point;
using leadline::Segment;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::Wall;

namespace
{

// Маленький чарт: 2 соундинга, контур уровня 10 из двух смежных сегментов (общая вершина),
// одна стена-полилиния.
SparseChart tinyChart()
{
  SparseChart chart;
  chart.soundings = {Sounding{Point{0, 50}, 12.0}, Sounding{Point{40, 50}, 18.0}};
  Contour c;
  c.level = 10.0;
  c.segments = {Segment{Point{0, 0}, Point{10, 0}}, Segment{Point{10, 0}, Point{20, 0}}};
  chart.contours = {c};
  chart.walls = {Wall{{Point{5, 5}, Point{5, 15}}}};
  return chart;
}

int countWallConstraints(const CdtInput &in)
{
  int n = 0;
  for (const auto &c : in.constraints)
  {
    if (c.wall)
    {
      ++n;
    }
  }
  return n;
}

} // namespace

// Общая вершина смежных сегментов контура дедуплицируется в один узел.
LL_TEST(cdt_input_dedups_shared_contour_vertex)
{
  const CdtInput in = cdtInputFromChart(tinyChart());
  // 2 соундинга + 3 вершины контура (0,0)(10,0)(20,0) + 2 вершины стены = 7
  CHECK(in.nodes.size() == 7);
  CHECK(in.depth.size() == in.nodes.size());
}

// Контурные сегменты -> обычные ограничения; звено стены -> wall-ограничение.
LL_TEST(cdt_input_flags_walls)
{
  const CdtInput in = cdtInputFromChart(tinyChart());
  CHECK(in.constraints.size() == 3); // 2 контурных + 1 стенное
  CHECK(countWallConstraints(in) == 1);
}

// Глубина узла = уровень контура / значение соундинга.
LL_TEST(cdt_input_carries_node_depth)
{
  const CdtInput in = cdtInputFromChart(tinyChart());
  CHECK(in.depth[0] == 12.0); // первый соундинг
  CHECK(in.depth[2] == 10.0); // первая вершина контура -> уровень 10
}
