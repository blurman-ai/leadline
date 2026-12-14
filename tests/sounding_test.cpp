#include <vector>

#include "quantizer.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "sounding_sample.h"
#include "test_harness.h"

using leadline::GridSpec;
using leadline::Quantizer;
using leadline::sampleSeabed;
using leadline::sampleSoundings;
using leadline::SeabedParams;
using leadline::Sounding;
using leadline::TruthField;

namespace
{

TruthField smallTruth() { return sampleSeabed(SeabedParams{}, GridSpec{21, 21, 0.0, 0.0, 10.0, 10.0}); }

} // namespace

LL_TEST(soundings_are_sparse_subgrid_count)
{
  const TruthField f = smallTruth(); // 21x21
  const Quantizer q(1.0, 0.0, 0.0);
  // step 5 -> indices 0,5,10,15,20 on each axis = 5 -> 25 soundings.
  CHECK(sampleSoundings(f, 5, q).size() == 25);
}

LL_TEST(sounding_depth_matches_truth)
{
  const TruthField f = smallTruth();
  const Quantizer q(1.0, 0.0, 0.0);
  const std::vector<Sounding> s = sampleSoundings(f, 5, q);
  REQUIRE(!s.empty());
  CHECK(s.front().depth == f.at(0, 0)); // first node = (0,0)
  CHECK(s.front().pos.x == 0);
  CHECK(s.front().pos.y == 0);
}

LL_TEST(soundings_are_deterministic)
{
  const TruthField f = smallTruth();
  const Quantizer q(1.0, 0.0, 0.0);
  const std::vector<Sounding> a = sampleSoundings(f, 7, q);
  const std::vector<Sounding> b = sampleSoundings(f, 7, q);
  REQUIRE(a.size() == b.size());
  for (std::size_t k = 0; k < a.size(); ++k)
  {
    CHECK(a[k].pos == b[k].pos);
    CHECK(a[k].depth == b[k].depth);
  }
}
