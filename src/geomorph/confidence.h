#pragma once

#include <array>
#include <vector>

#include "contour_tin.h"
#include "dcel.h"
#include "geomorph/depth_evidence.h"
#include "geomorph/segment_index.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

struct CdtInput;
struct LandArea;
struct SparseChart;

// Confidence field (§0.5): high at data, low in wide gaps between sparse constraints.
// C(q)=exp(−(d/dRef)²) ∈ (0,1], where d is distance to nearest face vertex (≈ nearest chart original),
// dRef is characteristic grid scale. At constraint (d=0) C=1. Sampled by same point-location as surface;
// feeds uncertainty visualization and routing (Stage 5). Source: Amante-Eakins 2016 (uncertainty grows
// away from data); form is calibrated composition (DECISIONS, stop-flag 031).
//
// The two free functions below are the legacy Stage-4 grid-probe approximation, read by the lab tool confidence_gate
// only. Every output uses
// ConfidenceField below: it measures distance to original constraint edges and original chart vertices,
// never to inserted Steiner/free vertices.

// Characteristic grid scale = mean face-edge length (for distance normalization).
[[nodiscard]] double referenceScale(const TinField &tin);

// Confidence at point q inside face (legacy grid-probe approximation; see note above).
[[nodiscard]] double confidenceAt(const TinField &tin, int face, Point q, double dRef);

// Mean/min confidence over one extracted isobath segment and the weakest evidence on it. The segment lies inside one
// product-TIN face; the values are a fixed five-sample quadrature/scan along it (deterministic, documented in
// GLOSSARY rather than represented as exact analytic integration).
struct IsoConfidence
{
  double mean = 1.0;
  double min = 1.0;
  EvidenceClass evidence = EvidenceClass::Measured;
};

struct PlaceConfidence
{
  double value = 0.0;
  EvidenceClass evidence = EvidenceClass::Assumed;
  double support = 0.0; // see ConfidenceField::support
};

// The whole surface, index-aligned with its vertices and triangles. A face has the value of its centroid. A vertex has
// the least value of the water faces around it: one on an isobath with a flat pocket on one side counts as assumed, so
// that no reading between vertices paints the pocket sure. Land has its own class.
struct ConfidenceLayer
{
  std::vector<PlaceConfidence> vertices;
  std::vector<PlaceConfidence> faces;
};

// Product confidence (#171, #208, #257), evaluated at points of the product TIN rather than on a raster. The class
// comes first and tells what the depth rests on; the number ranks places inside the class and never leaves its third.
//
// Measured, from 2/3 on: charted data right here, C >= 2/3 for
//
//   C = min(h / (1 + (m / r)^2), L / (L + d)),   m = g sqrt(d^2 + p^2) + |z - z1|,   r = 1 m + 2 % of the depth
//
// d is the distance to the nearest charted sounding or isobath of the same water, p = 20 m the error in its position, g
// the slope of the chart's own triangle and z1 its depth; between two isobaths g is at least their difference over the
// width of the strip. r is the depth accuracy of zones of confidence A2 and B in S-57 (CATZOC), used as a ruler. L is
// the greatest spacing of depths in a survey, 3 depths or 25 m (IHO S-44): the class ends half of it from the data. h
// is how far the data hold, a Gaussian of the distance on the scale of the strip or of the water there.
//
// Bounded, from 1/3 on: two isobaths of different level around the place (DepthEvidenceMap), or a triangle of charted
// depths that agree (ChartedTriangles). Assumed: everything else, and where the surface was taken out of a hollow or
// hump that the chart does not have (#267). In both the number falls evenly with d over half the gap between the
// charted data around the place.
//
// On hidden soundings measured and bounded did not differ in error relative to the contour interval; see DECISIONS
// 2026-12-26 (#257). None of the classes promises an accuracy.
class ConfidenceField
{
public:
  static constexpr double kLeast = 0.001; // the contract is (0, 1]
  // "At a sounding": horizontal accuracy of zone of confidence A2 (IHO S-57 Ed. 3.1, CATZOC).
  static constexpr double kSoundingSpotM = 20.0;
  static constexpr double kPositionErrorM = kSoundingSpotM; // of a charted sounding or isobath, the same source

  // The faces of the last answer, where the next search starts; for speed only.
  struct Cursor
  {
    int chart = 0;
    int evidence = 0;
  };

  explicit ConfidenceField(const SparseChart &chart);

  // At a double-grid point inside the face or on its border. depth is the product-surface depth there; for isobath
  // segments it is exactly the segment level and needs no floating-point reconstruction.
  [[nodiscard]] PlaceConfidence at(const TinField &tin, int face, std::array<double, 2> qGrid, double depth) const
  {
    return at(tin, face, qGrid, depth, cursor_);
  }
  [[nodiscard]] double atGrid(const TinField &tin, int face, std::array<double, 2> qGrid, double depth) const
  {
    return at(tin, face, qGrid, depth).value;
  }

