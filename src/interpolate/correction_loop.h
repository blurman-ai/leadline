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
  double x = 0.0; // mode 4: chart-TIN slice break location (world metres)
  double y = 0.0;
  double level = 0.0; // mode 4: slice level the break belongs to
  double turn = 0.0;  // mode 4: measured break turn, degrees
};

// Query inputs for the mode-4 chart-TIN slice break scan (chart rungs, mesh, quantizer and land mask).
struct SliceSiteQuery
{
  const LiveCdt &mesh;
  const Quantizer &quant;
  const std::vector<double> &levels;
  const std::vector<bool> &skipFace;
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
[[nodiscard]] std::optional<CorrectionForcedChoice> chooseSliceForcedPoint(const LiveCdt &mesh, const Quantizer &quant,
                                                                           int face);

// Mode 4: chart-TIN slice break sites over the chart rung strips, worst turn first, deduplicated by the
// chart's own spatial scale. Also resolves the nearest level-straddling owner face on the live mesh.
[[nodiscard]] std::vector<CorrectionSite> selectSliceCorrectionSites(const SliceSiteQuery &query, std::size_t maxSites);
[[nodiscard]] int findCorrectionSliceOwner(const LiveCdt &mesh, const Quantizer &quant, const CorrectionSite &site);

} // namespace leadline
