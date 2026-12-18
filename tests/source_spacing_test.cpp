#include <memory>

#include "chart.h"
#include "chart_curve.h"
#include "interpolate/source_spacing.h"
#include "test_harness.h"

using leadline::buildSourceSpacing;
using leadline::curveSourceIsobaths;
using leadline::Point;
using leadline::Sounding;
using leadline::SourceSpacing;
using leadline::SparseChart;

namespace
{

// Soundings on a 50 m grid in the west (x < 1000, "shallow, dense") and a 500 m grid in the east.
SparseChart twoDensityChart()
{
  SparseChart chart;
  for (int i = 0; i < 20; ++i)
  {
    for (int j = 0; j < 20; ++j)
    {
      chart.soundings.push_back(Sounding{Point{i * 50, j * 50}, 5.0});
    }
  }
  for (int i = 2; i < 10; ++i)
  {
    for (int j = 0; j < 3; ++j)
    {
      chart.soundings.push_back(Sounding{Point{i * 500, j * 500}, 50.0});
    }
  }
  return chart;
}

} // namespace

LL_TEST(source_spacing_is_local_not_one_number_per_chart)
{
  const std::shared_ptr<const SourceSpacing> sp = buildSourceSpacing(twoDensityChart());
  const double dense = sp->atM(Point{400, 400});
  const double sparse = sp->atM(Point{3700, 600});
  CHECK(dense > 40.0 && dense < 80.0);
  CHECK(sparse > 400.0 && sparse < 800.0);
}

LL_TEST(source_spacing_frozen_on_the_chart_is_not_remeasured)
{
  SparseChart chart = twoDensityChart();
  const std::shared_ptr<const SourceSpacing> frozen = buildSourceSpacing(chart);
  chart.sourceSpacing = frozen;
  chart.soundings.push_back(Sounding{Point{3725, 625}, 50.0}); // a pass adds a vertex after freezing
  CHECK(buildSourceSpacing(chart) == frozen);
  const std::shared_ptr<const SourceSpacing> other = buildSourceSpacing(SparseChart{});
  CHECK(&leadline::scaleInput(chart, other->input()) == &frozen->input());
  CHECK(&leadline::scaleInput(SparseChart{}, other->input()) == &other->input());
}
