#include "seabed_verif.h"

#include <algorithm>
#include <cmath>

namespace leadline
{

namespace
{

double gaussian(double dist2, double sigma) { return std::exp(-dist2 / (2.0 * sigma * sigma)); }

} // namespace

double verifChannelAxisX(const VerifSeabedParams &p, double y)
{
  return p.channelX0 + p.channelAmp * std::sin(p.channelWave * y);
}

double verifSeabedDepth(const VerifSeabedParams &p, double x, double y)
{
  // Dean nearshore-to-shelf base profile (convex: increments shrink with y).
  double depth = p.deanA * std::pow(std::max(y, 0.0), 2.0 / 3.0);

  // Shoal rises above the base slope.
  const double bankDist2 = (x - p.bankX) * (x - p.bankX) + (y - p.bankY) * (y - p.bankY);
  depth = std::max(0.0, depth - p.bankHeight * gaussian(bankDist2, p.bankSigma));

  // Dredged cut: horizontal bed at projectDepth, 1V:3H sides; dredging only ever DEEPENS.
  const double off = std::fabs(x - verifChannelAxisX(p, y));
  const double cut = p.projectDepth - std::max(0.0, off - p.bedHalfWidth) * p.sideSlope;
  return std::max(depth, cut);
}

TruthField sampleVerifSeabed(const VerifSeabedParams &p, const GridSpec &spec)
{
  TruthField field(spec);
  for (int j = 0; j < spec.ny; ++j)
  {
    for (int i = 0; i < spec.nx; ++i)
    {
      field.set(i, j, verifSeabedDepth(p, field.worldX(i), field.worldY(j)));
    }
  }
  return field;
}

SparseChart buildVerifChart(const TruthField &truth, const VerifSeabedParams &p, const Quantizer &quant,
                            const ChartBuildOptions &opts)
{
  SparseChart chart = buildSparseChart(truth, quant, opts);
  // Rule 1: the Dean strip carries no depth marks — the profile must come from isobath spacing.
  const auto nearshore = [&](const Sounding &s)
  { return s.role == SoundingRole::Cartographic && s.depth < p.nearshoreNoSoundingDepth; };
  chart.soundings.erase(std::remove_if(chart.soundings.begin(), chart.soundings.end(), nearshore),
                        chart.soundings.end());
  // Rule 2: fairway soundings along the channel axis (how real charts state a channel's depth).
  // Step <= 0 disables them — the A/B knob for "does depth-recoverability information break the
  // flat-thalweg geometry" experiments.
  if (p.axisSoundingStep <= 0.0)
  {
    return chart;
  }
  const double worldY1 = truth.worldY(truth.ny() - 1);
  for (double y = p.axisSoundingStep / 2.0; y <= worldY1; y += p.axisSoundingStep)
  {
    const double x = verifChannelAxisX(p, y);
    chart.soundings.push_back(Sounding{quant.toGrid(x, y), verifSeabedDepth(p, x, y), SoundingRole::Cartographic});
  }
  return chart;
}

} // namespace leadline