  // How near the charted data are, from 1 on them down to 0: a Gaussian of the distance to the nearest charted sounding
  // or isobath of the same water, on the one scale of the chart. It has no classes and so no step where one class ends
  // and the next begins; it is what a map of confidence is coloured by (#315). The coast is no charted depth.
  [[nodiscard]] double support(double nearestM) const;
  [[nodiscard]] double supportAt(const TinField &tin, int face, std::array<double, 2> qGrid) const;
  // Between two points of the grid, in metres.
  [[nodiscard]] double distanceM(std::array<double, 2> aGrid, std::array<double, 2> bGrid) const;

  // Land is where the centroid of a face lies in `land`. landFaceMask is too wide here: it also takes every water face
  // that touches the shore, and narrow bays consist of nothing else.
  [[nodiscard]] ConfidenceLayer layer(const TinField &tin, const std::vector<LandArea> &land) const;

  // Five-sample mean/min confidence along every segment of the isobaths, written into the segments.
  void attach(std::vector<IsoLevel> &isobaths, const TinField &tin) const;

  [[nodiscard]] double referenceWidthM() const { return referenceWidthM_; }

private:
  [[nodiscard]] PlaceConfidence at(const TinField &tin, int face, std::array<double, 2> qGrid, double depth,
                                   Cursor &cursor) const;
  // The corners of a face and its centroid.
  [[nodiscard]] std::array<PlaceConfidence, 4> faceConfidence(const TinField &tin, int face, Cursor &cursor) const;
  [[nodiscard]] IsoConfidence segment(const TinField &tin, double level, const IsoSeg &seg, Cursor &cursor) const;
  // The number of a place with no charted data right there; `chartFace` is the face of the chart around it or -1.
  [[nodiscard]] PlaceConfidence between(EvidenceClass evidence, double nearestM, int chartFace) const;
  [[nodiscard]] double hold(const DepthEvidence &e, double nearestM, std::array<double, 2> inside,
                            Cursor &cursor) const;
  // A place on the surface and the point beside it that tells which side of a line or an edge is meant.
  struct Place
  {
    std::array<double, 2> grid;
    std::array<double, 2> inside;
    double depth;
  };
  [[nodiscard]] double possibleMissM(const Place &place, const DepthEvidence &e, double nearestM, Cursor &cursor) const;
  [[nodiscard]] int chartFace(Point p, Cursor &cursor) const;
  [[nodiscard]] double chartSlope(int face) const;
  [[nodiscard]] bool isUnsoundedFlat(std::array<double, 2> qGrid, Cursor &cursor) const;

  Quantizer quant_;
  DepthEvidenceMap evidence_;
  double referenceWidthM_ = 0.0;
  // The chart's own triangles, the height-evidence reference (#195).
  TinField originalTin_;
  Dcel originalDcel_;
  ChartedTriangles triangles_;
  mutable Cursor cursor_;
};

// The confidence of #171 and #208, kept for one reader: the advisory router (#173), whose cut at 0.55 was set on it.
// Maps and exports use ConfidenceField (#257), which has another scale; whether Go should ask for it is ticket #284.
//
// Inputs are the chart's own constraint geometry, the local inter-contour strip width, a
// morphology-bracket ambiguity term, and the interpolated surface's departure from the chart's own
// linear (P1) height (#208). The form is the documented engineering composition cited in DECISIONS
// (Amante-Eakins distance driver; not a copied proprietary heuristic):
//
//   C = exp(−(1 + a) · (d / s)²) · exp(−(3·Δ / L)²),  s = w·wRef/(w + wRef)
//
// where d is distance to the nearest charted constraint edge or charted chart vertex in world metres
// (restored depth-area borders hold the geometry but are not source data), w is the local width of the
// bracketing contour strip, wRef is the chart-wide median strip
// width (a density fallback is used without contours), and a ∈ [0,1] is morphology/bracket ambiguity
// (directional disagreement of the two nearest bracketing-rung points, plus mixed/outside-bracket
// penalties). Δ is the absolute difference between the surface depth and the original-chart TIN P1
// height at the sample (the #195 height-evidence reference; deviations ≤ kCoplanarEpsM ignored), and
// L is the depth interval of the two charted contour rungs bracketing that P1 height. The harmonic
// scale keeps narrow strips normalized by their own width but stops very wide strips from looking
// reliable merely because their midpoint is proportionally halfway. At charted original vertices and on
// charted original constraint geometry d = 0, hence C = 1 exactly; with no inserted free nodes Δ = 0.
class DistanceConfidence
{
public:
  DistanceConfidence(const SparseChart &chart, const CdtInput &input, int originalNodeCount);

  // Confidence at a double-grid point inside face. depth is the product-surface depth there; for
  // isobath segments it is exactly the segment level and needs no floating-point reconstruction.
  [[nodiscard]] double atGrid(const TinField &tin, int face, std::array<double, 2> qGrid, double depth) const;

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
