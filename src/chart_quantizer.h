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

} // namespace leadline
