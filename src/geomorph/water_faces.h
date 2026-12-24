#pragma once

#include <vector>

namespace leadline
{

struct Dcel;
struct SparseChart;
struct TinField;

// Per triangle of the chart as charted (#118): 1, or 0 on land.
[[nodiscard]] std::vector<char> offLand(const SparseChart &chart, const TinField &base);

// Of these, only water that the chart tells of. Along its open edge the lines are cut and nothing joins their ends, so
// the triangles there are left out, and beyond them all that no depth area covers: the space between two charted
// pieces.
[[nodiscard]] std::vector<char> surveyedWater(const SparseChart &chart, const TinField &base, const Dcel &dcel,
                                              std::vector<char> water);

} // namespace leadline
