#include <vector>

#include "geomorph/channel_init.h"
#include "geomorph/flow_accum.h"
#include "test_harness.h"

using namespace leadline;

// Threshold: face is channel EXACTLY when (A/b)·S² ≥ C (C=25 by default); boundary cases both sides; sink
// not marked channel even with huge accumulation.
LL_TEST(channel_init_slope_area_threshold)
{
  FlowAccum fa;
  fa.area = {1.0, 1.0, 1.0};
  fa.sca = {100.0, 100.0, 1.0e9}; // f0,f1: A/b=100; f2: huge, but sink
  fa.slope = {0.5, 0.49, 1.0};    // f0: 100·0.5²=25.0 (=C) ; f1: 100·0.49²=24.01 (<C)
  fa.sink = {0, 0, 1};
  const std::vector<char> ch = classifyChannels(fa); // C=25
  CHECK(ch[0] == 1);                                 // exactly at threshold (25 ≥ 25) → channel
  CHECK(ch[1] == 0);                                 // slightly below threshold → not channel
  CHECK(ch[2] == 0);                                 // sink → not channel, despite huge SCA
}

// Determinism: pure function of FlowAccum → one input gives identical result.
LL_TEST(channel_init_is_deterministic)
{
  FlowAccum fa;
  fa.area = {1.0, 1.0};
  fa.sca = {200.0, 10.0};
  fa.slope = {0.6, 0.6};
  fa.sink = {0, 0};
  CHECK(classifyChannels(fa) == classifyChannels(fa));
}
