#pragma once

#include <cstdint>
#include <vector>

#include "quantizer.h"
#include "sounding.h"
#include "truth_field.h"

namespace leadline
{

// Sample sparse soundings from truth on a regular sub-grid (every step-th node).
// Deterministic (no RNG). Positions quantized to integer grid via quant.
std::vector<Sounding> sampleSoundings(const TruthField &field, int step, const Quantizer &quant);

} // namespace leadline
