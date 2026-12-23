#pragma once

// #251: consolidate bank/pit/deep evidence into provenance-bearing object records.
//
// Detection reads the TIN and the source chart and never writes a depth, a vertex or an
// isobath. Evidence classes are ordered strongest first; only a visible chart sounding can
// anchor an extremum (SourceExtremum). Closed-contour containment without such an anchor is a
// geometry-only candidate with a bounded, never invented, amplitude. Wall-severed pockets and
// overlapping evidence stay explicit in the record instead of being silently promoted.
//
// Semantics follow docs/GEOMORPH_PRINCIPLES.md (bank = bounded local elevation, pit/deep =
// bounded closed depression) and docs/refs/HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST.md.

#include <vector>

#include "point.h"
#include "tin_field.h"

namespace leadline
{

struct Dcel;
struct SparseChart;

enum class LandformKind : unsigned char
{
  Bank,
  Pit,
  DryingShoal, // reaches the drying line without charted land: not a submerged bank
  Island,      // reaches the drying line and encloses charted land
  Unknown      // sign not decidable from the available evidence
};

enum class LandformEvidence : unsigned char
{
  SourceExtremum,             // visible shallowest/deepest sounding anchors the extremum
  ClosedContourContainment,   // a closed isobath ring contains the region
  PartialContourOrFlatPocket, // flat pocket or partial-contour support only
  GeometryOnly,               // TIN morphology (merge tree) only
  Insufficient                // nothing usable was found
};

enum class LandformState : unsigned char
{
  Anchored,  // a visible source sounding anchors the extremum
  Candidate, // geometric support, no measured extremum
  Ambiguous, // sources disagree on kind or side
  Suppressed // wall-severed support or no environment; kept for inspection only
};

// Relation slots are reserved for the parallel channel-axis/compartment work (#118/#119);
// this ticket fills none of them.
struct LandformRelations
{
  int channelAxis = -1;
  int compartment = -1;
};

// Where each part of a record came from. Ids index this run's inputs; -1 means the source
// did not contribute. DEPARE may propose an area but is never proof of a landform.
struct LandformProvenance
{
  int sounding = -1;    // SparseChart::soundings anchor
  int contourLoop = -1; // innermost closed chart loop
  int flatPocket = -1;  // connected flat-face pocket
  int mergeBranch = -1; // flooding merge-tree branch
  bool depareProposed = false;
};

struct LandformObject
{
  int id = -1; // stable identity: index in the deterministic output order
  LandformKind kind = LandformKind::Unknown;
  LandformEvidence evidence = LandformEvidence::Insufficient;
  LandformState state = LandformState::Candidate;

  std::vector<int> faces; // support region on the TIN (empty for a ring-only object)
  Point seed{0, 0};       // deterministic representative point

  bool hasExtremum = false; // true only for a visible source sounding
  Point extremum{0, 0};
  double extremumDepth = 0.0;

  bool hasRing = false; // a closed chart isobath contains the region
  double ringLevel = 0.0;
  std::vector<Point> ring;

  double level = 0.0;          // reference isobath / flat / saddle level
  bool amplitudeKnown = false; // only with a measured extremum
  double ampMin = 0.0;         // bound on |extremum - level|; NaN when unknown
  double ampMax = 0.0;         // nearest charted isobath on the extremum side; NaN when none
  bool wallAdjacent = false;
  double confidence = 0.0; // [0,1] evidence-strength heuristic, not a probability
  LandformProvenance provenance;
  LandformRelations relations;
};

struct LandformObjectSet
{
  std::vector<LandformObject> objects; // deterministic order
  int banks = 0;
  int pits = 0;
  int dryingShoals = 0;
  int islands = 0;
  int unknown = 0;
  int anchored = 0;
  int candidates = 0;
  int ambiguous = 0;
  int suppressed = 0;
  // Weak evidence kept OUT of the object list (ticket #251): a flat triangle at a contour bend is
  // an artefact of triangulating the isobath, not a bank or a pit, and a merge saddle made of
  // contour chords is the isobath itself, not a measured sill. Counted so the rejection is visible.
  int weakPockets = 0;
  int weakBranches = 0;
  // Soundings behind weakBranches that no record carries, sorted and unique: channel/thalweg
  // evidence for #118/#252, never objects.
  std::vector<int> weakSoundings;
};

// Detect and consolidate bank/pit objects from TIN morphology and chart evidence.
// Sources merged without double counting: flat-pocket verdicts (skeleton.h), closed contour
// loops (contour_loop.h), visible shoal-bias extremum soundings (bank_pit.h) and persistent
// extrema of the flooding merge tree (merge_tree.h). Deterministic.
[[nodiscard]] LandformObjectSet detectLandformObjects(const TinField &tin, const Dcel &dcel, const SparseChart &chart);

} // namespace leadline
