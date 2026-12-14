#include "seabed_verif.h"

#include <algorithm>
#include <cmath>

#include "chart_ops.h"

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

double verifChannelCutDepth(const VerifSeabedParams &p, double x, double y)
{
  const double off = std::fabs(x - verifChannelAxisX(p, y));
  return p.projectDepth - std::max(0.0, off - p.bedHalfWidth) * p.sideSlope;
}

double verifSeabedDepth(const VerifSeabedParams &p, double x, double y)
{
  // Coast: shoreward of the shoreline (y < coastY) the terrain rises above datum — land, negative
  // depth. Water features (Dean, escarpment, bank, pit, channel) live seaward, so land stays clean.
  const double yw = y - p.coastY; // across-shore distance from the shoreline (0 m)
  if (yw < 0.0)
  {
    return yw * p.landSlope; // above datum -> land
  }

  // Dean nearshore-to-shelf base profile (convex: increments shrink seaward of the shoreline).
  double depth = p.deanA * std::pow(yw, 2.0 / 3.0);

  // Offshore shelf break + upper slope: tanh escarpment deepens the floor to >50 m on the slope so
  // the chart carries a representative steep slope with crowded 20/30/50 m isobaths (see header;
  // grounded in real US4 harbour charts). Shoreward of escarpY the term ~ 0, so shelf features hold.
  depth += p.escarpDrop * 0.5 * (1.0 + std::tanh((y - p.escarpY) / p.escarpW));

  // Shoal rises above the base slope.
  const double bankDist2 = (x - p.bankX) * (x - p.bankX) + (y - p.bankY) * (y - p.bankY);
  depth = std::max(0.0, depth - p.bankHeight * gaussian(bankDist2, p.bankSigma));

  // Pit sinks below the base slope (concave analog of the bank).
  const double pitDist2 = (x - p.pitX) * (x - p.pitX) + (y - p.pitY) * (y - p.pitY);
  depth += p.pitDepth * gaussian(pitDist2, p.pitSigma);

  // Dredged cut: horizontal bed at projectDepth, 1V:3H sides; dredging only ever DEEPENS.
  return std::max(depth, verifChannelCutDepth(p, x, y));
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

bool verifPitFootprintContains(const VerifSeabedParams &p, double x, double y)
{
  const double dx = x - p.pitX;
  const double dy = y - p.pitY;
  return dx * dx + dy * dy < (1.6 * p.pitSigma) * (1.6 * p.pitSigma);
}

namespace
{

// The COASTLINE as an explicit level-0 contour along the shoreline y = coastY (S-57 charts carry the
// coastline as a first-class COALNE feature). Gives profile samplers (091) their shore anchor: the
// ladder's shallow end becomes two-sided.
Contour coastlineContour(const VerifSeabedParams &p, const TruthField &truth, const Quantizer &quant)
{
  Contour c{0.0, {}};
  constexpr double kStepM = 25.0;
  const double x1 = truth.worldX(truth.nx() - 1);
  for (double x = 0.0; x + kStepM <= x1; x += kStepM)
  {
    // Interrupt the coastline at the dredged-channel entrance (real charts break COALNE at a harbour
    // mouth); a straight shoreline would otherwise cross the channel-wall contours -> the CDT rejects
    // crossing constraints. The channel is the only feature that makes water (depth>0) at y=coastY.
    if (verifSeabedDepth(p, x, p.coastY) > 0.1 || verifSeabedDepth(p, x + kStepM, p.coastY) > 0.1)
    {
      continue;
    }
    c.segments.push_back(Segment{quant.toGrid(x, p.coastY), quant.toGrid(x + kStepM, p.coastY)});
  }
  return c;
}

// The LAND area (LNDARE): the coastal strip shoreward of the shoreline, as a closed boundary ring
// (shoreline seaward edge + the three domain edges). Almost every real chart carries land; the
// pipeline masks it (does NOT interpolate depth over land — chart.h).
LandArea landStrip(const VerifSeabedParams &p, const TruthField &truth, const Quantizer &quant)
{
  const double x1 = truth.worldX(truth.nx() - 1);
  const Point sw = quant.toGrid(0.0, 0.0);
  const Point se = quant.toGrid(x1, 0.0);
  const Point ne = quant.toGrid(x1, p.coastY);
  const Point nw = quant.toGrid(0.0, p.coastY);
  return LandArea{{Segment{sw, se}, Segment{se, ne}, Segment{ne, nw}, Segment{nw, sw}}};
}

// #123 realistic soundings (author 2026-07-12; docs/refs/CHART_STANDARDS_GENERALIZATION_DIGEST.md §E).
void pushUnique(std::vector<Sounding> &out, const Sounding &s)
{
  for (const Sounding &e : out)
  {
    if (e.pos == s.pos)
    {
      return;
    }
  }
  out.push_back(s);
}

bool inPit(const VerifSeabedParams &p, double x, double y) { return verifPitFootprintContains(p, x, y); }

bool inBank(const VerifSeabedParams &p, double x, double y)
{
  const double dx = x - p.bankX;
  const double dy = y - p.bankY;
  return dx * dx + dy * dy < (1.6 * p.bankSigma) * (1.6 * p.bankSigma);
}

constexpr double kFishnetCellM = 120.0; // ~6 mm at 1:20 000 (NOAA NCM supportive spacing)

// Deterministic pseudo-random in [-1, 1] from cell indices (GLSL-style hash; no RNG, so the fixture
// stays byte-reproducible). Used to jitter fishnet cells off their regular grid.
double cellHash(int a, int b, int salt)
{
  const double s = std::sin(a * 127.1 + b * 311.7 + salt * 74.7) * 43758.5453;
  return 2.0 * (s - std::floor(s)) - 1.0;
}

struct CellPick
{
  double depth;
  double x;
  double y;
};

// The SHOALEST sample in the 5x5 sub-grid of a fishnet cell centred at (cx,cy) (shoal-biased chart
// selection), clamped to the [0,x1]x[0,y1] domain.
CellPick shoalestInCell(const VerifSeabedParams &p, double cx, double cy, double x1, double y1)
{
  CellPick best{1e300, cx, cy};
  for (int a = 0; a < 5; ++a)
  {
    for (int b = 0; b < 5; ++b)
    {
      const double sx = cx + (a - 2) * kFishnetCellM / 5.0;
      const double sy = cy + (b - 2) * kFishnetCellM / 5.0;
      const double d = verifSeabedDepth(p, sx, sy);
      if (sx >= 0.0 && sx <= x1 && sy >= 0.0 && sy <= y1 && d < best.depth)
      {
        best = {d, sx, sy};
      }
    }
  }
  return best;
}

// Rhomboidal fishnet (Skopeliti 2020), one shoalest sounding per cell. Each cell centre is JITTERED
// by a deterministic hash so the soundings do NOT line up into rows/columns that read as isobaths —
// real charts scatter them irregularly (author 2026-07-12). Skips the nearshore no-sounding strip,
// the pit, and the bank — each carries its own single crest/bottom sounding instead of a cluster.
void addFishnetSoundings(const VerifSeabedParams &p, const Quantizer &quant, double x1, double y1,
                         std::vector<Sounding> &out)
{
  int row = 0;
  for (double cy = 0.5 * kFishnetCellM; cy < y1; cy += kFishnetCellM, ++row)
  {
    int col = 0;
    for (double cx = 0.5 * kFishnetCellM; cx < x1; cx += kFishnetCellM, ++col)
    {
      const double jcx = cx + 0.4 * kFishnetCellM * cellHash(row, col, 1);
      const double jcy = cy + 0.4 * kFishnetCellM * cellHash(row, col, 2);
      const CellPick pick = shoalestInCell(p, jcx, jcy, x1, y1);
      if (pick.depth < p.nearshoreNoSoundingDepth || inPit(p, pick.x, pick.y) || inBank(p, pick.x, pick.y))
      {
        continue;
      }
      pushUnique(out, Sounding{quant.toGrid(pick.x, pick.y), pick.depth, SoundingRole::Cartographic});
    }
  }
}

// One deepest sounding at the pit centre — usually a hole carries a single depth at its deepest.
void addPitSounding(const VerifSeabedParams &p, const Quantizer &quant, std::vector<Sounding> &out)
{
  pushUnique(out,
             Sounding{quant.toGrid(p.pitX, p.pitY), verifSeabedDepth(p, p.pitX, p.pitY), SoundingRole::Cartographic});
}

// One SHOALEST sounding at the bank crest — a shoal carries its least-depth sounding, even where the
// nearshore fill is otherwise suppressed (real charts box the least depth over a shoal). Mirrors the
// pit's single bottom sounding (author steer 2026-07-12: "в банке одна глубина, а не несколько").
void addBankSounding(const VerifSeabedParams &p, const Quantizer &quant, std::vector<Sounding> &out)
{
  pushUnique(
      out, Sounding{quant.toGrid(p.bankX, p.bankY), verifSeabedDepth(p, p.bankX, p.bankY), SoundingRole::Cartographic});
}

// Fairway soundings along the dredged bed — OFF the exact centreline (deterministic jitter, stays
// within the flat bed) and at an IRREGULAR step (real charts don't place them on a perfect axis at
// a perfect interval). Step <= 0 disables them.
void addFairwaySoundings(const VerifSeabedParams &p, const Quantizer &quant, double y1, std::vector<Sounding> &out)
{
  if (p.axisSoundingStep <= 0.0)
  {
    return;
  }
  int k = 0;
  for (double y = p.coastY + p.axisSoundingStep / 2.0; y <= y1;) // start seaward of the shoreline
  {
    const double jitterX = 22.0 * std::sin(0.017 * y + 1.3); // off-centre, |jitter| < bedHalfWidth
    const double x = verifChannelAxisX(p, y) + jitterX;
    pushUnique(out, Sounding{quant.toGrid(x, y), verifSeabedDepth(p, x, y), SoundingRole::Cartographic});
    y += p.axisSoundingStep * (0.7 + 0.5 * std::fabs(std::sin(k * 1.9))); // irregular spacing
    ++k;
  }
}

} // namespace

SparseChart buildVerifChart(const TruthField &truth, const VerifSeabedParams &p, const Quantizer &quant,
                            const ChartBuildOptions &opts)
{
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.contours.push_back(coastlineContour(p, truth, quant));
  chart.land.push_back(landStrip(p, truth, quant));
  // #123 realistic soundings (author 2026-07-12): drop buildSparseChart's capped feature soundings
  // (kept only NeatlineSupport for triangulation) and lay a shoal-biased scatter — a rhomboidal
  // fishnet fill across the WHOLE chart (not only the channel), one deepest sounding in the pit, one
  // shoalest sounding on the bank, and OFF-axis irregular fairway soundings. The Dean nearshore strip
  // stays empty (recovery by isobaths).
  const auto isCartographic = [](const Sounding &s) { return s.role == SoundingRole::Cartographic; };
  chart.soundings.erase(std::remove_if(chart.soundings.begin(), chart.soundings.end(), isCartographic),
                        chart.soundings.end());
  const double x1 = truth.worldX(truth.nx() - 1);
  const double y1 = truth.worldY(truth.ny() - 1);
  addFishnetSoundings(p, quant, x1, y1, chart.soundings);
  addPitSounding(p, quant, chart.soundings);
  addBankSounding(p, quant, chart.soundings);
  addFairwaySoundings(p, quant, y1, chart.soundings);
  // Accurate mid-slope soundings on the feature-free Dean shelf — the open-slope broadcast
  // regression case (see the header). Exact truth depths, denser than the fishnet along one column.
  if (p.slopeSoundingX > 0.0)
  {
    for (double y = p.slopeSoundingY0; y <= p.slopeSoundingY1; y += p.slopeSoundingStep)
    {
      const double depth = verifSeabedDepth(p, p.slopeSoundingX, y);
      if (depth >= p.nearshoreNoSoundingDepth)
      {
        pushUnique(chart.soundings, Sounding{quant.toGrid(p.slopeSoundingX, y), depth, SoundingRole::Cartographic});
      }
    }
  }
  return chart;
}

SparseChart buildBlindPitVerifChart(const TruthField &truth, const VerifSeabedParams &p, const Quantizer &quant,
                                    const ChartBuildOptions &opts)
{
  SparseChart chart = buildVerifChart(truth, p, quant, opts);
  const auto blindPitSounding = [&p, &quant](const Sounding &s)
  {
    return s.role == SoundingRole::Cartographic &&
           verifPitFootprintContains(p, quant.toWorldX(s.pos.x), quant.toWorldY(s.pos.y));
  };
  chart.soundings.erase(std::remove_if(chart.soundings.begin(), chart.soundings.end(), blindPitSounding),
                        chart.soundings.end());
  return chart;
}

} // namespace leadline
