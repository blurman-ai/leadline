#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <vector>

#include "chart.h"
#include "geomorph/segment_index.h"
#include "quantizer.h"

namespace leadline
{

struct CdtInput;

// The SOURCE chart's own local data spacing (#231, author 2026-12-18): one global "median contour link"
// is wrong for a chart, because vertices are dense near the shore and in the shallows and sparse in deep
// water. Built from the constrained triangulation of the chart as charted, before anything adds vertices:
// every source node carries the median world length of its incident TIN edges; at any point the spacing is
// interpolated along the nearest source TIN edge between its two end nodes.
// The chart keeps a frozen copy (`SparseChart::sourceSpacing`), so a pass that adds vertices to the chart
// (curved source isobaths) does not move the scale the insertion scheduler and the relaxers read.
class SourceSpacing
{
public:
  SourceSpacing(const CdtInput &input, const Quantizer &quant);
  ~SourceSpacing();
  SourceSpacing(const SourceSpacing &) = delete;
  SourceSpacing &operator=(const SourceSpacing &) = delete;

  // Local source spacing at a grid point (world m); medianLinkM() when the chart has no TIN edge.
  [[nodiscard]] double atM(const Point &p) const;

  // The legacy global scale, measured on the source input: median world length of contour links.
  [[nodiscard]] double medianLinkM() const { return medianLinkM_; }

  // The source CDT input the field was measured on (nodes and constraints as charted).
  [[nodiscard]] const CdtInput &input() const { return *input_; }

  // Per source node: median incident TIN edge length (world m), same order as input().nodes.
  [[nodiscard]] const std::vector<double> &nodeSpacingM() const { return nodeM_; }

private:
  std::unique_ptr<CdtInput> input_;
  std::vector<double> nodeM_;
  std::vector<std::array<int, 2>> edgeEnds_;
  SegmentIndex edges_;
  double medianLinkM_ = 0.0;
};

// Field of `chart` as it stands; the caller freezes it on the chart before any pass that adds vertices.
[[nodiscard]] std::shared_ptr<const SourceSpacing> buildSourceSpacing(const SparseChart &chart);

// The input every scale (median link, spacing grid, density) is measured on: the frozen source input
// when the chart carries one, else `in` itself.
[[nodiscard]] const CdtInput &scaleInput(const SparseChart &chart, const CdtInput &in);

} // namespace leadline
