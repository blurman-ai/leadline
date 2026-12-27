#pragma once

#include <cstdint>

namespace leadline::height_evidence
{

// Auditable height-evidence bits, aligned with augmented input nodes (chart nodes and vertices on charted lines stay
// 0).
inline constexpr std::uint8_t kTensionSpline = 1u << 0;
inline constexpr std::uint8_t kClosedContourDerivative = 1u << 1;
inline constexpr std::uint8_t kBankPitGuidance = 1u << 2;
inline constexpr std::uint8_t kP1ResolutionOnly = 1u << 3;
inline constexpr std::uint8_t kCoarseP1 = 1u << 4;
inline constexpr std::uint8_t kHormannStrip = 1u << 5;
inline constexpr std::uint8_t kDeanStripProfile = 1u << 6;
inline constexpr std::uint8_t kProfileWarpedStrip = 1u << 7;

// Coplanarity audit tolerance in metres: one centimetre, so solver noise does not count as shape evidence.
inline constexpr double kCoplanarEpsM = 1e-2;

} // namespace leadline::height_evidence
