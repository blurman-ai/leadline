#pragma once

#include <vector>

#include "geomorph/flow_accum.h"

namespace leadline
{

// Полоса slope-area порога инициации русла (Montgomery & Dietrich 1992): русло там, где (A/b)·S² ≥ C,
// C из диапазона 25..200 м. Дефолт — нижняя граница полосы (плотнее сеть). Фиксируем детерминированно.
constexpr double kChannelThreshold = 25.0;

// Грань-русло по slope-area: SCA a_i=(A/b) из 027 × квадрат уклона S_i из 026 ≥ порога. sink-грани
// (накопление неполно) руслом НЕ помечаются. Источник: Montgomery & Dietrich (1992), eq.5/6, полоса 25–200 м.
[[nodiscard]] std::vector<char> classifyChannels(const FlowAccum &fa, double threshold = kChannelThreshold);

} // namespace leadline
