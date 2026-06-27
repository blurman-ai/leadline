#pragma once

#include <vector>

#include "geomorph/flow_accum.h"

namespace leadline
{

// Slope-area band for channel initiation threshold (Montgomery & Dietrich 1992): channel where (A/b)·S² ≥ C,
// C in range 25..200 m. Default — lower band limit (denser network). Fixed deterministically.
constexpr double kChannelThreshold = 25.0;

// Face-channel by slope-area: SCA a_i=(A/b) from module 027 × slope squared S_i from module 026 ≥ threshold.
// Sink-faces (accumulation incomplete) are NOT marked as channels. Source: Montgomery & Dietrich (1992), eq.5/6, band
// 25–200 m.
[[nodiscard]] std::vector<char> classifyChannels(const FlowAccum &fa, double threshold = kChannelThreshold);

} // namespace leadline
