#pragma once

#include "chart.h"
#include "debug/probe.h"
#include "densify.h"
#include "quantizer.h"

namespace leadline::cli
{

leadline::StripSurface emitChartStripScene(const leadline::SparseChart &chart, const leadline::Quantizer &quant,
                                           leadline::SceneProbe &probe);

} // namespace leadline::cli
