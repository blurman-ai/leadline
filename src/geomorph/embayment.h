#pragma once

#include <cstdint>
#include <iosfwd>
#include <vector>

#include "point.h"

namespace leadline
{

struct SparseChart;

// Compartment shape kind. The detector does not assign depth and does not call any of these objects
// a measured channel; they are geometry candidates for a later expected-axis pass (#118).
enum class WaterCompartmentKind : std::uint8_t
{
  Embayment = 0,
  OpenCorridor = 1,
  FlatPocket = 2,
};

// Independent candidate mechanisms. They stay separable so a bad hybrid is not baked into production.
enum class CompartmentMechanism : std::uint8_t
{
  CoastlineBend = 0,
  ContourCorridor = 1,
  OppositeShores = 2,
};

// Whether the shape has two shores that face each other. A weak bay is a mere bend of an open coast and
// a weak corridor is hardly longer than wide; both stay in the output so that a consumer decides (#118).
enum class CompartmentStrength : std::uint8_t
{
  Weak = 0,
  Marked = 1,
};

// Depth evidence inside the compartment boundary. Geometry-only candidates remain explicit.
enum class CompartmentEvidence : std::uint8_t
{
  EvidenceEmpty = 0,
  SoundingsOnly = 1,
  ContourEvidence = 2,
};

// Provenance of one boundary part. Mouth/open closures are constructed geometry, never chart source
// geometry; every other segment refers back to an original chart object and inclusive edge range.
enum class CompartmentBoundarySource : std::uint8_t
{
  Coastline = 0,
  LandArea = 1,
  QuayWall = 2,
  Contour = 3,
  MouthClosure = 4,
  OpenClosure = 5,
};

// Side of the bank level on which the chart puts the water between two corridor banks. A pair of equal
// isobaths bounds a ridge as readily as a channel, so a contradicted pair is dropped, not reported.
enum class CorridorInterior : std::uint8_t
{
  Unknown = 0,
  Deeper = 1,
  Shallower = 2,
  Mixed = 3, // deeper along most of the banks, but the chart also has a shallower area inside
};

enum class CompartmentPointRole : std::uint8_t
{
  MouthEnd = 0,
  OpenEnd = 1,
  Head = 2,
  Base = 3,
};

struct CompartmentPoint
{
  Point pos;
  CompartmentBoundarySource source = CompartmentBoundarySource::Coastline;
  int objectIndex = -1;
  // Walls: index of the vertex in Wall::line. Contours and land areas are unordered segment sets, so there it
  // is the index of an original segment that has pos as one of its ends.
  int vertexIndex = -1;
  CompartmentPointRole role = CompartmentPointRole::Base;
};

// A straight piece of water boundary. The ends follow the counter-clockwise ring, never the direction in
// which the chart object was digitized: the ring runs over the closure from one end to the other, `a` being the
// end listed first in WaterCompartment::boundary.
struct CompartmentClosure
{
  CompartmentPoint a;
  CompartmentPoint b;
  bool mouth = false;
};

// Inclusive range of segment indices in the original object order. When reversed is true, the ordered
// compartment boundary traverses that original range from edgeEnd back to edgeBegin.
struct CompartmentBoundarySegment
{
  CompartmentBoundarySource source = CompartmentBoundarySource::Coastline;
  int objectIndex = -1;
  int edgeBegin = -1;
  int edgeEnd = -1;
  bool reversed = false;
};

struct CompartmentHole
{
  CompartmentBoundarySource source = CompartmentBoundarySource::LandArea;
  int objectIndex = -1;
  std::vector<Point> ring; // exact chart vertices, without a duplicated closing point
  bool attached = false;   // land that touches the compartment boundary, not a free island
};

// A hard line inside the compartment that is not the shore of a hole: a pier, a breakwater, a loose piece of
// coast. For isobath banks also a shoreline that runs along the bank.
struct CompartmentBarrier
{
  CompartmentBoundarySegment part;
  std::vector<Point> line; // chart vertices of the part, in the original object order
};

// Inclusive range of WaterCompartment::boundary vertices that form one bank, in ring order.
struct CompartmentBank
{
  int first = 0;
  int last = 0;
};

struct WaterCompartment
{
  int id = -1;
  WaterCompartmentKind kind = WaterCompartmentKind::Embayment;
  CompartmentMechanism mechanism = CompartmentMechanism::CoastlineBend;
  CompartmentEvidence evidence = CompartmentEvidence::EvidenceEmpty;
  std::vector<Point> boundary; // CCW ring, no duplicated closing point; closure vertices included once
  std::vector<CompartmentBoundarySegment> boundarySegments; // ordered around boundary
  std::vector<CompartmentClosure> closures; // mouth of a bay; open ends, then side mouths, of a corridor
  std::vector<CompartmentPoint> basePoints; // boundary split/base points for #118
  std::vector<CompartmentPoint> headPoints; // farthest landward of the mouth; exact ties kept
  std::vector<CompartmentHole> holes;
  std::vector<CompartmentBarrier> barriers;
  bool divided = false; // barriers or attached land join two places of the boundary: the water is not one piece
  CorridorInterior interior = CorridorInterior::Unknown; // corridors only; bays stay Unknown
  int parent = -1;                                       // smallest compartment that contains this one
  std::vector<int> children;
  std::vector<int> adjacent; // siblings that share boundary; two arms of a fork meet at the spur
  double areaM2 = 0.0;       // inside the boundary, without the holes
  double lengthM = 0.0;      // mouth midpoint to head for bays, bank length for corridors
  double widthM = 0.0;       // mouth width for bays, mean width for corridors
  double indentDepthM = 0.0; // geometric inward extent normal to the mouth; never a water depth
  double elongation = 0.0;
  double confidence = 0.0; // uncalibrated shape score in [0, 1], not a probability
  CompartmentStrength strength = CompartmentStrength::Marked;
  double shoreTurnDeg = 0.0;          // bays: how far the coast turns from one mouth end to the other
  double minWidthM = 0.0;             // reaches between shores: narrowest and widest cross-section
  double maxWidthM = 0.0;             //
  std::vector<CompartmentBank> banks; // corridors: the two opposite banks; empty for bays
};

// Dimensionless ratios and angles only. The one length scale is the *detail*, a fixed fraction of the charted
// extent: about one millimetre on a chart sheet one metre wide. It does not depend on how densely the lines are
// digitized, and neither does the result.
struct WaterCompartmentParams
{
  double detailsPerExtent = 1000.0;
  double minHeadlandTurnDeg = 15.0;
  double minIndentDepthDetails = 1.0;
  double minIndentDepthFrac = 0.08;
  double nestedWidthRatio = 1.8;
  double maxOppositeBulgeFrac = 0.35;
  double minCorridorLengthDetails = 4.0;
  double minPocketElongation = 1.2;
  double minCorridorElongation = 2.5;
  double minShoreTurnDeg = 90.0;  // below it the two shores of a bay face the sea, not each other
  double maxBankFlareDeg = 90.0;  // opposite banks open by less than this along the channel
  double minBranchArcRatio = 3.0; // shore behind a chord / chord; 3 is a pocket as deep as it is wide
  double minForkWidthRatio = 0.5; // a narrower branch is a side mouth and does not end the main reach
};

struct WaterCompartmentSet
{
  std::vector<WaterCompartment> compartments;
  int coastChains = 0;
  int chainsWithoutWaterSideEvidence = 0;
  int rejectedCoastPairs = 0;       // headland pairs refused by shape, closure contact or ring validity
  int shallowCorridors = 0;         // isobath pairs whose interior the chart shows shallower than the banks
  int compartmentsWithBarriers = 0; // compartments with a pier or another loose hard line inside
  int unchartedReaches = 0;         // channels mostly outside the charted depth areas
  int unusableReachRings = 0;       // channels dropped because a pier folds the bank or a closure meets a shore
  int contourLines = 0;
};

// Chart-only vector detector. It uses original integer vertices for boundaries, exact integer
// predicates for contact/crossing tests, no raster, no DRGARE/FAIRWY semantics and no depth assignment.
[[nodiscard]] WaterCompartmentSet detectWaterCompartments(const SparseChart &chart,
                                                          const WaterCompartmentParams &params = {});

// Deterministic debug export. Coordinates are integer chart-grid units; measures are world metres of
// the chart META frame. Format v2 is line oriented and stable across runs.
void writeWaterCompartments(std::ostream &out, const WaterCompartmentSet &result);

} // namespace leadline
