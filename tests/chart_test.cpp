#include <cstddef>

#include "chart.h"
#include "grid.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "test_harness.h"
#include "truth_field.h"

using leadline::buildSparseChart;
using leadline::ChartBuildOptions;
using leadline::GridSpec;
using leadline::Quantizer;
using leadline::readChart;
using leadline::sampleSeabed;
using leadline::SeabedParams;
using leadline::SparseChart;
using leadline::TruthField;
using leadline::writeChart;

namespace
{

SparseChart makeChart()
{
  const SeabedParams params;
  const TruthField field = sampleSeabed(params, GridSpec{61, 61, 0.0, 0.0, 16.0, 16.0});
  const Quantizer quant(1000.0, 0.0, 0.0);
  SparseChart chart = buildSparseChart(field, quant, ChartBuildOptions{});
  chart.walls.push_back(leadline::buildWall(params, quant));
  return chart;
}

} // namespace

LL_TEST(chart_has_contours_soundings_depare_wall)
{
  const SparseChart c = makeChart();
  CHECK(c.contours.size() == 3); // уровни 10, 15, 20
  CHECK(!c.soundings.empty());
  REQUIRE(c.depare.size() == 1);
  CHECK(c.depare.front().zmin == 10.0);
  CHECK(c.depare.front().zmax == 20.0);
  REQUIRE(c.walls.size() == 1);
  CHECK(c.walls.front().line.size() >= 2); // стена = плотная полилиния причала (>=2 точки)
}

namespace
{

bool withinGrid(const leadline::Point &p)
{
  return p.x >= -leadline::kGridMax && p.x <= leadline::kGridMax && p.y >= -leadline::kGridMax &&
         p.y <= leadline::kGridMax;
}

} // namespace

// Инвариант: все вершины чарта лежат в рабочем диапазоне сетки (предикаты остаются точными).
LL_TEST(chart_vertices_within_grid_bounds)
{
  const SparseChart c = makeChart();
  for (const auto &cont : c.contours)
  {
    for (const auto &s : cont.segments)
    {
      CHECK(withinGrid(s.a));
      CHECK(withinGrid(s.b));
    }
  }
  for (const auto &s : c.soundings)
  {
    CHECK(withinGrid(s.pos));
  }
  for (const auto &w : c.walls)
  {
    for (const auto &p : w.line)
    {
      CHECK(withinGrid(p));
    }
  }
}

// Инвариант originals-preserved: запись -> чтение восстанавливает оригиналы ТОЧНО (zero deviation).
LL_TEST(chart_roundtrip_preserves_originals_exactly)
{
  const SparseChart a = makeChart();
  writeChart(a, "chart_roundtrip.tmp");
  const SparseChart b = readChart("chart_roundtrip.tmp");

  REQUIRE(a.contours.size() == b.contours.size());
  for (std::size_t i = 0; i < a.contours.size(); ++i)
  {
    CHECK(a.contours[i].level == b.contours[i].level);
    REQUIRE(a.contours[i].segments.size() == b.contours[i].segments.size());
    for (std::size_t k = 0; k < a.contours[i].segments.size(); ++k)
    {
      CHECK(a.contours[i].segments[k].a == b.contours[i].segments[k].a);
      CHECK(a.contours[i].segments[k].b == b.contours[i].segments[k].b);
    }
  }

  REQUIRE(a.soundings.size() == b.soundings.size());
  for (std::size_t k = 0; k < a.soundings.size(); ++k)
  {
    CHECK(a.soundings[k].pos == b.soundings[k].pos);     // позиция точно
    CHECK(a.soundings[k].depth == b.soundings[k].depth); // глубина точно (precision 17)
  }

  REQUIRE(b.walls.size() == 1);
  CHECK(a.walls.front().line.front() == b.walls.front().line.front());
  CHECK(a.walls.front().line.back() == b.walls.front().line.back());
}
