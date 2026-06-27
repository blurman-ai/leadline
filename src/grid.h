#pragma once

#include <cstdint>

namespace leadline
{

// Working range of integer grid: |x|, |y| <= kGridMax.
//
// Boundary chosen so incircle determinant (degree 4 in coordinates) fits exactly
// in __int128: coordinate differences <= 2^30, their squares <= 2^60, sum of squares
// <= 2^61; 6 terms of determinant <= 6 * 2^30 * 2^30 * 2^61 = 6 * 2^121 ~ 2^123.6 < 2^127.
// orient2d (degree 2) fits with huge margin. See DECISIONS.md (2026-06-19).
inline constexpr std::int64_t kGridMax = std::int64_t(1) << 29; // 536'870'912

} // namespace leadline
