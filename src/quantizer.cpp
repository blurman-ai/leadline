#include "quantizer.h"

#include <cassert>
#include <cmath>

#include "grid.h"

namespace leadline
{

Quantizer::Quantizer(double scale, double originX, double originY) : scale_(scale), originX_(originX), originY_(originY)
{
  assert(scale_ > 0.0);
}

Point Quantizer::toGrid(double worldX, double worldY) const
{
  const auto gx = static_cast<std::int64_t>(std::llround((worldX - originX_) * scale_));
  const auto gy = static_cast<std::int64_t>(std::llround((worldY - originY_) * scale_));
  // Точные предикаты гарантированы только внутри рабочего диапазона (см. grid.h).
  assert(gx >= -kGridMax && gx <= kGridMax);
  assert(gy >= -kGridMax && gy <= kGridMax);
  return Point{gx, gy};
}

double Quantizer::toWorldX(std::int64_t gridX) const { return originX_ + static_cast<double>(gridX) / scale_; }

double Quantizer::toWorldY(std::int64_t gridY) const { return originY_ + static_cast<double>(gridY) / scale_; }

} // namespace leadline
