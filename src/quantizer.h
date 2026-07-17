#pragma once

#include <cstdint>

#include "point.h"

namespace leadline
{

// Convert world coords (double) to integer grid and back with fixed per-axis scale and origin.
// Point already on grid passes grid -> world -> grid losslessly. Chart originals (already integer)
// are NOT re-quantized (BRIEF §1, §2).
//
// PER-AXIS (task 135): the grid is not necessarily isotropic. A one-to-one S-57 ingest (task 133)
// carries the chart's own lon/lat integers, and those are anisotropic by nature -- 1e-7 deg of latitude
// is 1.11 cm everywhere, but 1e-7 deg of longitude is 1.11*cos(lat) cm. So "grid units per metre" is
// two numbers, not one.
class Quantizer
{
public:
  // scaleX/scaleY -- grid units per world unit, per axis (e.g. 1000 -> mm-grid over metres);
  // originX/Y     -- world coords mapped to grid (0, 0).
  Quantizer(double scaleX, double scaleY, double originX, double originY);

  // Isotropic convenience: same scale on both axes. Every chart written before 133 is of this kind.
  Quantizer(double scale, double originX, double originY);

  [[nodiscard]] Point toGrid(double worldX, double worldY) const;
  [[nodiscard]] double toWorldX(std::int64_t gridX) const;
  [[nodiscard]] double toWorldY(std::int64_t gridY) const;

  [[nodiscard]] double scaleX() const { return scaleX_; }
  [[nodiscard]] double scaleY() const { return scaleY_; }

  // DEPRECATED (135): a single "grid units per metre" is only meaningful on an isotropic grid. Kept ONLY
  // so the tree builds while the 29 metre<->grid sites are converted one at a time; deleted in 135 step 3,
  // and the compiler then reports every straggler by name. Do not add callers.
  [[nodiscard]] double scale() const { return scaleX_; }

  [[nodiscard]] double originX() const { return originX_; }
  [[nodiscard]] double originY() const { return originY_; }

private:
  double scaleX_;
  double scaleY_;
  double originX_;
  double originY_;
};

} // namespace leadline
