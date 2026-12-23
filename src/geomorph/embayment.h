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
  JunctionNetwork = 3,
};

// Independent candidate mechanisms. They stay separable so a bad hybrid is not baked into production.
enum class CompartmentMechanism : std::uint8_t
{
  CoastlineBend = 0,
  ContourCorridor = 1,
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
  Depare = 4,
  MouthClosure = 5,
  OpenClosure = 6,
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
  int vertexIndex = -1;
  CompartmentPointRole role = CompartmentPointRole::Base;
};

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
};

struct WaterCompartment
{
  int id = -1;
  WaterCompartmentKind kind = WaterCompartmentKind::Embayment;
  CompartmentMechanism mechanism = CompartmentMechanism::CoastlineBend;
  CompartmentEvidence evidence = CompartmentEvidence::EvidenceEmpty;
  std::vector<Point> boundary; // CCW ring, no duplicated closing point; closure vertices included once
  std::vector<CompartmentBoundarySegment> boundarySegments; // ordered around boundary
  std::vector<CompartmentClosure> closures;                 // mouth for bays, both open ends for corridors
  std::vector<CompartmentPoint> basePoints;                 // boundary split/base points for #118
  std::vector<CompartmentPoint> headPoints;                 // farthest-inland hypotheses (usually one)
  std::vector<CompartmentHole> holes;
  int parent = -1;
  std::vector<int> children;
  std::vector<int> adjacent;
  double areaM2 = 0.0;
  double lengthM = 0.0;      // coast arc length for bays, bank length for corridors
  double widthM = 0.0;       // mouth width for bays, mean end separation for corridors
  double indentDepthM = 0.0; // geometric inward extent normal to the mouth; never a water depth
  double elongation = 0.0;
  double confidence = 0.0;
};

struct WaterCompartmentParams
{
  double turnWindowLinks = 4.0;
  double minHeadlandTurnDeg = 15.0;
  double minIndentDepthLinks = 2.0;
  double minIndentDepthFrac = 0.08;
  double overlapSuppressFrac = 0.5;
  double nestedWidthRatio = 1.8;
  double maxOppositeBulgeFrac = 0.35;
  double minCorridorLengthLinks = 8.0;
  double minPocketElongation = 1.2;
  double minCorridorElongation = 2.5;
};

struct WaterCompartmentSet
{
  std::vector<WaterCompartment> compartments;
  int coastChains = 0;
  int chainsWithoutWaterSideEvidence = 0;
  int rejectedClosureCrossings = 0;
  int contourLines = 0;
};

// Chart-only vector detector. It uses original integer vertices for boundaries, exact integer
// predicates for contact/crossing tests, no raster, no DRGARE/FAIRWY semantics and no depth assignment.
[[nodiscard]] WaterCompartmentSet detectWaterCompartments(const SparseChart &chart,
                                                          const WaterCompartmentParams &params = {});

// Deterministic debug export. Coordinates are integer chart-grid units; measures are world metres of
// the chart META frame. Format v1 is line oriented and stable across runs.
void writeWaterCompartments(std::ostream &out, const WaterCompartmentSet &result);

} // namespace leadline
