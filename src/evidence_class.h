#pragma once

#include <cstdint>

namespace leadline
{

// What the chart says about the depth at a place (#257). The class goes with the confidence number everywhere: a source
// type beside a value, like the type identifier grid of GEBCO or CATZOC in S-57. The numbers are the export contract
// and grow with the evidence.
enum class EvidenceClass : std::uint8_t
{
  Assumed = 0, // at most one limit is known: flat pocket, bay, channel between its soundings, strip along a shore
  Bounded = 1, // charted data limit the depth from both sides: two isobaths, or a triangle of charted depths that agree
  Measured = 2, // charted data right here
  Land = 3,     // no water, no depth
};

// Each class has a third of the scale of the confidence number: measured from here on, bounded down to a third, assumed
// below. A number is always in the third of its class.
constexpr double kSureConfidence = 2.0 / 3.0;
constexpr double kBoundedConfidence = 1.0 / 3.0;

// "assumed", "bounded", "measured", "land".
[[nodiscard]] const char *evidenceName(EvidenceClass evidence);

} // namespace leadline
