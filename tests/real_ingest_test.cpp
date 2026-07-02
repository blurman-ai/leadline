#include <cstddef>

#include "chart.h"
#include "quantizer.h"
#include "test_harness.h"
#include "test_scratch.h"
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

// Real public data (EMODnet, Norwegian trench) goes through SAME pipeline as
// synthetic: read grid -> contours/soundings/DEPARE -> round-trip originals exactly.
LL_TEST(real_emodnet_grid_runs_pipeline_and_roundtrips)
{
  const TruthField field = TruthField::readText(LEADLINE_FIXTURES_DIR "/real/trench_80.grid");
  REQUIRE(field.nx() == 80);
  REQUIRE(field.ny() == 80);

  const Quantizer quant(100.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.levels = {150.0, 200.0, 250.0}; // in trench range 144..286 m
  opts.depareZmin = 150.0;
  opts.depareZmax = 250.0;
  opts.soundingStep = 8;
  const SparseChart chart = buildSparseChart(field, quant, opts);

  std::size_t segs = 0;
  for (const auto &c : chart.contours)
  {
    segs += c.segments.size();
  }
  CHECK(segs > 0); // real slope has isobaths
  CHECK(!chart.soundings.empty());

  const std::string path = lltest::scratchPath("real_roundtrip.tmp");
  writeChart(chart, path);
  const SparseChart back = readChart(path);
  REQUIRE(back.soundings.size() == chart.soundings.size());
  for (std::size_t k = 0; k < chart.soundings.size(); ++k)
  {
    CHECK(back.soundings[k].pos == chart.soundings[k].pos);     // position exact
    CHECK(back.soundings[k].depth == chart.soundings[k].depth); // depth exact
  }
}

// Real chart from NOAA ENC (S-57): objects DEPCNT/SOUNDG/DEPARE read by our C++ and
// round-trip of originals exact (fixture — tiny subset US5NY1CM, New York Harbor).
LL_TEST(real_enc_s57_chart_reads_and_roundtrips)
{
  const SparseChart c = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  REQUIRE(!c.contours.empty());  // real DEPCNT
  REQUIRE(!c.soundings.empty()); // real SOUNDG
  REQUIRE(!c.depare.empty());    // real DEPARE

  const std::string path = lltest::scratchPath("enc_roundtrip.tmp");
  writeChart(c, path);
  const SparseChart back = readChart(path);
  REQUIRE(back.contours.size() == c.contours.size());
  REQUIRE(back.soundings.size() == c.soundings.size());
  CHECK(back.depare.size() == c.depare.size());
  for (std::size_t k = 0; k < c.soundings.size(); ++k)
  {
    CHECK(back.soundings[k].pos == c.soundings[k].pos);
    CHECK(back.soundings[k].depth == c.soundings[k].depth);
  }
}
