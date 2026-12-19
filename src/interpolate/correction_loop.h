#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include "point.h"

namespace leadline
{

class LiveCdt;
class Quantizer;

// One remaining constrained thin-fan site selected after the base DDT swap pass.
struct CorrectionSite
{
  int face = -1;
  std::array<int, 3> verts{};
};

// A forced point chosen by the #228/#232 cavity-overlap criterion and accepted only when the local
// shape stop rule holds (no child worse in max angle, no child below the DDT sliver floor).
struct CorrectionForcedChoice
{
  Point point{};
  double spacingM = 0.0;
  double destroyed = 0.0;
  double ownerMinDeg = 0.0;
  double ownerMaxDeg = 0.0;
  double childMinDeg = 0.0;
  double childMaxDeg = 0.0;
};

// Deterministic constrained thin-fan sites, worst shape score first, spaced by the chart's median
// constrained-edge length. At most maxSites are returned.
[[nodiscard]] std::vector<CorrectionSite> selectCorrectionSites(const LiveCdt &mesh, const Quantizer &quant,
                                                                std::size_t maxSites);

// Choose one forced point strictly inside `face` (exact orient2d), at least the chart-face spacing
// from every corner, maximising destroyed thin-circumcircle weight, subject to the stop rule.
[[nodiscard]] std::optional<CorrectionForcedChoice> chooseCorrectionForcedPoint(const LiveCdt &mesh,
                                                                                const Quantizer &quant, int face);

} // namespace leadline
