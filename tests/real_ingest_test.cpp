#include <cstddef>
#include <cstdio>

#include "cdt_input.h"
#include "chart_ops.h"
#include "chart_reader.h"
#include "chart_writer.h"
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

// #192 real-data contract: COALNE vertices assemble exactly at depth 0, and SLCONS quay vertices use
// their encoded top height (defaulted to 3 m in this cell because HEIGHT/VERLEN are absent). This checks
// the real ENC bytes semantically instead of inferring success from a rendered surface.
LL_TEST(real_enc_wall_types_resolve_coastline_zero_and_quay_height)
{
  const SparseChart chart = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_wall_sub.chart");
  REQUIRE(!chart.walls.empty());
  const leadline::CdtInput input = leadline::cdtInputFromChart(chart);

  int coastlineNodes = 0;
  int nonzeroCoastlineNodes = 0;
  int quayNodes = 0;
  int wrongQuayNodes = 0;
  for (const leadline::Wall &wall : chart.walls)
  {
    const double expected = wall.type == leadline::WallType::Quay ? -wall.drySideHeightM : 0.0;
    for (const leadline::Point &p : wall.line)
    {
      bool foundWallNode = false;
      for (std::size_t i = 0; i < input.nodes.size(); ++i)
      {
        if (input.nodes[i] == p && input.wallNode[i])
        {
          foundWallNode = true;
          if (wall.type == leadline::WallType::Coastline)
          {
            ++coastlineNodes;
            nonzeroCoastlineNodes += input.depth[i] == 0.0 ? 0 : 1;
          }
          else
          {
            ++quayNodes;
            wrongQuayNodes += input.depth[i] == expected ? 0 : 1;
          }
          break;
        }
      }
      CHECK(foundWallNode);
    }
  }
  std::printf("real ENC coastline nonzero wall nodes: %d/%d; wrong quay nodes: %d/%d\n", nonzeroCoastlineNodes,
              coastlineNodes, wrongQuayNodes, quayNodes);
  CHECK(coastlineNodes > 0);
  CHECK(quayNodes > 0);
  CHECK(nonzeroCoastlineNodes == 0);
  CHECK(wrongQuayNodes == 0);
}
