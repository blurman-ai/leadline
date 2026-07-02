#pragma once

#include <vector>

#include "dcel.h"

namespace leadline
{

// Flooding sense: Deep floods the seabed deep->shallow (super-level sets {z>=t}), yielding basins
// (channels/pits); Shallow floods shallow->deep (sub-level sets {z<=t}), yielding crests (banks/ridges).
enum class FloodPolarity : unsigned char
{
  Deep,
  Shallow
};

// One branch of the flooding merge tree: a persistent extremum (basin for Deep, crest for Shallow) and
// the faces it owns. birth/death are in the original scalar's units (depth); persistence = |birth - death|
// is the extremum's dynamic range = the level drop from its seed to the saddle where it merges into an
// older (more extreme) branch. A low persistence means "noise" (Edelsbrunner-Letscher-Zomorodian 2002).
struct FloodFeature
{
  int seedFace = -1;        // the extremum face (deepest / shallowest of the branch); stable identity
  double birth = 0.0;       // scalar at seedFace
  double death = 0.0;       // scalar at the merge saddle (root branch: its shallowest/deepest reach)
  double persistence = 0.0; // |birth - death|, >= 0
  bool root = false;        // true for the branch that never merges (spans its connected domain)
  std::vector<int> faces;   // member faces of this branch at death (its territory, extent just before merge)
};

// Compute the flooding merge tree over the face-adjacency graph and return one FloodFeature per branch
// (extremum). faceValue is the per-face scalar (for a depth sweep: mean of the face's vertex depths);
// adjacency is neighborFace, so walls and the hull sever it -> a branch never crosses a wall (domain
// boundary in the sweep). Deterministic: the sweep breaks equal-value ties by face index (symbolic
// perturbation, Edelsbrunner-Mucke 1990), so a rerun is byte-identical. Faces 0..faceValue.size()-1 map
// to half-edges 3f, 3f+1, 3f+2. See Vincent-Soille 1991 (immersion on a region graph) and
// Najman-Schmitt 1996 (persistence/dynamics); Carr-Snoeyink-Axen 2003 defines the merge tree.
[[nodiscard]] std::vector<FloodFeature> floodMergeTree(const std::vector<double> &faceValue, const Dcel &dcel,
                                                       FloodPolarity polarity);

} // namespace leadline
