#pragma once

#include <array>
#include <vector>

#include "cdt_input.h"
#include "chart.h"
#include "contour_tin.h"
#include "dcel.h"
#include "geomorph/segment_index.h"
#include "point.h"
#include "quantizer.h"
#include "tin_field.h"

namespace leadline
{

// Confidence field (§0.5): high at data, low in wide gaps between sparse constraints.
// C(q)=exp(−(d/dRef)²) ∈ (0,1], where d is distance to nearest face vertex (≈ nearest chart original),
// dRef is characteristic grid scale. At constraint (d=0) C=1. Sampled by same point-location as surface;
// feeds uncertainty visualization and routing (Stage 5). Source: Amante-Eakins 2016 (uncertainty grows
// away from data); form is calibrated composition (DECISIONS, stop-flag 031).
//
// The two free functions above are the legacy Stage-4 grid-probe approximation. Product outputs use
// ConfidenceField below: it measures distance to original constraint edges and original chart vertices,
// never to inserted Steiner/free vertices.

// Characteristic grid scale = mean face-edge length (for distance normalization).
[[nodiscard]] double referenceScale(const TinField &tin);

// Confidence at point q inside face (legacy grid-probe approximation; see note above).
[[nodiscard]] double confidenceAt(const TinField &tin, int face, Point q, double dRef);

// Mean/min confidence over one extracted isobath segment. The segment lies inside one product-TIN
// face; the values are a fixed five-sample quadrature/scan along it (deterministic, documented in
// GLOSSARY rather than represented as exact analytic integration).
struct IsoConfidence
{
  double mean = 1.0;
  double min = 1.0;
};

// Product confidence model (#171), evaluated at points of the product TIN rather than on a raster.
// Inputs are the chart's own constraint geometry, the local inter-contour strip width, a
// morphology-bracket ambiguity term, and the interpolated surface's departure from the chart's own
// linear (P1) height (#208). The form is the documented engineering composition cited in DECISIONS
// (Amante-Eakins distance driver; not a copied proprietary heuristic):
//
//   C = exp(−(1 + a) · (d / s)²) · exp(−(3·Δ / L)²),  s = w·wRef/(w + wRef)
//
// where d is distance to the nearest original constraint edge or original chart vertex in world
// metres, w is the local width of the bracketing contour strip, wRef is the chart-wide median strip
// width (a density fallback is used without contours), and a ∈ [0,1] is morphology/bracket ambiguity
// (directional disagreement of the two nearest bracketing-rung points, plus mixed/outside-bracket
// penalties). Δ is the absolute difference between the surface depth and the original-chart TIN P1
// height at the sample (the #195 height-evidence reference; deviations ≤ kCoplanarEpsM ignored), and
// L is the depth interval of the two charted contour rungs bracketing that P1 height. The harmonic
// scale keeps narrow strips normalized by their own width but stops very wide strips from looking
// reliable merely because their midpoint is proportionally halfway. At original vertices and on
// original constraint geometry d = 0, hence C = 1 exactly; with no inserted free nodes Δ = 0.
class ConfidenceField
{
public:
  ConfidenceField(const SparseChart &chart, const CdtInput &input, int originalNodeCount);

  // Confidence at one TIN vertex. Original chart vertices are exact data and return 1; inserted
  // vertices are evaluated by the product model.
  [[nodiscard]] double vertex(const TinField &tin, int vertex) const;

  // Per-vertex confidence, index-aligned with tin.ct.mesh.vertices / tin.depth.
  [[nodiscard]] std::vector<double> vertices(const TinField &tin) const;

  // Confidence at a double-grid point inside face. depth is the product-surface depth there; for
  // isobath segments it is exactly the segment level and needs no floating-point reconstruction.
  [[nodiscard]] double atGrid(const TinField &tin, int face, std::array<double, 2> qGrid, double depth) const;

  // Five-sample mean/min confidence along one extracted segment of isoLevel.
  [[nodiscard]] IsoConfidence segment(const TinField &tin, const IsoLevel &isoLevel, const IsoSeg &seg) const;

  [[nodiscard]] double referenceWidthM() const { return referenceWidthM_; }

private:
  [[nodiscard]] bool stripWidthAt(std::array<double, 2> qWorld, double depth, double &widthM,
                                  double &directionAmbiguity) const;
  [[nodiscard]] double morphologyAmbiguity(const TinField &tin, int face, double depth,
                                           double directionAmbiguity) const;

  [[nodiscard]] double departureWeight(const TinField &tin, std::array<double, 2> qGrid, double depth) const;

  Quantizer quant_;
  int originalNodeCount_ = 0;
  bool hasFreeNodes_ = false;
  SegmentIndex dataIndex_; // original constraint segments plus degenerate original-node segments, world metres
  std::vector<double> levels_;
  std::vector<SegmentIndex> levelIndex_; // parallel to levels_, world-metre source contour segments
  double referenceWidthM_ = 1.0;
  TinField originalTin_; // original-chart P1 reference (#195 true P1; built only when the surface has free nodes)
  Dcel originalDcel_;
  mutable int originalHint_ = 0;
};

} // namespace leadline
