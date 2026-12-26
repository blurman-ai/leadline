#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <vector>

#include "contour_types.h"
#include "point.h"

namespace leadline
{

struct SparseChart;

// Side of the bank level on which the chart puts the water between two arms of an isobath.
enum class PairInterior : std::uint8_t
{
  Unknown = 0,   // no charted depth between the banks: may be a channel or a ridge
  Deeper = 1,    // a channel
  Shallower = 2, // a ridge
  Both = 3,      // the chart shows deeper and shallower water without the isobath that should part them
};

// Stretch of a pair with one answer. `observed`: a charted depth lies within one local width along the pair. Otherwise
// the side follows from the next charted depth, because no isobath of the level crosses the water in between.
struct PairSection
{
  double fromM = 0.0;
  double toM = 0.0;
  PairInterior side = PairInterior::Unknown;
  bool observed = false;
};

// What a bank is made of, as parts of its length. What is missing to one is constructed.
struct BankMakeup
{
  double isobath = 0.0; // of any level
  double ofLevel = 0.0; // of the level of the pair
  double shore = 0.0;   // coast, quay or land edge without an isobath on it
};

// Elongated water between two lines of the chart that run beside each other (#255). Either both banks go down into it:
// at `level` they are isobaths of that level or, where none is drawn, shallower ones or the shore. Or both are isobaths
// of `level` and the water between them is shallower or not known. Lines find it, depths name it; no depth is assigned.
struct IsobathPair
{
  double level = 0.0;
  PairInterior interior = PairInterior::Unknown; // over all sections
  std::vector<Point> ring;                       // chart vertices, counter-clockwise: one bank, far end, other bank
  std::size_t farEnd = 0;                        // ring index of the first vertex of the second bank
  bool nearOpen = false;                         // otherwise the two banks join in a head
  bool farOpen = false;                          //
  double lengthM = 0.0;
  double meanWidthM = 0.0;
  double minWidthM = 0.0;
  double maxWidthM = 0.0;
  double elongation = 0.0; // length along which both banks run, over the mean width
  double deeperM = 0.0;    // part of the length where the chart shows deeper water
  std::array<BankMakeup, 2> banks;
  int deeperSoundings = 0; // charted soundings on the course of the pair, not in coves behind the banks
  int shallowerSoundings = 0;
  std::vector<PairSection> sections; // from the near end to the far end
  std::vector<std::size_t>
      openSteps;               // ring indices from where no line leads to the next vertex: the water goes on there
  std::vector<Segment> breaks; // constructed links across breaks of the bank isobath
  int outer = -1;              // the narrowest pair of a shallower level that holds most of this one, or -1
  std::vector<int> onward;     // pairs of the same level that go on where this one ends at a side pool
  int channel = -1;            // first pair of the outermost channel that this one is a part or a wall of, or -1
};

// Both banks go down into the water along most of its length.
[[nodiscard]] bool goesDown(const IsobathPair &pair);

struct IsobathPairParams
{
  double detailsPerExtent = 1000.0;  // the length scale of #119: a detail is this fraction of the charted extent
  double minLengthDetails = 4.0;     //
  double minElongation = 2.5;        // length over mean width of an elongated corridor, as in #119
  double minChannelElongation = 5.0; // of a channel, over all its parts; below it, two banks enclose a basin
  double minBankShare = 0.5;         // part of each bank that is isobath and not shore
  bool channelsOnly = false;         // leave out ridges and pairs that no depth names, and the search for them
};

// Deterministic. Uses isobaths, soundings, coast, quays and land only; DEPARE, FAIRWY and DRGARE are never read.
[[nodiscard]] std::vector<IsobathPair> findIsobathPairs(const SparseChart &chart, const IsobathPairParams &params = {});

void writeIsobathPairs(std::ostream &out, const std::vector<IsobathPair> &pairs);

} // namespace leadline
