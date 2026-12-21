#pragma once

#include "chart.h"
#include "quantizer.h"

namespace leadline
{

// Quantizer for a chart's integer-grid coordinate system.
[[nodiscard]] inline Quantizer quantizerFromChart(const SparseChart &chart)
{
  return Quantizer(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
}

// World coordinate of an UNSNAPPED output-grid coordinate: isobath intersections and other output
// geometry are doubles and must not be truncated to the integer grid before rendering or export.
[[nodiscard]] inline double gridToWorldX(const Quantizer &q, double gridX) { return q.originX() + gridX / q.scaleX(); }
[[nodiscard]] inline double gridToWorldY(const Quantizer &q, double gridY) { return q.originY() + gridY / q.scaleY(); }

} // namespace leadline
