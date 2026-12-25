#pragma once

#include <cstdint>

namespace leadline
{

// What the chart says about the depth at a place (#257). The class goes with the confidence number everywhere: a source
// type beside a value, like the type identifier grid of GEBCO or CATZOC in S-57. The numbers are the export contract
// and grow with the evidence.
enum class EvidenceClass : std::uint8_t
{
  Assumed = 0, // only limits are known: flat pocket, bay, river between two lines of one level, beyond the last isobath
  Bounded = 1, // between two charted lines of different level
  Measured = 2, // at a charted sounding or isobath
  Land = 3,     // no water, no depth
};

// Lower bound of the sure class of the confidence number, two thirds of the scale. No assumed place reaches it.
constexpr double kSureConfidence = 2.0 / 3.0;

// "assumed", "bounded", "measured", "land".
[[nodiscard]] const char *evidenceName(EvidenceClass evidence);

} // namespace leadline
