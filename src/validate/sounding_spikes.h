#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "point.h"

namespace leadline
{

struct SparseChart;
struct TinField;

// #289 — test of spikes at soundings (S1, S2, M1, J1, J2).
//
// What: at a sounding p with depth z0, sample the P1 surface at +-r and +-2r in 12 world-plane
// directions and in the directions of the mesh edges at p:
// h(d, s) = (z(p + s*d) + z(p - s*d)) / 2 - z0 and n(d) = h(d, r) - h(d, 2r) / 4.
// Refine the angle around the direction with the smallest |n| at about 1 degree and take the
// minimum. The sounding stands out only when n(d) has one strict sign in all sampled directions;
// value is the smallest |n(d)|, positive when the sounding is shallower than its surroundings,
// negative when deeper. r follows the chart, not the mesh: r is one third of the distance from the
// sounding to its nearest other charted object (another sounding, an isobath vertex or segment, a
// wall). Then +-2r stays inside the ring of charted neighbours and the same bottom gives the same
// value on any mesh of the same chart; a finer mesh cannot shrink r and hide a spike (M1: no fixed
// metres).
//
// Limit: the 99th percentile of the same |value| at free mesh nodes farther than twice their
// chart radius from charted soundings and lines, at comparable local slope. A control node takes
// the r of the nearest chart sounding, so controls use the chart's distribution of sounding radii
// and not their own mesh spacing. Its floor is always 0.05 m, half the S-57 SOMF=10 depth step
// (kChartedDepthFloorM). With fewer than 8 control nodes no limit exists.
//
// Not judged: any ray leaves the water (outside the TIN hull, inside or across land or a wall), the
// sounding is not on the surface, or there are too few control nodes. Classes (ordinary, bank, pit,
// unknown) are an input and are reported apart; no detector is called.

enum class SoundingSpikeClass : std::uint8_t
{
  Ordinary = 0,
  Bank = 1,
  Pit = 2,
  Unknown = 3
};

constexpr int kSoundingSpikeClassCount = 4;
constexpr int kSoundingSpikeDirections = 12;
inline constexpr double kChartedDepthFloorM = 0.05; // fixed limit floor: half the S-57 SOMF=10 depth step

enum class SoundingSpikeReason : std::uint8_t
{
  None = 0,
  NotOnSurface = 1,
  LeavesWater = 2,
  InsufficientControls = 3
};

struct SoundingSpikeRecord
{
  int soundingIndex = -1;
  Point pos{};
  double chartDepth = 0.0;
  double surfaceDepth = 0.0;
  SoundingSpikeClass soundingClass = SoundingSpikeClass::Unknown;
  bool judged = false;
  bool standingOut = false;
  bool hasLimit = false;
  double value = 0.0;  // signed narrow part n; positive = sounding shallower than surroundings
  double limit = 0.0;  // chart-derived limit, valid when hasLimit
  double excess = 0.0; // |value| - limit over standing-out soundings, else 0
  double localSpacingM = 0.0;
  double localSlope = 0.0;
  int controlCount = 0; // control nodes entering this sounding's slope band
  SoundingSpikeReason reason = SoundingSpikeReason::None;
};

struct SoundingSpikeClassTotal
{
  SoundingSpikeClass soundingClass = SoundingSpikeClass::Unknown;
  int soundings = 0;
  int judged = 0;
  int standingOut = 0;
  int notJudged = 0;
  // Size of |value| - limit over the standing-out soundings of this class.
  double excessMedian = 0.0;
  double excessP90 = 0.0;
  double excessMax = 0.0;
  double excessSum = 0.0;
};

struct SoundingSpikeResult
{
  std::vector<SoundingSpikeRecord> records; // chart sounding order
  std::array<SoundingSpikeClassTotal, kSoundingSpikeClassCount> totals{};
  int controlNodes = 0;
  int judged = 0;
  int standingOut = 0;
};

[[nodiscard]] const char *soundingSpikeClassName(SoundingSpikeClass soundingClass);
[[nodiscard]] const char *soundingSpikeReasonName(SoundingSpikeReason reason);

// Measure every chart sounding on `tin`. Soundings are matched to TIN vertices by exact
// coordinates. `classes`, when non-empty, gives a class per chart sounding index; missing entries
// are Unknown. Deterministic: output order is chart sounding order.
[[nodiscard]] SoundingSpikeResult measureSoundingSpikes(const TinField &tin, const SparseChart &chart,
                                                        const std::vector<SoundingSpikeClass> &classes = {});

} // namespace leadline
