#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "chart.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// #289 — the test of spikes at soundings (rules S1, S2, M1, J1, J2).
//
// Question: at which soundings does a finished surface (TinField) stand out as a narrow point in
// ALL directions?
//
// Method. At a site p with depth z0 and chart-derived radius r, sample the P1 surface at +r, -r,
// +2r and -2r along each of 12 directions evenly spaced in the chart's world plane. In direction d:
//   h(d, s) = (z(p + s*d) + z(p - s*d)) / 2 - z(p)
//   n(d)     = h(d, r) - h(d, 2r) / 4
// A plane, slope, channel, ridge or foot of a slope has a direction with h = 0; a smooth bowl has
// h ~ s^2 so n ~ 0; a cone has h ~ s so n is non-zero in every direction. The site stands out only
// when n(d) has one strict sign in all 12 directions; its value is the smallest |n(d)| with the
// sign of the sounding: positive when the sounding is shallower than its surroundings, negative
// when deeper.
//
// M1. r is the median world length of the TIN edges incident to the site, so it follows the local
// mesh and charted neighbours; no length is a fixed number of metres. The limit is derived from
// the same chart: the same n-measure is evaluated at free mesh nodes (TIN vertices that are not
// chart nodes) lying at least their local spacing from every charted sounding and line. The limit
// for a sounding is the 99th percentile of |value| among those control nodes whose local slope is
// comparable (within half to 1.5 times the sounding slope, widened to a quarter of the control
// population's median slope near zero). If that band holds fewer than 8 controls, the band is
// widened by halves until it does; if the chart has fewer than 8 control nodes in all, no limit
// can be derived and every sounding is "not judged" — never silently good.
//
// Near the shore, walls and the chart edge a ray may leave the water (outside the TIN hull, inside
// or across land or a wall). Such a sounding is "not judged", never good.
//
// Classes are an INPUT: the measure never calls a detector. Each sounding's supplied class is
// reported with it and totals are kept per class.

enum class SoundingSpikeClass : std::uint8_t
{
  Ordinary = 0,
  Bank = 1,
  Pit = 2,
  Unknown = 3
};

constexpr int kSoundingSpikeClassCount = 4;
constexpr int kSoundingSpikeDirections = 12;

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
  double value = 0.0; // signed narrow part n; positive = sounding shallower than surroundings
  double limit = 0.0; // chart-derived limit, valid when hasLimit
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
