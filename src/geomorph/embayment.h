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

// What lies behind a closure.
enum class ClosureRole : std::uint8_t
{
  OpenEnd = 0,   // the compartment opens into water that no reach describes: the sea, a lake, the chart limit
  Mouth = 1,     // mouth of a bay
  SideMouth = 2, // opening in one bank; the corridor runs on past it
  Junction = 3,  // the corridor ends where others begin
};

// A straight piece of water boundary. The ends follow the counter-clockwise ring, never the direction in
// which the chart object was digitized: the ring runs over the closure from one end to the other, `a` being the
// end listed first in WaterCompartment::boundary.
struct CompartmentClosure
{
  CompartmentPoint a;
  CompartmentPoint b;
  ClosureRole role = ClosureRole::OpenEnd;
  int junction = -1; // index into WaterCompartmentSet::junctions; set for every Junction and for a joined SideMouth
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
  double shoreTurnDeg = 0.0;          // bays: from the steepest way into the land to the steepest way out of it,
                                      // coves narrower than the shortest side of the bay closed
  int insideReach = -1;               // bays: smallest reach between shores that contains the whole bay, or -1
  int baysAround = 0;                 // bays: number of larger bays that contain the whole bay
  double widthShare = 0.0;            // bays: mouth width over that of the narrowest bay around it; 0 without one
  double minWidthM = 0.0;             // reaches between shores: narrowest and widest cross-section
  double maxWidthM = 0.0;             //
  std::vector<CompartmentBank> banks; // corridors: the two opposite banks; empty for bays
};

struct JunctionEnd
{
  int compartment = -1; // -1: water that is no compartment, such as a short pocket or the open sea
  int closure = -1;     // index into its closures; -1 if the compartment runs on through the junction
  bool through = false; // the compartment runs on through the junction
  Point a;
  Point b;
};

// Place where corridors meet (#119): every end that takes part and the water between them. The ring shares its
// closures with the compartments, vertex for vertex. It is empty where two closures coincide, as at the mouth of
// a creek. An axis goes on from one end to any other of the same junction.
struct WaterJunction
{
  int id = -1;
  std::vector<JunctionEnd> ends; // in ring order
  std::vector<Point> boundary;   // counter-clockwise, no duplicated closing point
  std::vector<CompartmentHole> holes;
  std::vector<CompartmentBarrier> barriers;
  double areaM2 = 0.0; // without the holes
};

// A charted shore line that crosses another one or itself, which no real shore does. The search for reaches left it
// out; it is still a hard line that no closure crosses, and a hole or a barrier of the compartments it lies in.
struct RejectedShore
{
  CompartmentBoundarySource source = CompartmentBoundarySource::LandArea;
  int objectIndex = -1;
  CompartmentBoundarySource crossesSource = CompartmentBoundarySource::LandArea; // the same line: it crosses itself
  int crossesObject = -1;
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
  double sideWindowFrac = 0.25;   // a side of a bay is at least this part of the mouth width long
  double maxBankFlareDeg = 90.0;  // opposite banks open by less than this along the channel
  double minBranchArcRatio = 3.0; // shore behind a chord / chord; 3 is a pocket as deep as it is wide
  double minForkWidthRatio = 0.5; // a narrower branch is a side mouth and does not end the main reach
};

struct WaterCompartmentSet
{
  std::vector<WaterCompartment> compartments;
  std::vector<WaterJunction> junctions;
  std::vector<RejectedShore> rejectedShores;
  double detailM = 0.0; // the length scale: nothing shallower or shorter than this counts
  int coastChains = 0;
  int chainsWithoutWaterSideEvidence = 0;
  int rejectedCoastPairs = 0;       // headland pairs refused by shape, closure contact or ring validity
  int shallowCorridors = 0;         // isobath pairs whose interior the chart shows shallower than the banks
  int compartmentsWithBarriers = 0; // compartments with a pier or another loose hard line inside
  int unchartedReaches = 0;         // channels mostly outside the charted depth areas
  int unlinkedReachEnds = 0;        // open ends that do lead to a junction, but one read at another island scale
  int unusableReachRings = 0;       // channels dropped because a pier folds the bank or a closure meets a shore
  int contourLines = 0;
};

// Chart-only vector detector. It uses original integer vertices for boundaries, exact integer
// predicates for contact/crossing tests, no raster, no DRGARE/FAIRWY semantics and no depth assignment.
[[nodiscard]] WaterCompartmentSet detectWaterCompartments(const SparseChart &chart,
                                                          const WaterCompartmentParams &params = {});

// Deterministic debug export. Coordinates are integer chart-grid units; measures are world metres of
// the chart META frame. Format v4 is line oriented and stable across runs.
void writeWaterCompartments(std::ostream &out, const WaterCompartmentSet &result);

} // namespace leadline
