#include "quantizer.h"

#include <cassert>
#include <cmath>

#include "grid.h"

namespace leadline
{

Quantizer::Quantizer(double scaleX, double scaleY, double originX, double originY)
    : scaleX_(scaleX), scaleY_(scaleY), originX_(originX), originY_(originY)
{
  assert(scaleX_ > 0.0 && scaleY_ > 0.0);
}

Quantizer::Quantizer(double scale, double originX, double originY) : Quantizer(scale, scale, originX, originY) {}

Point Quantizer::toGrid(double worldX, double worldY) const
{
  const auto gx = static_cast<std::int64_t>(std::llround((worldX - originX_) * scaleX_));
  const auto gy = static_cast<std::int64_t>(std::llround((worldY - originY_) * scaleY_));
  // Exact predicates guaranteed only within working range (see grid.h).
  assert(gx >= -kGridMax && gx <= kGridMax);
  assert(gy >= -kGridMax && gy <= kGridMax);
  return Point{gx, gy};
}

double Quantizer::toWorldX(std::int64_t gridX) const { return originX_ + static_cast<double>(gridX) / scaleX_; }

double Quantizer::toWorldY(std::int64_t gridY) const { return originY_ + static_cast<double>(gridY) / scaleY_; }

} // namespace leadline
