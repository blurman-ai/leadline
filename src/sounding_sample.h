#pragma once

#include <cstdint>
#include <vector>

#include "point.h"
#include "quantizer.h"
#include "truth_field.h"

namespace leadline
{

// Sounding role (095): cartographic observation vs. triangulation scaffolding.
// CDT uses both types as nodes; geomorph/CV/metrics, where a point is treated as OBSERVATION,
// must ignore NeatlineSupport (this is triangulation support, not a depth mark).
enum class SoundingRole : std::uint8_t
{
  Cartographic,   // cartographic depth mark (holes/banks/thalweg) — real input
  NeatlineSupport // field edge support for non-degenerate triangulation, NOT an observation
};

// Depth sounding: position on integer grid + depth value. Immutable chart original.
struct Sounding
{
  Point pos;
  double depth = 0.0;
  SoundingRole role = SoundingRole::Cartographic;
};

// Sample sparse soundings from truth on a regular sub-grid (every step-th node).
// Deterministic (no RNG). Positions quantized to integer grid via quant.
std::vector<Sounding> sampleSoundings(const TruthField &field, int step, const Quantizer &quant);

} // namespace leadline
