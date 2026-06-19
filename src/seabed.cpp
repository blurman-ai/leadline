#include "seabed.h"

#include <cmath>

namespace leadline
{

namespace
{

double gaussian(double dist2, double sigma) { return std::exp(-dist2 / (2.0 * sigma * sigma)); }

} // namespace

double seabedDepth(const SeabedParams &p, double x, double y)
{
  double depth = p.baseDepth + p.slopePerY * y;

  // Канал: гауссов трог вдоль изогнутой осевой -> дно глубже.
  const double cx = p.channelX0 + p.channelAmp * std::sin(p.channelWave * y);
  depth += p.channelDepth * gaussian((x - cx) * (x - cx), p.channelSigma);

  // Банка: гауссов холм -> дно мельче.
  const double bankDist2 = (x - p.bankX) * (x - p.bankX) + (y - p.bankY) * (y - p.bankY);
  depth -= p.bankHeight * gaussian(bankDist2, p.bankSigma);

  // Стена: вертикальный скачок глубины по одну сторону линии на диапазоне y.
  if (y >= p.wallY0 && y <= p.wallY1 && x >= p.wallX)
  {
    depth -= p.wallStep;
  }

  return depth;
}

} // namespace leadline
