#pragma once

#include <cstdint>

#include "point.h"

namespace leadline
{

// Convert world coords (double) to integer grid and back with fixed scale and origin.
// Point already on grid passes grid -> world -> grid losslessly. Chart originals (already integer)
// are NOT re-quantized (BRIEF §1, §2).
class Quantizer
{
public:
  // scale   -- grid units per world unit (e.g. 1000 -> mm-grid over meters);
  // originX/Y -- world coords mapped to grid (0, 0).
  Quantizer(double scale, double originX, double originY);

  [[nodiscard]] Point toGrid(double worldX, double worldY) const;
  [[nodiscard]] double toWorldX(std::int64_t gridX) const;
  [[nodiscard]] double toWorldY(std::int64_t gridY) const;

  [[nodiscard]] double scale() const { return scale_; }
  [[nodiscard]] double originX() const { return originX_; }
  [[nodiscard]] double originY() const { return originY_; }

private:
  double scale_;
  double originX_;
  double originY_;
};

} // namespace leadline
