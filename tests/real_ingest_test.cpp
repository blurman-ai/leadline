#include <cstddef>

#include "chart.h"
#include "quantizer.h"
#include "test_harness.h"
#include "truth_field.h"

#ifndef LEADLINE_FIXTURES_DIR
#define LEADLINE_FIXTURES_DIR "tests/fixtures"
#endif

using leadline::buildSparseChart;
using leadline::ChartBuildOptions;
using leadline::Quantizer;
using leadline::readChart;
using leadline::SparseChart;
using leadline::TruthField;
using leadline::writeChart;

// Реальные публичные данные (EMODnet, Норвежский трог) проходят ТОТ ЖЕ пайплайн, что и
// синтетика: чтение grid -> контуры/соундинги/DEPARE -> round-trip оригиналов точно.
LL_TEST(real_emodnet_grid_runs_pipeline_and_roundtrips)
{
  const TruthField field = TruthField::readText(LEADLINE_FIXTURES_DIR "/real/trench_80.grid");
  REQUIRE(field.nx() == 80);
  REQUIRE(field.ny() == 80);

  const Quantizer quant(100.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.levels = {150.0, 200.0, 250.0}; // в диапазоне трога 144..286 м
  opts.depareZmin = 150.0;
  opts.depareZmax = 250.0;
  opts.soundingStep = 8;
  const SparseChart chart = buildSparseChart(field, quant, opts);

  std::size_t segs = 0;
  for (const auto &c : chart.contours)
  {
    segs += c.segments.size();
  }
  CHECK(segs > 0); // на реальном склоне изобаты есть
  CHECK(!chart.soundings.empty());

  writeChart(chart, "real_roundtrip.tmp");
  const SparseChart back = readChart("real_roundtrip.tmp");
  REQUIRE(back.soundings.size() == chart.soundings.size());
  for (std::size_t k = 0; k < chart.soundings.size(); ++k)
  {
    CHECK(back.soundings[k].pos == chart.soundings[k].pos);     // позиция точно
    CHECK(back.soundings[k].depth == chart.soundings[k].depth); // глубина точно
  }
}

// Реальный чарт из NOAA ENC (S-57): объекты DEPCNT/SOUNDG/DEPARE читаются нашим C++ и
// round-trip оригиналов точен (фикстура — крошечный субсет US5NY1CM, New York Harbor).
LL_TEST(real_enc_s57_chart_reads_and_roundtrips)
{
  const SparseChart c = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  REQUIRE(!c.contours.empty());  // реальные DEPCNT
  REQUIRE(!c.soundings.empty()); // реальные SOUNDG
  REQUIRE(!c.depare.empty());    // реальные DEPARE

  writeChart(c, "enc_roundtrip.tmp");
  const SparseChart back = readChart("enc_roundtrip.tmp");
  REQUIRE(back.contours.size() == c.contours.size());
  REQUIRE(back.soundings.size() == c.soundings.size());
  CHECK(back.depare.size() == c.depare.size());
  for (std::size_t k = 0; k < c.soundings.size(); ++k)
  {
    CHECK(back.soundings[k].pos == c.soundings[k].pos);
    CHECK(back.soundings[k].depth == c.soundings[k].depth);
  }
}
