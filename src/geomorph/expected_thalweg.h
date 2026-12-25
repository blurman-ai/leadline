#pragma once

#include <iosfwd>
#include <vector>

#include "geomorph/thalweg_line.h"

namespace leadline
{

struct IsobathPair;
struct SparseChart;
struct TinField;

// One line per channel and one per bay or side valley, with branches, never two beside each other.
//
// After Favalli & Pareschi (2004, DEST): triangles whose corners lie on one charted line are flat only because nothing
// is known between the banks. Such a triangle with two sides on the line is a head, and the line runs through the
// middles of the sides that bridge the water until a triangle has a deeper corner. From there it goes on over charted
// depths, by the way whose shallowest place is deepest, until it meets a channel, a deeper isobath or a sounding in
// open water, one that no triangle joins to a bank. It stops before that at the next deep place: where the charted
// depths beyond are shallower by more than they are uncertain (S-57 CATZOC A1, 0.5 m + 1 % of the depth). On the way
// every isobath is deeper than the one before, and where a sounding or an isobath tells that the chart as triangulated
// is shallower than the deepest place reached, by more than that, the way does not go. A side of a triangle that is
// shallow only for the bank it ends on does not count: the bottom between two banks is known not to be above them, not
// to be as high. So the way may show such a false dam, until the surface opens it. It does not go on along an isobath,
// nor along the edge of the chart. The farthest head goes first, the others take the shorter way to a line that is
// there or to an outlet. A line is kept if its head is farther from a side it crosses than that side is long: a bay
// longer than wide. Between two banks, as around a shoal, that tells a valley only if one of them has no line beside it
// yet.
//
// `base` is the triangulation of the chart as charted, `pairs` are its channels.
[[nodiscard]] std::vector<ThalwegLine> findThalwegs(const SparseChart &chart, const TinField &base,
                                                    const std::vector<IsobathPair> &pairs);

void writeThalwegs(std::ostream &out, const SparseChart &chart, const std::vector<ThalwegLine> &lines);

} // namespace leadline
