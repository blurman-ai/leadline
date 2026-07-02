#include <algorithm>
#include <vector>

#include "dcel.h"
#include "geomorph/merge_tree.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

// A path of faces 0..n-1 where face f and f+1 share an edge (twin), all other edges boundary. Only
// twin/wall/face are read by neighborFace, so we wire just those. Edge slot 0 of a face links to its
// predecessor, slot 1 to its successor.
Dcel pathDcel(int nFaces)
{
  Dcel d;
  d.halfEdges.resize(static_cast<std::size_t>(3 * nFaces));
  for (int f = 0; f < nFaces; ++f)
  {
    for (int k = 0; k < 3; ++k)
    {
      d.halfEdges[static_cast<std::size_t>(3 * f + k)] = HalfEdge{-1, -1, -1, f, false, false};
    }
  }
  for (int f = 0; f + 1 < nFaces; ++f)
  {
    d.halfEdges[static_cast<std::size_t>(3 * f + 1)].twin = 3 * (f + 1) + 0;
    d.halfEdges[static_cast<std::size_t>(3 * (f + 1) + 0)].twin = 3 * f + 1;
  }
  return d;
}

const FloodFeature *findBySeed(const std::vector<FloodFeature> &fs, int seed)
{
  for (const FloodFeature &f : fs)
  {
    if (f.seedFace == seed)
    {
      return &f;
    }
  }
  return nullptr;
}

std::vector<int> sortedFaces(const FloodFeature &f)
{
  std::vector<int> v = f.faces;
  std::sort(v.begin(), v.end());
  return v;
}

} // namespace

// One pit in the middle of a path -> exactly one basin owning every face, persistence = full depth range.
LL_TEST(merge_tree_single_pit)
{
  const std::vector<double> depth{4, 8, 12, 8, 4};
  const std::vector<FloodFeature> fs = floodMergeTree(depth, pathDcel(5), FloodPolarity::Deep);
  CHECK(fs.size() == 1);
  CHECK(fs[0].root);
  CHECK(fs[0].seedFace == 2);
  CHECK(fs[0].birth == 12.0);
  CHECK(fs[0].death == 4.0);
  CHECK(fs[0].persistence == 8.0);
  CHECK(fs[0].faces.size() == 5);
}

// Two pits joined by a shallow saddle: shallower basin (birth 10) dies into the deeper (birth 12) at the
// saddle depth 6. Its persistence 4 is below any threshold > 4 -> merges into one basin. Exact cure for
// failure mode 2 (two features that are really one).
LL_TEST(merge_tree_two_pits_merge_at_saddle)
{
  const std::vector<double> depth{12, 8, 6, 9, 10};
  const std::vector<FloodFeature> fs = floodMergeTree(depth, pathDcel(5), FloodPolarity::Deep);
  CHECK(fs.size() == 2);

  const FloodFeature *deep = findBySeed(fs, 0);
  const FloodFeature *shallow = findBySeed(fs, 4);
  REQUIRE(deep != nullptr);
  REQUIRE(shallow != nullptr);

  CHECK(shallow->root == false);
  CHECK(shallow->birth == 10.0 && shallow->death == 6.0 && shallow->persistence == 4.0);
  CHECK(sortedFaces(*shallow) == (std::vector<int>{3, 4}));

  CHECK(deep->root == true);
  CHECK(deep->birth == 12.0 && deep->death == 6.0 && deep->persistence == 6.0);
  CHECK(sortedFaces(*deep) == (std::vector<int>{0, 1, 2}));
}

// A wall on the F2-F3 edge severs adjacency: the saddle at F2 can no longer join the two basins, so both
// survive as independent roots (never merge across the quay). Directly validates the wall = domain boundary
// invariant (OQ4).
LL_TEST(merge_tree_wall_severs_basins)
{
  const std::vector<double> depth{12, 8, 6, 9, 10};
  Dcel d = pathDcel(5);
  d.halfEdges[static_cast<std::size_t>(3 * 2 + 1)].wall = true;
  d.halfEdges[static_cast<std::size_t>(3 * 3 + 0)].wall = true;
  const std::vector<FloodFeature> fs = floodMergeTree(depth, d, FloodPolarity::Deep);
  CHECK(fs.size() == 2);
  for (const FloodFeature &f : fs)
  {
    CHECK(f.root); // neither merges: the merge that mode-2 needed the saddle for cannot happen across a wall
  }
  const FloodFeature *left = findBySeed(fs, 0);
  const FloodFeature *right = findBySeed(fs, 4);
  REQUIRE(left != nullptr && right != nullptr);
  CHECK(sortedFaces(*left) == (std::vector<int>{0, 1, 2}));
  CHECK(sortedFaces(*right) == (std::vector<int>{3, 4}));
}

// Elongated trench: one deep basin spanning the whole strip, not fragmented. (PCA elongation split is
// Stage B; here we assert it survives as a single persistent basin.)
LL_TEST(merge_tree_elongated_trench_single_basin)
{
  const std::vector<double> depth{10, 12, 14, 14, 12, 10};
  const std::vector<FloodFeature> fs = floodMergeTree(depth, pathDcel(6), FloodPolarity::Deep);
  CHECK(fs.size() == 1);
  CHECK(fs[0].root);
  CHECK(fs[0].faces.size() == 6);
  CHECK(fs[0].birth == 14.0 && fs[0].death == 10.0 && fs[0].persistence == 4.0);
}

// Plateau of equal depths: one component, persistence 0, and a byte-identical rerun (deterministic
// index tie-break, no float wobble).
LL_TEST(merge_tree_plateau_deterministic)
{
  const std::vector<double> depth(5, 5.0);
  const std::vector<FloodFeature> a = floodMergeTree(depth, pathDcel(5), FloodPolarity::Deep);
  const std::vector<FloodFeature> b = floodMergeTree(depth, pathDcel(5), FloodPolarity::Deep);
  CHECK(a.size() == 1);
  CHECK(a[0].persistence == 0.0);
  REQUIRE(a.size() == b.size());
  CHECK(a[0].seedFace == b[0].seedFace);
  CHECK(sortedFaces(a[0]) == sortedFaces(b[0]));
  CHECK(a[0].faces == b[0].faces); // same order, not just same set
}

// Shallow polarity: a crest (bank) is a local shallow. One persistent crest over the negated field,
// persistence still reported in depth units (birth shallower than death).
LL_TEST(merge_tree_single_crest_shallow)
{
  const std::vector<double> depth{10, 6, 3, 6, 10};
  const std::vector<FloodFeature> fs = floodMergeTree(depth, pathDcel(5), FloodPolarity::Shallow);
  CHECK(fs.size() == 1);
  CHECK(fs[0].root);
  CHECK(fs[0].seedFace == 2);
  CHECK(fs[0].birth == 3.0);
  CHECK(fs[0].death == 10.0);
  CHECK(fs[0].persistence == 7.0);
  CHECK(fs[0].faces.size() == 5);
}
