#include "seabed.h"

#include <algorithm>
#include <cmath>

namespace leadline
{

namespace
{

double gaussian(double dist2, double sigma) { return std::exp(-dist2 / (2.0 * sigma * sigma)); }

} // namespace

double seabedDepth(const SeabedParams &p, double x, double y)
{
  const bool wallBand = y >= p.wallY0 && y <= p.wallY1;
  if (wallBand && x >= p.wallX)
  {
    return 0.0; // причал/суша: отдельная картографическая линия, не батиметрическая поверхность.
  }

  double depth = p.baseDepth + p.slopePerY * y;

  // Канал: гауссов трог вдоль изогнутой осевой -> дно глубже.
  const double cx = p.channelX0 + p.channelAmp * std::sin(p.channelWave * y);
  depth += p.channelDepth * gaussian((x - cx) * (x - cx), p.channelSigma);

  // Банка: гауссов холм -> дно мельче.
  const double bankDist2 = (x - p.bankX) * (x - p.bankX) + (y - p.bankY) * (y - p.bankY);
  depth -= p.bankHeight * gaussian(bankDist2, p.bankSigma);
  depth -= 3.0 * gaussian((x - 170.0) * (x - 170.0) + (y - 360.0) * (y - 360.0), 45.0);
  depth -= 2.4 * gaussian((x - 720.0) * (x - 720.0) + (y - 740.0) * (y - 740.0), 55.0);

  // Локальные ямы вне главного канала: на реальном дне это отдельные промоины/котловины.
  depth += 3.2 * gaussian((x - 250.0) * (x - 250.0) + (y - 260.0) * (y - 260.0), 50.0);
  depth += 2.8 * gaussian((x - 760.0) * (x - 760.0) + (y - 830.0) * (y - 830.0), 65.0);
  depth += 3.0 * gaussian((x - 550.0) * (x - 550.0) + (y - 880.0) * (y - 880.0), 50.0);

  // У причала вода мелкая у самой стенки и углубляется от неё; изобата 5 м должна быть в воде
  // на расстоянии от линии причала, а не совпадать с ней.
  if (wallBand && x < p.wallX)
  {
    constexpr double kQuayFaceDepth = 4.0;
    constexpr double kQuayOffshoreSlope = 0.5;
    depth = std::min(depth, kQuayFaceDepth + (p.wallX - x) * kQuayOffshoreSlope);
  }

  return depth;
}

} // namespace leadline
