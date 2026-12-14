#pragma once

#include <array>
#include <vector>

#include "dcel.h"
#include "point.h"
#include "quantizer.h"
#include "stage4_mesh.h"
#include "tin_field.h"

namespace leadline
{

// The #142 cross-profile channel recognizer, extracted from tools/channel_profile_lab.cpp so a
// second caller (#143 fusion_lab) can build the same chains without a second copy of the mechanism
// (archcheck-dup rule; same pattern as the #140/#142 faceSetOfWorldSamples move into face_set.h).
// v2 predicate (task #142 §3a): rim level = HydXS argmax (Garber et al. 2024 WRR,
// DOI:10.1029/2023WR035269, sign-adapted to positive-DOWN depth); per-arm rim = min depth in a
// bounded window beyond each spill crossing; orientation from a deterministic 12-direction axial
// scan of the profile itself, refined by bounding isobath edges (Mardia & Jupp 2000 axial mean).

enum class ChainOrient
{
  Prev,
  Iso
};

// The v2 profile predicate's measurements at one transect (task #142 §2/§3a). ok = an interior
// deepest sample AND a HydXS argmax with interior crossings both exist; clippedL/R = that arm's
// bounded bank window left the transect or the hull (no rim reading there).
struct ProfileResult
{
  bool ok = false;
  bool clippedL = false, clippedR = false;
  double shoulderL = 0.0, shoulderR = 0.0;
  double deepestDepth = 0.0;
  double rimDelta = 0.0;
  double cutDepth = 0.0;
  double width = 0.0;
  double centerOffSigned = 0.0; // signed s (meters) of the spill crossings' midpoint, from (cx,cy)
  double hydxsZ = 0.0, hydxsD = 0.0;
};

// One transect in world coordinates: center, unit direction, half-length (meters).
struct ProfileQuery
{
  double cx = 0.0;
  double cy = 0.0;
  double nx = 1.0;
  double ny = 0.0;
  double halfLenM = 100.0;
};

// Evaluate the predicate on `query`. Reads only the product TIN (sampleDepth) — chart-only,
// oracle-legal at any caller.
[[nodiscard]] ProfileResult evalProfile(const TinField &tin, const Dcel &dcel, const Quantizer &quant,
                                        const ProfileQuery &query);

// A transect COUNTS as a channel profile: both shoulders unclipped, rimDelta <= rimTol, cutDepth >=
// minCut (task #142 §2).
[[nodiscard]] bool passesPredicate(const ProfileResult &r, double rimTol, double minCut);

// Direction-scan pick at one candidate seed/point: among the 12 axial directions, the one with the
// largest cutDepth that passes the predicate (else the best unclipped profile, pass=false).
struct ScanPick
{
  bool pass = false;
  double dirRad = 0.0;
  ProfileResult prof;
};

// Connected components of pit-pocket faces (floodFlatClass == 1) on the product TIN, BFS via
// neighborFace, face-index order for determinism.
[[nodiscard]] std::vector<std::vector<int>> pitPockets(const Dcel &dcel, const std::vector<int> &cls);

// One accepted chain vertex: world position, both orientation-update candidates (diagnostic,
// printed regardless of --orient), and the accepting profile's cutDepth/rimDelta.
struct ChainPoint
{
  double wx = 0.0, wy = 0.0;
  double anglePrevDeg = 0.0, angleIsoDeg = 0.0;
  double cut = 0.0, rim = 0.0;
};

struct Chain
{
  int seedPocket = -1;
  std::vector<ChainPoint> points; // ordered polyline, backward-end .. forward-end
};

// One pocket's full outcome: the seed direction scan + the assembled chain (chain.points empty when
// the scan finds no passing profile).
struct SeedOutcome
{
  std::array<double, 2> seed{0.0, 0.0};
  ScanPick scan;
  double chainDirRad = 0.0;
  Chain chain;
};

// Numeric/behavioral parameters of one chain walk (kept together: the scan, the seed, and both
// one-way walks must see exactly the same predicate).
struct ChainParams
{
  double halfLenM = 200.0;
  double rimTolM = 2.0;
  double minCutM = 1.0;
  double stepM = 50.0;
  ChainOrient orient = ChainOrient::Prev;
};

// Seed at the pocket's area-weighted centroid, scan for its passing direction, then greedily chain
// both ways by params.stepM, re-centering/re-testing at each step (task #142 §3 Block C).
[[nodiscard]] SeedOutcome chainForPocket(const Stage4Mesh &mesh, int pocketId, const std::vector<int> &pocket,
                                         const ChainParams &params);

// Chains as quantized polylines, for the face-set промер's shared sampler (face_set.h).
[[nodiscard]] std::vector<std::vector<Point>> chainsToPolys(const Stage4Mesh &mesh, const std::vector<Chain> &chains);

} // namespace leadline
