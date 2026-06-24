// 095 — synthetic chart как честный картографический sparse input. Инварианты НОВОЙ постановки:
// чарт несёт картографические отметки (ямы/банки/тальвег) + кромочную опору триангуляции, а НЕ
// регулярную DEM-сетку (иначе наив частично видит truth, JOURNEY §58). Печать чисел в stderr —
// заодно baseline-отчёт для задачи 096.
#include <cmath>
#include <cstddef>
#include <cstdio>

#include "seabed.h"
#include "stage4.h"
#include "test_harness.h"
#include "truth_field.h"
#include "validate/error_metrics.h"

using namespace leadline;

namespace
{

constexpr int kN = 401;
constexpr double kD = 2.5;
constexpr double kHi = (kN - 1) * kD; // мировой экстент 0..1000 (как в headline_gate)
constexpr int kSoundingStep = 10;     // buildStage4Mesh::soundingStep

Stage4Mesh scene()
{
  const TruthField truth = sampleSeabed(SeabedParams{}, GridSpec{kN, kN, 0.0, 0.0, kD, kD});
  return buildStage4Mesh(truth);
}

bool onNeatline(double wx, double wy)
{
  return std::fabs(wx) < 1.0 || std::fabs(wx - kHi) < 1.0 || std::fabs(wy) < 1.0 || std::fabs(wy - kHi) < 1.0;
}

} // namespace

// Чарт несёт ОБА типа точек: картографические наблюдения и кромочную опору триангуляции.
LL_TEST(cartographic_chart_carries_both_sounding_roles)
{
  const Stage4Mesh m = scene();
  int carto = 0;
  int support = 0;
  for (const Sounding &s : m.chart.soundings)
  {
    (s.role == SoundingRole::NeatlineSupport ? support : carto)++;
  }
  std::fprintf(stderr, "  095 roles: cartographic=%d neatline-support=%d total=%zu\n", carto, support,
               m.chart.soundings.size());
  CHECK(carto > 0);
  CHECK(support > 0);
}

// Семантика ролей: support лежит на кромке поля (опора открытой триангуляции), картографические — внутри.
LL_TEST(neatline_support_on_boundary_cartographic_in_interior)
{
  const Stage4Mesh m = scene();
  for (const Sounding &s : m.chart.soundings)
  {
    const double wx = m.quant.toWorldX(s.pos.x);
    const double wy = m.quant.toWorldY(s.pos.y);
    if (s.role == SoundingRole::NeatlineSupport)
    {
      CHECK(onNeatline(wx, wy)); // опора — только по кромке
    }
    else
    {
      CHECK(!onNeatline(wx, wy)); // наблюдение — строго внутри
    }
  }
}

// Картографические соундинги покрывают и канал, и фон вне канала (классификатор регионов проекта).
LL_TEST(cartographic_soundings_cover_channel_and_outside)
{
  const Stage4Mesh m = scene();
  const SeabedParams p;
  int inChannel = 0;
  int outside = 0;
  for (const Sounding &s : m.chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    const double wx = m.quant.toWorldX(s.pos.x);
    const double wy = m.quant.toWorldY(s.pos.y);
    (regionOf(p, wx, wy) == Region::Channel ? inChannel : outside)++;
  }
  std::fprintf(stderr, "  095 cartographic: channel=%d outside=%d\n", inChannel, outside);
  CHECK(inChannel > 0);
  CHECK(outside > 0);
}

// Картографические отметки сидят на реальном рельефе (мели и ямы), не на ровном фоне:
// разброс глубин >= интервала изобат (5 м) -> есть и банка, и яма/канал.
LL_TEST(cartographic_soundings_span_relief)
{
  const Stage4Mesh m = scene();
  double lo = 1e18;
  double hi = -1e18;
  for (const Sounding &s : m.chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    lo = std::min(lo, s.depth);
    hi = std::max(hi, s.depth);
  }
  std::fprintf(stderr, "  095 cartographic depth span: [%.2f .. %.2f] = %.2f m\n", lo, hi, hi - lo);
  CHECK(hi - lo >= 5.0);
}

// НЕ регулярная DEM-сетка: картографических соундингов кардинально меньше, чем дал бы регулярный
// сэмпл с тем же шагом (корень дефекта §58 — наив переставал быть честным baseline).
LL_TEST(cartographic_soundings_are_not_a_regular_grid)
{
  const Stage4Mesh m = scene();
  int carto = 0;
  for (const Sounding &s : m.chart.soundings)
  {
    carto += (s.role == SoundingRole::Cartographic) ? 1 : 0;
  }
  const int regular = (kN / kSoundingStep) * (kN / kSoundingStep); // что дал бы регулярный сэмпл
  std::fprintf(stderr, "  095 not-a-grid: cartographic=%d vs regular-grid=%d\n", carto, regular);
  CHECK(carto * 4 < regular);
}

// 094/095: 5 м изобата у причала не СОВПАДАЕТ со стеной — контур и стена остаются разными объектами
// (ни одна вершина 5 м контура не лежит точно на вершине стены).
LL_TEST(five_meter_isobath_not_coincident_with_wall)
{
  const Stage4Mesh m = scene();
  REQUIRE(!m.chart.walls.empty());
  int fiveMeterSegs = 0;
  int coincident = 0;
  for (const Contour &c : m.chart.contours)
  {
    if (std::fabs(c.level - 5.0) > 1e-9)
    {
      continue;
    }
    for (const Segment &s : c.segments)
    {
      ++fiveMeterSegs;
      for (const Wall &w : m.chart.walls)
      {
        for (const Point &wp : w.line)
        {
          coincident += (s.a == wp || s.b == wp) ? 1 : 0;
        }
      }
    }
  }
  std::fprintf(stderr, "  095 5m-isobath: segs=%d coincident-with-wall-vertex=%d\n", fiveMeterSegs, coincident);
  REQUIRE(fiveMeterSegs > 0);
  CHECK(coincident == 0);
}
