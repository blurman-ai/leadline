#include <cmath>

#include "seabed.h"
#include "seabed_sampling.h"
#include "test_harness.h"

using leadline::sampleSeabed;
using leadline::seabedDepth;
using leadline::SeabedParams;
using leadline::TruthField;

LL_TEST(seabed_is_deterministic)
{
  const SeabedParams p;
  CHECK(seabedDepth(p, 123.0, 456.0) == seabedDepth(p, 123.0, 456.0));
}

LL_TEST(seabed_channel_is_deeper_than_flank)
{
  const SeabedParams p;
  const double y = 300.0;
  const double cx = p.channelX0 + p.channelAmp * std::sin(p.channelWave * y);
  CHECK(seabedDepth(p, cx, y) > seabedDepth(p, cx - 200.0, y)); // channel deeper than flank
}

LL_TEST(seabed_bank_is_shallower_than_surroundings)
{
  const SeabedParams p;
  CHECK(seabedDepth(p, p.bankX, p.bankY) < seabedDepth(p, p.bankX + 250.0, p.bankY)); // bank shallower
}

LL_TEST(seabed_wall_is_a_discontinuity)
{
  const SeabedParams p;
  const double y = 0.5 * (p.wallY0 + p.wallY1);
  const double justLeft = seabedDepth(p, p.wallX - 0.001, y);
  const double justRight = seabedDepth(p, p.wallX + 0.001, y);
  CHECK(std::abs(justRight - justLeft) > 0.5 * p.wallStep); // sharp jump at wall
}

LL_TEST(truth_field_samples_match_seabed)
{
  const SeabedParams p;
  const TruthField f = sampleSeabed(p, leadline::GridSpec{11, 13, 0.0, 0.0, 10.0, 10.0});
  CHECK(f.nx() == 11);
  CHECK(f.ny() == 13);
  CHECK(f.at(3, 4) == seabedDepth(p, f.worldX(3), f.worldY(4)));
}
