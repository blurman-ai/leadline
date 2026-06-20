#include <algorithm>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "contour_tin.h"
#include "dcel.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"

using leadline::buildDcel;
using leadline::buildSparseChart;
using leadline::buildTinField;
using leadline::buildWall;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::ChartBuildOptions;
using leadline::ConstrainedTriangulation;
using leadline::contourLevels;
using leadline::delaunayConstrained;
using leadline::faceDepths;
using leadline::GridSpec;
using leadline::IsoLevel;
using leadline::IsoSeg;
using leadline::Quantizer;
using leadline::SeabedParams;
using leadline::SparseChart;
using leadline::TinField;
using leadline::TruthField;

namespace
{

// Аналитический чарт через ТОТ ЖЕ конвейер, что и команда stage1 (коэффициенты те же; сетка
// поменьше ради скорости теста). Источник-уровни {10,15,20}, есть стена.
SparseChart analyticChart()
{
  const SeabedParams params;
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = leadline::sampleSeabed(params, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts; // levels {10,15,20}, depare 10..20
  opts.soundingStep = 8;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(params, quant));
  return chart;
}

// Полный путь Стадии 3 до плотных изобат строго МЕЖДУ источник-уровнями.
struct Densified
{
  TinField tin;
  std::vector<IsoLevel> isos;
};

Densified densify(const SparseChart &chart)
{
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  const std::vector<double> levels = {11.0, 12.0, 13.0, 14.0, 16.0, 17.0, 18.0, 19.0};
  std::vector<IsoLevel> isos = contourLevels(tin, levels);
  return Densified{std::move(tin), std::move(isos)};
}

int bracketViolations(const TinField &tin, const std::vector<IsoLevel> &isos)
{
  int bad = 0;
  for (const IsoLevel &lv : isos)
  {
    for (const IsoSeg &s : lv.segs)
    {
      const std::array<double, 3> z = faceDepths(tin, s.face);
      const double lo = std::min({z[0], z[1], z[2]});
      const double hi = std::max({z[0], z[1], z[2]});
      if (lv.level < lo || lv.level > hi) // грань-источник не охватывает уровень
      {
        ++bad;
      }
    }
  }
  return bad;
}

std::size_t totalSegs(const std::vector<IsoLevel> &isos)
{
  std::size_t n = 0;
  for (const IsoLevel &lv : isos)
  {
    n += lv.segs.size();
  }
  return n;
}

bool sameIso(const std::vector<IsoLevel> &a, const std::vector<IsoLevel> &b)
{
  if (a.size() != b.size())
  {
    return false;
  }
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    if (a[i].segs.size() != b[i].segs.size())
    {
      return false;
    }
    for (std::size_t j = 0; j < a[i].segs.size(); ++j)
    {
      const IsoSeg &p = a[i].segs[j];
      const IsoSeg &q = b[i].segs[j];
      if (p.ax != q.ax || p.ay != q.ay || p.bx != q.bx || p.by != q.by || p.face != q.face)
      {
        return false;
      }
    }
  }
  return true;
}

} // namespace

// Bracket (консистентность среза): каждый densify-сегмент уровня L лежит на грани, чей диапазон
// угловых глубин содержит L. Плюс изобаты действительно эмитятся (не молчаливо пусто).
LL_TEST(stage3_bracket_no_violations)
{
  const Densified d = densify(analyticChart());
  CHECK(bracketViolations(d.tin, d.isos) == 0);
  CHECK(totalSegs(d.isos) > 0); // на промежуточных уровнях изобаты есть
}

// Детерминизм: тот же чарт -> байт-идентичные изобаты.
LL_TEST(stage3_densify_is_deterministic)
{
  const SparseChart chart = analyticChart();
  const Densified a = densify(chart);
  const Densified b = densify(chart);
  CHECK(sameIso(a.isos, b.isos));
}

// Consistency: оригиналы воспроизведены точно (вершины TIN == входные узлы, по порядку).
LL_TEST(stage3_originals_exact)
{
  const SparseChart chart = analyticChart();
  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  REQUIRE(ct.mesh.vertices.size() == in.nodes.size());
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    CHECK(ct.mesh.vertices[i] == in.nodes[i]);
  }
}
