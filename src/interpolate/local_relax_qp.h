#pragma once

#include <cstdint>
#include <vector>

#include "interpolate/hormann_profile.h"
#include "tin_field.h"

namespace leadline
{

struct CdtInput;
class LiveCdt;
struct LocalRelaxParams;
struct LocalRelaxStats;
struct NodeBracket;
struct Quantizer;
struct SparseChart;
struct TinField;

// Isolated flat-patch charted sounding pin for L_t(v) -> 0 anti-ringing attenuation (#204/#216).
struct FlatSoundingPin
{
  std::int64_t px = 0;
  std::int64_t py = 0;
  double radiusM = 0.0;
  int node = -1; // base-TIN original vertex index of the sounding when known
};

// Monotone Fritsch-Carlson (1980) target gradient (dz/dx, dz/dy in world metres) at a smooth original
// contour vertex c in C_smooth.
struct ContourSlopeTarget
{
  bool valid = false;
  double gx = 0.0;
  double gy = 0.0;
};

// Static chart-level context built once before the insertion loop (or explicitly in unit tests) for the
// #216 local tensioned-biharmonic QP relaxer. Caches per-vertex L_t(v) across insertions so each vertex's
// strip width and flat-sounding attenuation are computed once.
struct LocalRelaxChartContext
{
  double medianEdgeM = 100.0;
  TinField baseTin;                     // original chart TIN (order-independent barrier sign reference)
  LevelLines levelLines;                // chart rungs for local strip-width queries (seed ball)
  std::vector<char> smoothHaloOriginal; // 1 = smooth original contour vertex in Gamma_1^smooth
  std::vector<ContourSlopeTarget> slopeTarget;
  // #227 (opt-in slopeCorridorCap): per original vertex, 3x the strip secant to each adjacent ladder
  // rung in map units -- [shallow side, deep side]; +inf where the ladder ends or the vertex is not a
  // rung. Caps the slope-target projection toward the strip the free neighbour feeds (Fritsch &
  // Carlson 1980 sufficient monotone region). Measured need: the steeper-side target leaves the fed
  // strip on 29-52 % of vertex-strips in the lab census (backlog/glm/227/LEDGER.md).
  std::vector<std::array<double, 2>> slopeCap;
  std::vector<FlatSoundingPin> flatSoundings;
  std::vector<double> origStripWidthM; // per original vertex: O(1) cross-strip width from baseTin
  std::vector<double> cachedBaseLt;    // lazy cache of unattenuated L_t^base(v) per vertex (< 0 = uncomputed)
  std::vector<double> cachedLt;        // lazy cache of attenuated L_t(v) per vertex (< 0 = uncomputed)
};

// Build inputs of the #216 chart context: chart rungs plus the #232 slope-target magnitude mode.
struct LocalRelaxContextSpec
{
  const std::vector<double> *levels = nullptr;
  int slopeTargetMode = 0;
  LocalRelaxContextSpec(const std::vector<double> &rungs, int mode = 0) : levels(&rungs), slopeTargetMode(mode) {}
};

// Build the #216 chart context once from the initial chart TIN (before any Steiner insertions).
[[nodiscard]] LocalRelaxChartContext buildLocalRelaxChartContext(const CdtInput &in, const TinField &baseTin,
                                                                 const SparseChart &chart, const Quantizer &quant,
                                                                 const LocalRelaxContextSpec &spec);

// Bundled inputs for one #216 local QP relaxation call (keeps function arity <= 5).
struct QpRelaxInputs
{
  LiveCdt *mesh = nullptr;
  const Quantizer *quant = nullptr;
  const std::vector<NodeBracket> *brackets = nullptr;
  int originalNodeCount = 0;
  LocalRelaxChartContext *chartCtx = nullptr;
};

// Run one #216 local tensioned-biharmonic QP relaxation centred at `seed`:
//   1. Adaptive cascadic Schwarz ball B(seed) (k_hops rings, capped at maxFreeNodes) + 2-ring halo.
//   2. Symmetric non-negative cotangent stiffness L (Bobenko & Springborn 2007) + lumped mass M.
//   3. Spatially varying tension length L_t(v) with flat-sounding attenuation L_t -> 0 (#204/#213).
//   4. Fritsch-Carlson (1980) contour-normal slope penalty on C_smooth with kink hinges (#195) and
//      free wall/coastline boundaries (Stein et al. 2018).
//   5. Matrix-free Primal-Dual Active Set (Hintermüller, Ito & Kunisch 2002) + Jacobi-PCG.
[[nodiscard]] LocalRelaxStats relaxBiharmonicQp(const QpRelaxInputs &in, int seed, const LocalRelaxParams &params);

// #228 opt-in post-loop height stabilization: one order-independent global tensioned-biharmonic QP
// solve on the current live mesh, consuming the same chart context, brackets, original pins and
// smooth-contour slope targets as the in-loop local relaxer (deterministic cotangent scalar diffusion
// for L_t, PDAS + Jacobi-PCG, bracket clamps, no topology change). Returns one-call stats.
[[nodiscard]] LocalRelaxStats relaxBiharmonicQpGlobal(const QpRelaxInputs &in, const LocalRelaxParams &params);

} // namespace leadline
