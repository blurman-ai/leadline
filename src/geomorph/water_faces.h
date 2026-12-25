#pragma once

#include <array>
#include <optional>
#include <vector>

namespace leadline
{

struct Dcel;
struct SparseChart;
struct TinField;

// The triangulation with every land edge as a coast, for charts that draw no line along some of them: then no triangle
// lies across an island. Nothing if `base` holds all of them. An edge that crosses a charted line is left out.
[[nodiscard]] std::optional<TinField> withLandEdges(const SparseChart &chart, const TinField &base);

// Per triangle the depths of its corners. The 0 m of a coast vertex tells where the water ends, not how deep it is
// beside a steep coast: in water where the chart tells of nothing shallower than `d`, and of something deeper, it
// counts as `d`. So too beside a drying height: the coast lies above it.
[[nodiscard]] std::vector<std::array<double, 3>> cornerDepths(const TinField &base);

// Per triangle of the chart as charted (#118): 1, or 0 on land.
[[nodiscard]] std::vector<char> offLand(const SparseChart &chart, const TinField &base);

// Of these, only water that the chart tells of. Along its open edge the lines are cut and nothing joins their ends, so
// the triangles there are left out, and beyond them all that no depth area covers: the space between two charted
// pieces.
[[nodiscard]] std::vector<char> surveyedWater(const SparseChart &chart, const TinField &base, const Dcel &dcel,
                                              std::vector<char> water);

} // namespace leadline
